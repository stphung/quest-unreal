"""The private comparison must never change the inputs to an ordinary build."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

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
                     self.quinn / "Meshes/SKM_Manny_Simple.uasset",
                     self.relaxed / "Animations/Walk/M_Relaxed_Walk_Loop_F.uasset",
                     self.relaxed / "Animations/Idle/M_Relaxed_Stand_Idle_Loop.uasset",
                     self.root / "bake_motion.py"):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        self.source = self.root / "Motion/Cleave.json"
        self.source.parent.mkdir()
        for path in motion.SOURCES:
            (self.root / path).write_bytes((Path(__file__).resolve().parents[1] / path).read_bytes())

    def bake(self, name, **options):
        stage = self.root / name
        (stage / "Tools").mkdir(parents=True)
        flags = []

        def editor(project, log, *args):
            flags.extend(args)
            (project / "Tools/motion.complete").touch()

        with patch.object(motion.host, "ENGINE", self.engine), patch.object(motion.host, "free_port", return_value=8888):
            motion.bake_tracks(stage, self.root, self.root, self.root, lambda _: (), editor, **options)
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
        study, plugins = self.bake("study", sample=self.sample, cut=private)
        self.assertTrue((study / "Content/Characters/UEFN_Mannequin").is_dir())
        self.assertEqual((study / "Tools/Cleave.json").read_bytes(), private.read_bytes())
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

    def test_both_roster_clips_are_built_from_the_requested_source(self):
        for hero in motion.HEROES:
            self.assertIn(Path("Content/Motion") / (hero + "Idle.uasset"), motion.MOTION)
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
