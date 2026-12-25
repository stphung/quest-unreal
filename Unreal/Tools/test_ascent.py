"""Run the real ascent.py with a stand-in for Cargo."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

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
            cargo = root / "bin/cargo"
            cargo.parent.mkdir()
            cargo.write_text('#!/bin/bash\necho "$CARGO_TARGET_DIR" > "$SEEN"\n')
            cargo.chmod(0o755)
            real = root / "Unreal/Bridge/target"
            env = {**os.environ, "PATH": f"{cargo.parent}:{os.environ['PATH']}", "SEEN": str(root / "seen"),
                   "CARGO_TARGET_DIR": str(real)}
            subprocess.run([sys.executable, "-B", str(root / "Unreal/Tools/ascent.py"), "--build"], env=env,
                           check=True, stdout=subprocess.DEVNULL)
            used = Path((root / "seen").read_text().strip())
            self.assertIn(root / "Unreal/Saved/Ascent", used.parents)
            self.assertNotEqual(real, used)


if __name__ == "__main__":
    unittest.main()
