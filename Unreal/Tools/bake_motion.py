"""Retarget in a clean editor project. Only the sequences leave staging."""
from pathlib import Path
import json
import math

import unreal as ue

POSE = ue.AnimPoseExtensions
WORLD = ue.AnimPoseSpaces.WORLD
LOCAL = ue.AnimPoseSpaces.LOCAL
V = ue.Vector
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
EVAL = ue.get_editor_subsystem(ue.IKRetargetEvaluationSubsystem)
CHAINS = (
    ("Root", "root", "Root"),
    ("Spine", "spine_01 spine_05", "Spine Chest"),
    ("Head", "neck_01 head", "Neck Head"),
    ("RightClavicle", "clavicle_r", "ClavicleR"),
    ("LeftClavicle", "clavicle_l", "ClavicleL"),
    ("RightArm", "upperarm_r hand_r", "SwordArm Grip"),
    ("LeftArm", "upperarm_l hand_l", "GuardArm GuardGrip"),
    ("RightLeg", "thigh_r foot_r", "RearThigh RearFoot"),
    ("LeftLeg", "thigh_l foot_l", "LeadThigh LeadFoot"),
    ("RightToe", "ball_r", "RearToe"),
    ("LeftToe", "ball_l", "LeadToe"),
)


def position(pose, bone):
    return POSE.get_bone_pose(pose, bone, WORLD).translation


def move(pose, bone, point=None, rotation=None):
    transform = POSE.get_bone_pose(pose, bone, WORLD)
    if point is not None:
        transform.translation = point
    if rotation is not None:
        transform.rotation = rotation * transform.rotation
    return POSE.set_bone_pose(pose, transform, bone, WORLD) or pose


# Unreal's Kimodo editor exports on its neutral SOMA skeleton. Reuse the
# same chain names, target pose and evaluation for both source skeletons.
SOMA = {
    "Root": "root", "Spine": "Spine1 Chest", "Head": "Neck1 Head",
    "RightClavicle": "RightShoulder", "LeftClavicle": "LeftShoulder",
    "RightArm": "RightArm RightHand", "LeftArm": "LeftArm LeftHand",
    "RightLeg": "RightLeg RightFoot", "LeftLeg": "LeftLeg LeftFoot",
    "RightToe": "RightToeBase", "LeftToe": "LeftToeBase",
}


def rig(mesh, source, soma=False):
    asset = TOOLS.create_asset("Rig" + mesh.get_name(), "/Game/Work", ue.IKRigDefinition, ue.IKRigDefinitionFactory())
    ctrl = ue.IKRigController.get_controller(asset)
    ctrl.set_skeletal_mesh(mesh)
    ctrl.set_retarget_root("Hips" if soma else "pelvis" if source else "Pelvis")
    for name, mannequin, hero in CHAINS:
        ends = (SOMA[name] if soma else mannequin if source else hero).split()
        ctrl.add_retarget_chain(name, ends[0], ends[-1], "")
    return asset


def retarget(mesh, mannequin, source, clip, target):
    asset = TOOLS.create_asset(mannequin.get_name() + mesh.get_name(), "/Game/Work", ue.IKRetargeter, ue.IKRetargetFactory())
    ctrl = ue.IKRetargeterController.get_controller(asset)
    side = ue.RetargetSourceOrTarget
    ctrl.set_ik_rig(side.SOURCE, source)
    ctrl.set_preview_mesh(side.SOURCE, mannequin)
    ctrl.set_ik_rig(side.TARGET, target)
    ctrl.set_preview_mesh(side.TARGET, mesh)
    if not ctrl.get_num_retarget_ops():
        ctrl.add_default_ops()
    ctrl.auto_map_chains(ue.AutoMapChainType.EXACT, True)
    ref = POSE.get_reference_pose(mesh.skeleton)
    facing = POSE.get_bone_pose(ref, "Pelvis", WORLD).rotation
    yaw = ue.Rotator(yaw=90).quaternion()
    ctrl.set_rotation_offset_for_retarget_pose_bone("Pelvis", (getattr(facing, "inverse", None) or facing.inversed)() * yaw * facing, side.TARGET)
    ctrl.auto_align_bones("ClavicleR ClavicleL SwordArm Forearm GuardArm GuardForearm LeadThigh LeadCalf RearThigh RearCalf".split(),
                          ue.RetargetAutoAlignMethod.CHAIN_TO_CHAIN, side.TARGET)
    poses = EVAL.retarget_frames(asset, clip, 0, -1, [], mannequin, mesh)
    if len(poses) != ue.AnimationLibrary.get_num_frames(clip) + 1:
        raise RuntimeError(f"Incomplete retarget of {clip.get_name()} onto {mesh.get_name()}")
    return poses


