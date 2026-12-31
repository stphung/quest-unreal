"""The private comparison must never change the inputs to an ordinary build."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import build_motion as motion
import study_motion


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
                     self.relaxed / "Animations/Walk/M_Relaxed_Walk_Loop_F.uasset",
                     self.root / "bake_motion.py", self.root / "Cleave.json"):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()

    def bake(self, name, **options):
        stage = self.root / name
        (stage / "Tools").mkdir(parents=True)
        flags = []

        def editor(project, log, *args):
            flags.extend(args)
            (project / "Tools/motion.complete").touch()

        with patch.object(motion.host, "ENGINE", self.engine), patch.object(motion.host, "free_port", return_value=8888):
            motion.bake(stage, self.root, self.root, self.root, lambda _: (), editor, **options)
        return stage, flags

    def test_private_sources_are_explicit(self):
        study, plugins = self.bake("study", sample=self.sample, cut=self.root / "Cleave.json")
        self.assertTrue((study / "Content/Characters/UEFN_Mannequin").is_dir())
        self.assertTrue((study / "Tools/Cleave.json").is_file())
        self.assertIn("-EnablePlugins=IKRig,Kimodo,AnimGenOffline,PoseSearch", plugins)
        game, plugins = self.bake("game")
        self.assertTrue((game / "Content/Characters/Mannequins").is_dir())
        self.assertFalse((game / "Content/Characters/UEFN_Mannequin").exists())
        self.assertFalse((game / "Tools/Cleave.json").exists())
        self.assertIn("-EnablePlugins=IKRig", plugins)

    def test_missing_sample_never_substitutes_quinn(self):
        with self.assertRaisesRegex(RuntimeError, "Game Animation Sample"):
            self.bake("missing", sample=self.root)

    def test_edge_follows_tip_through_the_actual_cue(self):
        log = self.root / "MotionCut.log"
        tip = "Quest gesture malePlain {} " + "0 " * 11 + "{} 0 0"
        rows = [tip.format(22, -2), "Quest edge malePlain 23 1 0 0 0 1 0", tip.format(24, 2)]
        log.write_text("\n".join(rows))
        shots = ["malePlain", "malePlainMiss", "malePlainCancel"]
        self.assertEqual(study_motion.edges(log, shots), {"malePlain": 0})
        rows[1] = "Quest edge malePlain 23 0 1 0 1 0 0"
        log.write_text("\n".join(rows))
        self.assertEqual(study_motion.edges(log, shots), {"malePlain": 90})
        for broken in (rows[1:], rows + rows[:1], [*rows[:2], tip.format(24, "nan")]):
            log.write_text("\n".join(broken))
            with self.assertRaises(ValueError):
                study_motion.edges(log, shots)
