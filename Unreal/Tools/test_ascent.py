"""Run the real ascent.py with a stand-in for Cargo."""
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

UNREAL = Path(__file__).resolve().parents[1]


class AscentTest(unittest.TestCase):
    def test_the_private_clock_never_reaches_the_library_that_people_play(self):
        with TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            for name in ("Unreal/Tools/ascent.py", "Unreal/Bridge/Cargo.toml", "Unreal/Bridge/build.rs"):
                target = root / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(UNREAL.parent / name, target)
            (root / "QuestCore/src").mkdir(parents=True)
            (root / "QuestCore/build.rs").touch()
            real = root / "Unreal/Bridge/target"
            script = str(root / "Unreal/Tools/ascent.py")
            # A shell script named cargo on PATH cannot intercept cargo.exe on Windows.
            with patch.dict(os.environ, CARGO_TARGET_DIR=str(real)), patch.object(sys, "argv", [script, "--build"]), \
                    patch.object(subprocess, "run") as cargo, self.assertRaises(SystemExit) as done:
                runpy.run_path(script, run_name="__main__")
            self.assertIsNone(done.exception.code)
            cargo.assert_called_once()
            self.assertEqual(cargo.call_args.args[0][:2], ["cargo", "test"])
            self.assertIn("--no-run", cargo.call_args.args[0])
            used = Path(cargo.call_args.kwargs["env"]["CARGO_TARGET_DIR"])
            self.assertIn(root / "Unreal/Saved/Ascent", used.parents)
            self.assertNotEqual(real, used)


if __name__ == "__main__":
    unittest.main()