def walk(mesh, mannequin, source, clip, target):
    poses = retarget(mesh, mannequin, source, clip, target)
    # Remove root travel. The route places the hero and keeps each planted boot on its mark.
    for i, pose in enumerate(poses):
        pose = move(pose, "Root", V())
        pelvis = position(pose, "Pelvis")
        poses[i] = move(pose, "Pelvis", pelvis + V(0, 0, 5.4))
    return poses


# Shared, editable controls in cm, based on the offline Kimodo constraint passes
# (SOMA-RP 1.2, cut 153 and drive 154). No source mesh, model or clip is shipped.
# Key, hip travel and drop, torso pitch and yaw, hilt centre, elevation and sweep.
GUARD = (0, -6, 5, -7, -4, 49, 133, 52, -6)
CUT_CONTACT, THRUST_CONTACT = 34, 36
CUT = [
    (0, GUARD), (9, (-2, -7, 4, -9, -6, 46, 136, 59, -8)),
    (22, (-10, -11, 3, -31, -22, 27, 181, 126, -19)),
    (28, (-6, -9, 8, -14, -11, 52, 172, 87, -5)),
    (CUT_CONTACT, (7, -13, 12, 19, 5, 73, 133, 5, 9)),
    (42, (9, -12, 15, 31, 20, 53, 109, -24, 28)),
    (51, (1, -9, 10, 9, 8, 46, 119, 17, 9)), (62, GUARD), (69, GUARD),
]
THRUST = [
    (0, GUARD), (10, GUARD), (22, (-9, -11, 14, -24, -17, 34, 125, 9, -7)),
    (31, (21, -14, 11, 8, 2, 70, 144, 3, 0)),
    (THRUST_CONTACT, (27, -16, 12, 11, 2, 78, 140, 1, 0)),
    (48, (1, -9, 7, -10, -9, 39, 126, 15, -2)), (60, GUARD), (69, GUARD),
]


def keys(points):
    for (first, start), (last, end) in zip(points, points[1:]):
        for frame in range(first, last):
            t = (frame - first) / (last - first)
            t *= t * (3 - 2 * t)
            yield tuple(a + t * (b - a) for a, b in zip(start, end))
    yield points[-1][1]


def limbs(mesh):
    asset = TOOLS.create_asset("Contact" + mesh.get_name(), "/Game/Work", ue.IKRigDefinition, ue.IKRigDefinitionFactory())
    ctrl = ue.IKRigController.get_controller(asset)
    ctrl.set_skeletal_mesh(mesh)
    ctrl.set_retarget_root("Pelvis")
    for start, end in (("LeadThigh", "LeadFoot"), ("RearThigh", "RearFoot"),
                       ("SwordArm", "Grip"), ("GuardArm", "GuardGrip")):
        index = ctrl.add_solver("/Script/IKRig.IKRigLimbSolver")
        ctrl.set_start_bone(start, index)
        goal = ctrl.add_new_goal(end + "Goal", end)
        if not ctrl.connect_goal_to_solver(goal, index):
            raise RuntimeError("Could not set up " + end)
    return asset


STANCE = (("LeadFoot", V(17, 28, 13)), ("RearFoot", V(-21, -30, 13)))


