"""The private comparison must never change the inputs to an ordinary build."""
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock, patch

import build_art
import build_motion as motion
import check_hero_motion
import kimodo_take


class MotionSources(unittest.TestCase):
    def test_each_performance_keeps_its_generation_record(self):
        folder = Path(__file__).resolve().parents[1] / "Motion"
        tracks = {p for p in folder.rglob("*.json") if not p.name.endswith(".prompt.json")}
        self.assertEqual({folder.parent / p for p in motion.SOURCES}, tracks)
        self.assertEqual(set(folder.rglob("*.prompt.json")), {p.with_suffix(".prompt.json") for p in tracks})
        for source in tracks:
            with self.subTest(track=source.name):
                record = kimodo_take.validate(source)
                self.assertEqual((record["skeleton"], record["frames"], record["fps"]), ("soma_neutral", 70, 30))


class SharedBake(unittest.TestCase):
    def setUp(self):
        self.engine = MagicMock()
        with patch.dict("sys.modules", unreal=self.engine):
            import bake_motion
        self.bake = bake_motion
        self.mesh = SimpleNamespace(skeleton=object(), get_name=lambda: "SKM_Quinn_Simple")
        self.clip = MagicMock()
        self.engine.AnimationLibrary.get_num_frames.return_value = 2

    def test_native_clips_bypass_ik_retargeting(self):
        self.clip.get_editor_property.return_value = self.mesh.skeleton
        self.bake.POSE.get_anim_pose_at_frame.side_effect = lambda clip, frame, opts: frame
        self.assertEqual(self.bake.frames(self.mesh, None, self.clip), [0, 1, 2])
        self.engine.AnimPoseEvaluationOptions.return_value.set_editor_property.assert_not_called()
        self.bake.EVAL.retarget_frames.assert_not_called()

    def test_refuse_mesh_indices_before_editing_a_full_skeleton(self):
        self.clip.get_editor_property.return_value = self.mesh.skeleton
        with patch.object(self.bake.POSE, "get_bone_names", side_effect=(range(89), range(161))):
            with self.assertRaisesRegex(RuntimeError, "complete Skeleton"):
                self.bake.frames(self.mesh, None, self.clip)
        self.bake.EVAL.retarget_frames.assert_not_called()

    def test_incompatible_clip_requires_a_matching_route_and_all_frames(self):
        source = SimpleNamespace(skeleton=object())
        route = object()
        with self.assertRaisesRegex(RuntimeError, "Unexpected source skeleton"):
            self.bake.frames(self.mesh, source, self.clip, route)
        self.clip.get_editor_property.return_value = source.skeleton
        with self.assertRaisesRegex(RuntimeError, "Unexpected source skeleton"):
            self.bake.frames(self.mesh, source, self.clip)
        self.bake.EVAL.retarget_frames.return_value = [0, 1]
        with self.assertRaisesRegex(RuntimeError, "Incomplete retarget"):
            self.bake.frames(self.mesh, source, self.clip, route)
        self.bake.EVAL.retarget_frames.return_value = [0, 1, 2]
        self.assertEqual(self.bake.frames(self.mesh, source, self.clip, route), [0, 1, 2])

    def test_original_tracks_must_match_the_installed_neutral_skeleton(self):
        source = Path(__file__).resolve().parents[1] / "Motion/Cleave.json"
        bones = set(json.loads(source.read_bytes()))
        for expected in (bones - {"Jaw"}, bones | {"MissingJoint"}):
            with self.subTest(count=len(expected)), patch.object(self.bake.POSE, "get_bone_names", return_value=expected), \
                    self.assertRaisesRegex(ValueError, "Wrong SOMA tracks"):
                self.bake.take(self.mesh, source)

    def test_gait_uses_the_first_stock_left_marker_and_full_idle(self):
        lib = self.engine.AnimationLibrary
        lib.get_animation_sync_markers.return_value = [
            SimpleNamespace(marker_name=side, time=time) for side, time in (("L", .9), ("R", .1), ("L", .3))]
        self.engine.load_asset.return_value = self.clip
        self.clip.get_editor_property.return_value = self.mesh.skeleton
        manny = SimpleNamespace(skeleton=self.mesh.skeleton)
        with tempfile.TemporaryDirectory() as tmp, patch.object(self.bake, "save") as save, \
                patch.object(self.bake, "effectors", side_effect=lambda p: p), patch.object(self.bake, "move") as move:
            poses = list(range(3))
            self.bake.POSE.get_anim_pose_at_frame.side_effect = lambda clip, frame, opts: poses[frame]
            self.bake.locomotion(Path(tmp) / "Tools", self.mesh, manny, None)
            self.assertEqual([c.args[:2] for c in move.call_args_list], [(i, "root") for i in poses])
            walk, idle = save.call_args_list
            self.assertEqual(walk.args[1], "HeroWalk")
            self.assertEqual(walk.args[3:], (("LeadHeel", .3), self.clip))
            self.assertEqual(idle.args, (manny, "HeroIdle", poses))
            lib.get_animation_sync_markers.return_value = []
            with self.assertRaisesRegex(RuntimeError, "Missing left foot"):
                self.bake.locomotion(Path(tmp) / "Tools", self.mesh, manny, None)


