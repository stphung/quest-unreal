"""Sample compatible mannequin clips directly and retarget each original SOMA action once."""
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
MANNEQUINS = "/Game/Characters/Mannequins"
# Each named chain has a mannequin and a neutral Kimodo (SOMA) definition.
CHAINS = (
    ("Root", "root", "root"),
    ("Spine", "spine_01 spine_05", "Spine1 Chest"),
    ("Head", "neck_01 head", "Neck1 Head"),
    ("RightClavicle", "clavicle_r", "RightShoulder"),
    ("LeftClavicle", "clavicle_l", "LeftShoulder"),
    ("RightArm", "upperarm_r hand_r", "RightArm RightHand"),
    ("LeftArm", "upperarm_l hand_l", "LeftArm LeftHand"),
    ("RightLeg", "thigh_r foot_r", "RightLeg RightFoot"),
    ("LeftLeg", "thigh_l foot_l", "LeftLeg LeftFoot"),
    ("RightToe", "ball_r", "RightToeBase"),
    ("LeftToe", "ball_l", "LeftToeBase"),
)


def asset(path):
    result = ue.load_asset(path)
    if not result:
        raise RuntimeError(f"Missing motion input {path}")
    return result


def position(pose, bone):
    return POSE.get_bone_pose(pose, bone, WORLD).translation


def move(pose, bone, point=None, rotation=None):
    transform = POSE.get_bone_pose(pose, bone, WORLD)
    if point is not None:
        transform.translation = point
    if rotation is not None:
        transform.rotation = rotation * transform.rotation
    return POSE.set_bone_pose(pose, transform, bone, WORLD) or pose


def rig(mesh, soma=False):
    asset = TOOLS.create_asset("Rig" + mesh.get_name(), "/Game/Work", ue.IKRigDefinition, ue.IKRigDefinitionFactory())
    ctrl = ue.IKRigController.get_controller(asset)
    ctrl.set_skeletal_mesh(mesh)
    ctrl.set_retarget_root("Hips" if soma else "pelvis")
    for name, mannequin, neutral in CHAINS:
        ends = (neutral if soma else mannequin).split()
        ctrl.add_retarget_chain(name, ends[0], ends[-1], "")
    return asset


def retargeter(mesh, source, target, soma=False):
    route = TOOLS.create_asset(source.get_name() + mesh.get_name(), "/Game/Work", ue.IKRetargeter, ue.IKRetargetFactory())
    ctrl = ue.IKRetargeterController.get_controller(route)
    side = ue.RetargetSourceOrTarget
    ctrl.set_ik_rig(side.SOURCE, rig(source, soma))
    ctrl.set_preview_mesh(side.SOURCE, source)
    ctrl.set_ik_rig(side.TARGET, target)
    ctrl.set_preview_mesh(side.TARGET, mesh)
    if not ctrl.get_num_retarget_ops():
        ctrl.add_default_ops()
    ctrl.auto_map_chains(ue.AutoMapChainType.EXACT, True)
    ctrl.auto_align_bones("clavicle_l clavicle_r upperarm_l lowerarm_l upperarm_r lowerarm_r thigh_l calf_l thigh_r calf_r".split(),
                          ue.RetargetAutoAlignMethod.CHAIN_TO_CHAIN, side.TARGET)
    return route


def frames(mesh, source, clip, route=None):
    count = ue.AnimationLibrary.get_num_frames(clip) + 1
    skeleton = clip.get_editor_property("skeleton")
    if skeleton == mesh.skeleton:
        # SetBonePose uses Skeleton parent indices in UE 5.9. Edit the full
        # SK_Mannequin pose and select the 89 Simple tracks by name at save.
        options = ue.AnimPoseEvaluationOptions()
        poses = [POSE.get_anim_pose_at_frame(clip, i, options) for i in range(count)]
        if len(POSE.get_bone_names(poses[0])) != len(POSE.get_bone_names(POSE.get_reference_pose(skeleton))):
            raise RuntimeError(f"Expected the complete Skeleton before editing {clip.get_name()}")
        return poses
    if not route or skeleton != source.skeleton:
        raise RuntimeError(f"Unexpected source skeleton for {clip.get_name()}")
    poses = EVAL.retarget_frames(route, clip, 0, -1, [], source, mesh)
    if len(poses) != count:
        raise RuntimeError(f"Incomplete retarget of {clip.get_name()} onto {mesh.get_name()}")
    return poses