def strike(mesh, solver, control, feet=STANCE):
    travel, drop, pitch, yaw, x, y, z, angle, sweep = control
    pose = POSE.get_reference_pose(mesh.skeleton)
    hips = position(pose, "Pelvis")
    scale = hips.z / 116
    turn = ue.Rotator(yaw=90 + .45 * yaw, roll=-.35 * pitch).quaternion()
    pose = move(pose, "Pelvis", hips + V(0, travel, drop) * scale, turn)
    for bone in ("Spine", "Chest"):
        pose = move(pose, bone, rotation=ue.Rotator(yaw=.275 * yaw, roll=-.325 * pitch).quaternion())
    middle = V(x, y, z) * scale
    a, b = math.radians(angle), math.radians(sweep)
    half = V(math.sin(b) * math.cos(a), math.cos(b) * math.cos(a), math.sin(a)) * 10.5
    goals = []
    for bone, point in (*feet, ("Grip", middle + half), ("GuardGrip", middle - half)):
        goal = ue.IKRigGoal()
        goal.name, goal.bone_name = bone + "Goal", bone
        goal.position = point
        goal.position_space = ue.IKRigGoalSpace.COMPONENT
        goal.position_alpha, goal.rotation_alpha = 1., 0.
        goals.append(goal)
    return EVAL.solve_ik_rig(solver, pose, goals, mesh)


def sequence(mesh, name, folder, count, tracks):
    factory = ue.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", mesh.skeleton)
    factory.set_editor_property("preview_skeletal_mesh", mesh)
    clip = TOOLS.create_asset(name, folder, ue.AnimSequence, factory)
    ctrl = clip.controller
    ctrl.open_bracket("Bake " + name)
    try:
        ctrl.set_frame_rate(ue.FrameRate(30, 1))
        ctrl.set_number_of_frames(ue.FrameNumber(count - 1))
        for bone, track in tracks:
            if len(track) != count or not ctrl.add_bone_curve(bone):
                raise RuntimeError(f"Cannot create complete track for {bone} on {name}")
            if not ctrl.set_bone_track_keys(bone, [t.translation for t in track], [t.rotation for t in track],
                                            [t.scale3d for t in track]):
                raise RuntimeError(f"Missing {bone} on {name}")
    finally:
        ctrl.close_bracket()
    return clip


def take(path):
    mesh = ue.load_asset("/Kimodo/Characters/Soma/soma_neutral")
    if not mesh:
        raise RuntimeError("The editor study needs the Kimodo SOMA mesh")
    data = json.loads(path.read_text())
    expected = {str(b) for b in POSE.get_bone_names(POSE.get_reference_pose(mesh.skeleton))}
    if set(data) != expected:
        raise ValueError(f"Wrong SOMA tracks, check {sorted(expected ^ set(data))}")

    def local(row):
        if len(row) != 10 or not all(math.isfinite(x) for x in row) or abs(math.hypot(*row[3:7]) - 1) > .001:
            raise ValueError("Expected a finite SOMA transform with a unit quaternion")
        transform = ue.Transform()
        transform.translation, transform.rotation, transform.scale3d = V(*row[:3]), ue.Quat(*row[3:7]), V(*row[7:])
        return transform

    tracks = ((bone, [local(row) for row in data[bone]]) for bone in data)
    return mesh, rig(mesh, True, soma=True), sequence(mesh, "Cleave", "/Game/Work", 70, tracks)


def save(mesh, action, poses, marker=None, walk_source=None):
    name = mesh.get_name() + action
    tracks = ((bone, [POSE.get_bone_pose(p, bone, LOCAL) for p in poses]) for bone in POSE.get_bone_names(poses[0]))
    clip = sequence(mesh, name, "/Game/Motion", len(poses), tracks)
    if marker:
        cue, seconds = marker
        ue.AnimationLibrary.add_animation_notify_track(clip, "Quest")
        ue.AnimationLibrary.add_animation_sync_marker(clip, cue, seconds, "Quest")
    if walk_source:
        # RetargetFrames only returns poses. Preserve source timing alongside
        # them without coupling either hero to the source skeleton at runtime.
        lib = ue.AnimationLibrary
        for m in lib.get_animation_sync_markers(walk_source):
            lib.add_animation_sync_marker(clip, m.marker_name, m.time, "Quest")
        for curve in lib.get_animation_curve_names(walk_source, ue.RawCurveTrackTypes.RCT_FLOAT):
            times, values = lib.get_float_keys(walk_source, curve)
            lib.add_curve(clip, curve)
            lib.add_float_curve_keys(clip, curve, times, values)
            if tuple(map(list, lib.get_float_keys(clip, curve))) != (list(times), list(values)):
                raise RuntimeError(f"Lost {curve} keys on {name}")
    if not ue.EditorAssetLibrary.save_loaded_asset(clip, False):
        raise RuntimeError("Could not save " + name)
    ue.log(f"Quest motion {name} {len(poses)} keys")