class MotionStudy(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.engine = self.root / "Engine"
        self.sample = self.root / "Sample"
        self.quinn = self.root / "Templates/TemplateResources/High/Characters/Content/Mannequins"
        self.relaxed = self.sample / "Content/Characters/UEFN_Mannequin"
        for path in (self.quinn / "Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.uasset",
                     self.quinn / "Anims/Unarmed/MM_Idle.uasset",
                     self.quinn / "Meshes/SK_Mannequin.uasset",
                     self.quinn / "Meshes/SKM_Quinn_Simple.uasset",
                     self.quinn / "Meshes/SKM_Manny_Simple.uasset",
                     self.relaxed / "Animations/Walk/M_Relaxed_Walk_Loop_F.uasset",
                     self.relaxed / "Animations/Idle/M_Relaxed_Stand_Idle_Loop.uasset",
                     self.root / "bake_motion.py"):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        self.source = self.root / "Motion/Cleave.json"
        self.source.parent.mkdir()
        for path in motion.SOURCES:
            for file in (path, path.with_suffix(".prompt.json")):
                (self.root / file).write_bytes((Path(__file__).resolve().parents[1] / file).read_bytes())

    def bake(self, name, **options):
        stage = self.root / name
        (stage / "Tools").mkdir(parents=True)
        flags = []

        def editor(project, log, *args):
            flags.extend(args)
            (project / "Tools/motion.complete").touch()

        requested = []

        def packages(name):
            requested.append(name)
            return ()

        with patch.object(motion.host, "ENGINE", self.engine), patch.object(motion.host, "free_port", return_value=8888):
            motion.bake_tracks(stage, self.root, self.root, self.root, packages, editor, **options)
        self.assertCountEqual(requested, ("FieldBoar", "GrassHare"))
        return stage, flags

    def test_publish_only_runtime_mannequins_and_both_heads(self):
        files = set(motion.MOTION)
        self.assertEqual(len(files), len(motion.MOTION))
        self.assertIn(motion.MANNEQUIN / "Meshes/SK_Mannequin.uasset", files)
        for hero, body, head in (("Aspen", "Quinn", "AspenMain"), ("Rowan", "Manny", "Rowan")):
            self.assertIn(motion.MANNEQUIN / f"Meshes/SKM_{body}_Simple.uasset", files)
            self.assertIn(Path(f"Content/{hero}/Heads/SK_{head}Head.uasset"), files)
            self.assertIn(Path(f"Content/{hero}/Heads/MI_{body}_Collar01.uasset"), files)
        self.assertFalse(any("Anims" in p.parts for p in files))

    def test_one_sequence_per_action_serves_both_heroes(self):
        names = ("HeroWalk", "HeroIdle", "HeroGuard", "HeroCut", "HeroRise", "HeroCross", "HeroThrust",
                 "FieldBoarStrike", "GrassHareStrike")
        self.assertCountEqual(motion.TRACKS, [Path(f"Content/Motion/{name}.uasset") for name in names])
        self.assertEqual(set(motion.TRACKS), {p for p in motion.MOTION if p.parent == Path("Content/Motion")})

    def test_private_study_also_requires_the_shared_skeleton(self):
        (self.quinn / "Meshes/SK_Mannequin.uasset").unlink()
        with self.assertRaisesRegex(RuntimeError, "SK_Mannequin"):
            self.bake("study", sample=self.sample)

    def test_head_build_prefers_fresh_gallery_and_reuses_cached_gallery(self):
        gallery = Path("Art/Sculpt/Meadow.blend")
        stage = self.root / "stage"
        for fresh in (False, True):
            source = (stage if fresh else self.root) / gallery
            source.parent.mkdir(parents=True)
            source.touch()
            with patch.object(motion, "bake_tracks"), patch.object(motion, "bind_heads") as bind:
                motion.bake(stage, self.root, self.root, self.root, None, None)
                bind.assert_called_once_with(stage, source, self.root, self.root, None)

    def test_private_sources_are_explicit(self):
        private = self.root / "Cleave.json"
        take = json.loads(self.source.read_bytes())
        take["RightHand"][34][2] -= 5
        private.write_text(json.dumps(take))
        private.with_suffix(".prompt.json").write_bytes(self.source.with_suffix(".prompt.json").read_bytes())
        study, plugins = self.bake("study", sample=self.sample, cut=private)
        self.assertTrue((study / "Content/Characters/UEFN_Mannequin").is_dir())
        self.assertTrue((study / motion.MANNEQUIN / "Meshes/SK_Mannequin.uasset").is_file())
        self.assertEqual((study / "Tools/Cleave.json").read_bytes(), private.read_bytes())
        self.assertFalse(list(study.rglob("*.prompt.json")))
        self.assertIn("-EnablePlugins=IKRig,Kimodo,AnimGenOffline,PoseSearch", plugins)
        game, plugins = self.bake("game")
        self.assertTrue((game / "Content/Characters/Mannequins").is_dir())
        self.assertFalse((game / "Content/Characters/UEFN_Mannequin").exists())
        self.assertEqual((game / "Tools/Cleave.json").read_bytes(), self.source.read_bytes())
        self.assertNotEqual(private.read_bytes(), self.source.read_bytes())
        for action, (name, frame) in motion.STRIKES.items():
            for staging in (study, game):
                self.assertEqual(json.loads((staging / "Tools/strikes.json").read_text())[action], [name, frame])
                if action != "Cut":
                    self.assertEqual((staging / "Tools" / name).read_bytes(), (self.source.parent / name).read_bytes())
        self.assertIn("-EnablePlugins=IKRig,Kimodo,AnimGenOffline", plugins)
        self.assertTrue(any(flag.endswith("bRunPipInstallOnStartup=False") for flag in plugins))

    def test_shared_roster_idle_requires_the_requested_source(self):
        (self.relaxed / "Animations/Idle/M_Relaxed_Stand_Idle_Loop.uasset").unlink()
        with self.assertRaisesRegex(RuntimeError, "relaxed idle"):
            self.bake("missing_sample", sample=self.sample)
        self.bake("ordinary")
        (self.quinn / "Anims/Unarmed/MM_Idle.uasset").unlink()
        with self.assertRaisesRegex(RuntimeError, "Manny idle"):
            self.bake("missing_template")

    def test_missing_source_never_falls_back_to_controls(self):
        for path in motion.SOURCES:
            source = self.root / path
            data = source.read_bytes()
            source.unlink()
            with self.subTest(path=path), self.assertRaisesRegex(FileNotFoundError, path.name):
                self.bake("missing" + path.stem)
            source.write_bytes(data)

    def test_missing_record_stops_a_cached_build_and_a_direct_bake(self):
        with patch.object(build_art, "ROOT", self.root):
            inputs = build_art.motion_sources()
            self.assertIn(self.source, inputs)
            self.assertNotIn(self.source.with_suffix(".prompt.json"), inputs)
            self.source.with_suffix(".prompt.json").unlink()
            with self.assertRaisesRegex(FileNotFoundError, "Cleave.prompt.json"):
                build_art.motion_sources()
        with self.assertRaisesRegex(FileNotFoundError, "Cleave.prompt.json"):
            self.bake("unpaired")

    def test_shared_edit_keeps_original_generation_records(self):
        original = {p: p.read_bytes() for p in self.source.parent.glob("*.prompt.json")}
        take = json.loads(self.source.read_bytes())
        take["RightHand"][34][2] -= 5
        self.source.write_bytes(json.dumps(take).encode())
        stage, _ = self.bake("edited")
        self.assertEqual((stage / "Tools/Cleave.json").read_bytes(), self.source.read_bytes())
        self.assertEqual({p: p.read_bytes() for p in original}, original)

    def test_incompatible_records_stop_before_launching_unreal(self):
        path = self.root / "Motion/Thrust.prompt.json"
        record = json.loads(path.read_bytes())
        for field, value in (("track", "Rise.json"), ("skeleton", "manny"), ("fps", 24),
                             ("target_axes", "Y up in metres"), ("contact_frame", 34),
                             ("action", "Cross"), ("stance", "running"), ("guard_source", "Rise.json frame 0")):
            path.write_text(json.dumps(dict(record, **{field: value})))
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "Thrust"):
                self.bake("wrong_" + field)

    def test_bad_tracks_fail_before_launching_the_editor(self):
        take = json.loads(self.source.read_bytes())
        self.assertEqual(len(take), 31)
        for i, bad in enumerate(([], [0] * 10, [0, 0, 0, 0, 0, 0, 1, 0, 1, 1],
                                 [float("nan"), 0, 0, 0, 0, 0, 1, 1, 1, 1])):
            with self.subTest(sample=bad), self.assertRaisesRegex(ValueError, "RightHand"):
                take["RightHand"][34] = bad
                self.source.write_text(json.dumps(take))
                self.bake("bad" + str(i))
        take["RightHand"].pop()
        with self.assertRaisesRegex(ValueError, "70"):
            self.source.write_text(json.dumps(take))
            self.bake("short")

    def test_missing_sample_never_substitutes_quinn(self):
        with self.assertRaisesRegex(RuntimeError, "Game Animation Sample"):
            self.bake("missing", sample=self.root)

    def test_edge_follows_tip_through_the_actual_cue(self):
        log = self.root / "MotionCut.log"
        tip = "Quest gesture malePlain {} " + "0 " * 11 + "{} 0 0"
        rows = [tip.format(22, -2), "Quest edge malePlain 23 1 0 0 0 1 0", tip.format(23, 0), tip.format(24, 2)]
        log.write_text("\n".join(rows))
        shots = ["malePlain", "malePlainMiss", "malePlainCancel"]
        self.assertEqual(check_hero_motion.edges(log, shots), {"malePlain": 0})
        # The tip can cross the target going forward and immediately bounce
        # back. Its net travel still lines up perfectly with the bevel.
        log.write_text("\n".join([*rows[:2], tip.format(23, 3), rows[3]]))
        with self.assertRaisesRegex(ValueError, "reverses"):
            check_hero_motion.edges(log, shots)
        rows[1] = "Quest edge malePlain 23 0 1 0 1 0 0"
        log.write_text("\n".join(rows))
        self.assertEqual(check_hero_motion.edges(log, shots), {"malePlain": 90})
        for broken in (rows[1:], rows + rows[:1], [*rows[:3], tip.format(24, "nan")], rows[:2] + rows[3:]):
            log.write_text("\n".join(broken))
            with self.assertRaises(ValueError):
                check_hero_motion.edges(log, shots)
