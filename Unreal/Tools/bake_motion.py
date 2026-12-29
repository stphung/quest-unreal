"""Retarget in a clean editor project. Only the eight sequences leave staging."""
from pathlib import Path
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


def rig(mesh, source):
    asset = TOOLS.create_asset("Rig" + mesh.get_name(), "/Game/Work", ue.IKRigDefinition, ue.IKRigDefinitionFactory())
    ctrl = ue.IKRigController.get_controller(asset)
    ctrl.set_skeletal_mesh(mesh)
    ctrl.set_retarget_root("pelvis" if source else "Pelvis")
    for name, mannequin, hero in CHAINS:
        ends = (mannequin if source else hero).split()
        ctrl.add_retarget_chain(name, ends[0], ends[-1], "")
    return asset


def walk(mesh, mannequin, source, clip):
    asset = TOOLS.create_asset("Walk" + mesh.get_name(), "/Game/Work", ue.IKRetargeter, ue.IKRetargetFactory())
    ctrl = ue.IKRetargeterController.get_controller(asset)
    side = ue.RetargetSourceOrTarget
    ctrl.set_ik_rig(side.SOURCE, source)
    ctrl.set_preview_mesh(side.SOURCE, mannequin)
    ctrl.set_ik_rig(side.TARGET, rig(mesh, False))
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
    if len(poses) != 46:
        raise RuntimeError("Expected the two-stride 30 Hz Quinn walk")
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
CUT = [
    (0, GUARD), (9, (-2, -7, 4, -9, -6, 46, 136, 59, -8)),
    (22, (-10, -11, 3, -31, -22, 27, 181, 126, -19)),
    (28, (-6, -9, 8, -14, -11, 52, 172, 87, -5)),
    (34, (7, -13, 12, 19, 5, 73, 133, 5, 9)),
    (42, (9, -12, 15, 31, 20, 53, 109, -24, 28)),
    (51, (1, -9, 10, 9, 8, 46, 119, 17, 9)), (62, GUARD), (69, GUARD),
]
THRUST = [
    (0, GUARD), (10, GUARD), (22, (-9, -11, 14, -24, -17, 34, 125, 9, -7)),
    (31, (21, -14, 11, 8, 2, 70, 144, 3, 0)),
    (36, (27, -16, 12, 11, 2, 78, 140, 1, 0)),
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


def strike(mesh, solver, control):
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
    for bone, point in (("LeadFoot", V(17, 28, 13)), ("RearFoot", V(-21, -30, 13)),
                        ("Grip", middle + half), ("GuardGrip", middle - half)):
        goal = ue.IKRigGoal()
        goal.name, goal.bone_name = bone + "Goal", bone
        goal.position = point
        goal.position_space = ue.IKRigGoalSpace.COMPONENT
        goal.position_alpha, goal.rotation_alpha = 1., 0.
        goals.append(goal)
    return EVAL.solve_ik_rig(solver, pose, goals, mesh)


def save(mesh, action, poses):
    factory = ue.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", mesh.skeleton)
    factory.set_editor_property("preview_skeletal_mesh", mesh)
    name = mesh.get_name() + action
    clip = TOOLS.create_asset(name, "/Game/Motion", ue.AnimSequence, factory)
    ctrl = clip.controller
    ctrl.open_bracket("Bake " + name)
    try:
        ctrl.set_frame_rate(ue.FrameRate(30, 1))
        ctrl.set_number_of_frames(ue.FrameNumber(len(poses) - 1))
        for bone in POSE.get_bone_names(poses[0]):
            if not ctrl.add_bone_curve(bone):
                raise RuntimeError(f"Cannot create {bone} on {name}")
            track = [POSE.get_bone_pose(p, bone, LOCAL) for p in poses]
            if not ctrl.set_bone_track_keys(bone, [t.translation for t in track], [t.rotation for t in track],
                                            [t.scale3d for t in track]):
                raise RuntimeError(f"Missing {bone} on {name}")
    finally:
        ctrl.close_bracket()
    if not ue.EditorAssetLibrary.save_loaded_asset(clip, False):
        raise RuntimeError("Could not save " + name)
    ue.log(f"Quest motion {name} {len(poses)} keys. Pelvis {position(poses[0], 'Pelvis')}")


mannequin = ue.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple")
loop = ue.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd")
source = rig(mannequin, True)
for hero in ("Aspen", "Rowan"):
    body = ue.load_asset("/Game/Figures/" + hero)
    save(body, "Walk", walk(body, mannequin, source, loop))
    solver = limbs(body)
    for label, controls in (("Guard", [(0, GUARD), (1, GUARD)]), ("Cut", CUT), ("Thrust", THRUST)):
        save(body, label, [strike(body, solver, key) for key in keys(controls)])
import validate_scenery
validate_scenery.require("/Game/Motion")
(Path(__file__).parent / "motion.complete").write_text("ok\n")
