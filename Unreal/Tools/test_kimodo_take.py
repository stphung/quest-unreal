"""Exercise private exports without the generator, an Unreal installation or a model."""
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import kimodo_take
import study_motion


class KimodoTake(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name) / "Round2/Cut3.json"
        self.sidecar = self.path.with_suffix(".prompt.json")
        source = Path(__file__).resolve().parents[1] / "Motion/Cleave.json"
        self.tracks = json.loads(source.read_bytes())
        self.settings = json.loads(source.with_suffix(".prompt.json").read_bytes())
        del self.settings["track"]

    def test_text_only_preserves_exact_prompt_and_tracks(self):
        self.settings.update(prompt="  Lift the sword.\nSwing down — recover.  ", pose_constraints=[])
        kimodo_take.save(self.path, self.tracks, self.settings)
        self.assertEqual(json.loads(self.path.read_bytes()), self.tracks)
        self.assertEqual(kimodo_take.validate(self.path), dict(self.settings, track="Cut3.json"))

    def test_explicit_constraint_only_trial_can_omit_scale(self):
        private = {bone: [key[:7] for key in keys] for bone, keys in self.tracks.items()}
        self.settings["prompt"] = ""
        kimodo_take.save(self.path, private, self.settings)
        self.assertEqual(kimodo_take.validate(self.path)["prompt"], "")
        self.assertEqual(json.loads(self.path.read_bytes()), private)

    def test_missing_text_is_never_inferred(self):
        del self.settings["prompt"]
        for changes in ({}, {"prompt": None}, {"prompt": " "}, {"prompt": "", "pose_constraints": []}):
            with self.subTest(changes=changes), self.assertRaisesRegex(ValueError, "prompt"):
                kimodo_take.save(self.path, self.tracks, dict(self.settings, **changes))
        self.assertFalse(self.path.parent.exists())

    def test_neither_file_can_overwrite_an_earlier_trial(self):
        self.path.parent.mkdir()
        for old, other in ((self.path, self.sidecar), (self.sidecar, self.path)):
            old.write_text("earlier trial")
            with self.assertRaises(FileExistsError):
                kimodo_take.save(self.path, self.tracks, self.settings)
            self.assertEqual(old.read_text(), "earlier trial")
            self.assertFalse(other.exists())
            old.unlink()

    def test_validate_checks_the_saved_record_against_the_tracks(self):
        kimodo_take.save(self.path, self.tracks, self.settings)
        record = kimodo_take.validate(self.path)
        pose = record["pose_constraints"][0]
        failures = [
            dict(track="Another.json"), dict(model=""), dict(seed=True), dict(variation_index=4),
            dict(frames=69), dict(fps=0), dict(steps=-1), dict(post_processing=1),
            dict(pose_constraints=[dict(pose, frame=70)]), dict(pose_constraints=[dict(pose, targets={})]),
            dict(pose_constraints=[dict(pose, targets={"LeftHand": {"location_cm": [0, 1, 2]}})]),
        ]
        for changes in failures:
            self.sidecar.write_text(json.dumps(dict(record, **changes)))
            with self.subTest(change=changes), self.assertRaises(ValueError):
                kimodo_take.validate(self.path)
        self.sidecar.write_text(json.dumps(record))
        del self.tracks["LeftHand"]
        self.path.write_text(json.dumps(self.tracks))
        with self.assertRaisesRegex(ValueError, "LeftHand"):
            kimodo_take.validate(self.path)

    def test_cut_stops_before_staging_without_a_compatible_record(self):
        kimodo_take.save(self.path, self.tracks, dict(self.settings, fps=24))
        with patch("sys.argv", ["study_motion.py", "--cut", str(self.path)]), \
                patch.object(study_motion.build_art, "ROOT", Path(self.path.parent)), \
                patch.object(study_motion.build_art, "staging_project") as stage:
            for reason in ("30 Hz", "Cut3.prompt.json"):
                with patch("sys.stderr", new_callable=io.StringIO) as message, self.assertRaises(SystemExit):
                    study_motion.main()
                self.assertIn(reason, message.getvalue())
                stage.assert_not_called()
                self.sidecar.unlink(missing_ok=True)

    def test_private_cut_checks_its_own_record_before_creating_a_project(self):
        kimodo_take.save(self.path, self.tracks, dict(self.settings, action="Cleave", contact_frame=34))
        with patch("sys.argv", ["study_motion.py", "--cut", str(self.path)]), \
                patch.object(study_motion.build_art, "ROOT", self.path.parent), \
                patch.object(study_motion.tempfile, "mkdtemp", side_effect=RuntimeError("Creating project")) as stage:
            with self.assertRaisesRegex(RuntimeError, "Creating project"):
                study_motion.main()
            stage.assert_called_once()
            self.sidecar.write_text(json.dumps(dict(kimodo_take.validate(self.path), contact_frame=35)))
            with patch("sys.stderr", new_callable=io.StringIO) as message, self.assertRaises(SystemExit):
                study_motion.main()
            self.assertIn("contact_frame", message.getvalue())
            stage.assert_called_once()