def legs(mesh):
    asset = TOOLS.create_asset("Contact" + mesh.get_name(), "/Game/Work", ue.IKRigDefinition, ue.IKRigDefinitionFactory())
    ctrl = ue.IKRigController.get_controller(asset)
    ctrl.set_skeletal_mesh(mesh)
    ctrl.set_retarget_root("pelvis")
    for side in ("l", "r"):
        index = ctrl.add_solver("/Script/IKRig.IKRigLimbSolver")
        ctrl.set_start_bone("thigh_" + side, index)
        end = "foot_" + side
        goal = ctrl.add_new_goal(end + "Goal", end)
        if not ctrl.connect_goal_to_solver(goal, index):
            raise RuntimeError("Could not set up " + end)
    return asset


def planted(mesh, solver, poses):
    # These strikes share a stationary guard. Keep the captured weight shift in
    # the pelvis while the route owns world travel and IK Rig holds each sole.
    goals = []
    for bone in ("foot_l", "foot_r"):
        anchor = POSE.get_bone_pose(poses[0], bone, WORLD)
        goal = ue.IKRigGoal()
        goal.name, goal.bone_name = bone + "Goal", bone
        goal.position, goal.rotation = anchor.translation, anchor.rotation.rotator()
        goal.position_space = goal.rotation_space = ue.IKRigGoalSpace.COMPONENT
        goal.position_alpha = goal.rotation_alpha = 1.
        goals.append(goal)
    root = POSE.get_bone_pose(poses[0], "root", LOCAL)
    result = []
    for pose in poses:
        hips = POSE.get_bone_pose(pose, "pelvis", WORLD)
        pose = POSE.set_bone_pose(pose, root, "root", LOCAL) or pose
        pose = POSE.set_bone_pose(pose, hips, "pelvis", WORLD) or pose
        result.append(EVAL.solve_ik_rig(solver, pose, goals, mesh))
    return result


def effectors(pose):
    # SOMA has no auxiliary mannequin IK chains. Seed the graph's effectors
    # from the finished pose in component space, parent before children.
    for bone, target in (("ik_foot_root", "root"), ("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"),
                         ("ik_hand_root", "root"), ("ik_hand_gun", "hand_r"),
                         ("ik_hand_l", "hand_l"), ("ik_hand_r", "hand_r")):
        at = POSE.get_bone_pose(pose, target, WORLD)
        pose = POSE.set_bone_pose(pose, at, bone, WORLD) or pose
    return pose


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


def take(mesh, path):
    data = json.loads(path.read_text())
    expected = {str(b) for b in POSE.get_bone_names(POSE.get_reference_pose(mesh.skeleton))}
    if set(data) != expected:
        raise ValueError(f"Wrong SOMA tracks, check {sorted(expected ^ set(data))}")

    def local(row):
        transform = ue.Transform()
        transform.translation, transform.rotation, transform.scale3d = V(*row[:3]), ue.Quat(*row[3:7]), V(*row[7:])
        return transform

    tracks = ((bone, [local(row) for row in data[bone]]) for bone in data)
    return sequence(mesh, path.stem, "/Game/Work", len(data["root"]), tracks)