def charge(mesh, hare, frame):
    """The same weight shift and strike, fitted to the two imported rest axes."""
    # Put the 380 ms impact on a whole key. Runtime maps each side of Contact
    # independently, so interpolation never flattens the sharpest part of the bite.
    t = .38 * frame / 12 if frame <= 12 else .38 + .62 * (frame - 12) / 18

    def ease(a, b):
        u = min(1., max(0., (t - a) / (b - a)))
        return u * u * (3 - 2 * u)

    wind = ease(0., .225) * (1 - ease(.242, .38))
    hit = ease(.24, .38) * (1 - ease(.417, .79))
    snap = ease(.282, .38) * (1 - ease(.4, .58))
    recover = ease(.39, .515) * (1 - ease(.52, .92))
    air = ease(.205, .298) * (1 - ease(.313, .445))
    land = ease(.34, .441) * (1 - ease(.454, .592))
    pose = POSE.get_reference_pose(mesh.skeleton)
    forward = position(pose, "Forward")
    yaw = math.degrees(math.atan2(forward.y, forward.x)) + 90
    basis = ue.Rotator(yaw=yaw).quaternion()
    undo = ue.Rotator(yaw=-yaw).quaternion()

    def turn(bone, roll, twist=0):
        return move(pose, bone, rotation=basis * ue.Rotator(roll=roll, yaw=twist).quaternion() * undo)

    shift = V(0, 9 * wind - 11 * hit, -(13 if hare else 8) * wind - 5 * land)
    travel = V(-forward.x * shift.y, -forward.y * shift.y, math.hypot(forward.x, forward.y) * shift.z)
    pose = move(pose, "Body", position(pose, "Body") + travel * .01)
    pose = turn("Head", (17 if hare else -9) * wind + (-7 if hare else 19) * snap - 6 * recover)
    for side, bone in ((-1, "EarNear"), (1, "EarFar")):
        pose = turn(bone, (34 if hare else 16) * wind + (22 if hare else 9) * air - 13 * land, -13 * side * hit)
    return pose


folder = Path(__file__).parent
candidate = folder / "Cleave.json"
cleave = take(candidate) if candidate.is_file() else None
if (folder.parent / "Content/Characters/UEFN_Mannequin").is_dir():
    mannequin = ue.load_asset("/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin")
    loop = ue.load_asset("/Game/Characters/UEFN_Mannequin/Animations/Walk/M_Relaxed_Walk_Loop_F")
    lead = min(m.time for m in ue.AnimationLibrary.get_animation_sync_markers(loop) if str(m.marker_name).upper() == "L")
else:
    mannequin = ue.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple")
    loop = ue.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd")
    # Quinn's fitted lead heel touches down before the template's L marker.
    lead = 16 / 30
source = rig(mannequin, True)
for hero in ("Aspen", "Rowan"):
    body = ue.load_asset("/Game/Figures/" + hero)
    target = rig(body, False)
    save(body, "Walk", walk(body, mannequin, source, loop, target), ("LeadHeel", lead), loop)
    solver = limbs(body)
    if cleave:
        cut = retarget(body, *cleave, target)
    else:
        cut = [strike(body, solver, key) for key in keys(CUT)]
    save(body, "Guard", [cut[0], cut[0]])
    save(body, "Cut", cut, ("Contact", CUT_CONTACT / 30))
    # A replacement guard can have a different stance. Keep the same feet
    # through the thrust, including entry and return to the new guard.
    feet = tuple((bone, position(cut[0], bone)) for bone, _ in STANCE) if cleave else STANCE
    save(body, "Thrust", [strike(body, solver, key, feet) for key in keys(THRUST)], ("Contact", THRUST_CONTACT / 30))
for creature in ("FieldBoar", "GrassHare"):
    body = ue.load_asset("/Game/Figures/" + creature)
    save(body, "Strike", [charge(body, creature == "GrassHare", i) for i in range(31)], ("Contact", 12 / 30))
import validate_scenery
validate_scenery.require("/Game/Motion")
(Path(__file__).parent / "motion.complete").write_text("ok\n")