def save(mesh, name, poses, marker=None, walk_source=None):
    # The Simple meshes expose 89 joints. Their shared Skeleton also contains
    # higher-detail bones which must not become required playback tracks.
    editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
    bones = [str(b.name) for b in editor.list_bones(mesh)]
    available = {str(b).casefold() for b in POSE.get_bone_names(poses[0])}
    missing = [b for b in bones if b.casefold() not in available]
    if not bones or missing:
        raise ValueError(f"Incomplete pose on {name}, missing {missing}")
    tracks = ((bone, [POSE.get_bone_pose(p, bone, LOCAL) for p in poses]) for bone in bones)
    clip = sequence(mesh, name, "/Game/Motion", len(poses), tracks)
    if marker:
        cue, seconds = marker
        ue.AnimationLibrary.add_animation_notify_track(clip, "Quest")
        ue.AnimationLibrary.add_animation_sync_marker(clip, cue, seconds, "Quest")
    if walk_source:
        # Retain the source gait's markers and curves alongside its in-place keys.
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


def locomotion(folder, quinn, manny, target):
    source, route = quinn, None
    if (folder.parent / "Content/Characters/UEFN_Mannequin").is_dir():
        sample = "/Game/Characters/UEFN_Mannequin"
        source = asset(sample + "/Meshes/SKM_UEFN_Mannequin")
        walk = asset(sample + "/Animations/Walk/M_Relaxed_Walk_Loop_F")
        idle = asset(sample + "/Animations/Idle/M_Relaxed_Stand_Idle_Loop")
        if any(clip.get_editor_property("skeleton") != quinn.skeleton for clip in (walk, idle)):
            route = retargeter(quinn, source, target)
    else:
        walk = asset(MANNEQUINS + "/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd")
        idle = asset(MANNEQUINS + "/Anims/Unarmed/MM_Idle")

    left = [m.time for m in ue.AnimationLibrary.get_animation_sync_markers(walk)
            if str(m.marker_name).casefold() == "l"]
    if not left:
        raise RuntimeError(f"Missing left foot sync markers on {walk.get_name()}")
    walking = frames(quinn, source, walk, route)
    # Remove only root travel. Quest's route advances the visible body.
    save(quinn, "HeroWalk", [effectors(move(pose, "root", V())) for pose in walking],
         ("LeadHeel", min(left)), walk)
    standing = manny if idle.get_editor_property("skeleton") == manny.skeleton else quinn
    poses = frames(standing, source, idle, route)
    if route:
        # The private sample's root moves. Hold it still and close its loop.
        root = POSE.get_bone_pose(poses[0], "root", LOCAL)
        poses = [POSE.set_bone_pose(pose, root, "root", LOCAL) or pose for pose in poses]
        poses[-1] = poses[0]
    save(standing, "HeroIdle", [effectors(pose) for pose in poses])


def bake(folder):
    quinn = asset(MANNEQUINS + "/Meshes/SKM_Quinn_Simple")
    manny = asset(MANNEQUINS + "/Meshes/SKM_Manny_Simple")
    if quinn.skeleton != manny.skeleton or quinn.skeleton != asset(MANNEQUINS + "/Meshes/SK_Mannequin"):
        raise ValueError("Both Simple meshes must use the installed SK_Mannequin skeleton")
    target = rig(quinn)
    locomotion(folder, quinn, manny, target)

    neutral = asset("/Kimodo/Characters/Soma/soma_neutral")
    route = retargeter(quinn, neutral, target, soma=True)
    solver = legs(quinn)
    for action, (path, cue) in json.loads((folder / "strikes.json").read_text()).items():
        clip = take(neutral, folder / path)
        poses = planted(quinn, solver, frames(quinn, neutral, clip, route))
        ready = [effectors(pose) for pose in poses]
        if action == "Cut":
            save(quinn, "HeroGuard", [ready[0], ready[0]])
        save(quinn, "Hero" + action, ready, ("Contact", cue / 30))

    for creature in ("FieldBoar", "GrassHare"):
        body = asset("/Game/Figures/" + creature)
        save(body, creature + "Strike", [charge(body, creature == "GrassHare", i) for i in range(31)],
             ("Contact", 12 / 30))
    import validate_scenery
    validate_scenery.require("/Game/Motion")
    (folder / "motion.complete").write_text("ok\n")


if __name__ == "__main__":
    bake(Path(__file__).parent)
