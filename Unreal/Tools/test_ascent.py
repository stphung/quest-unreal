"""Run the real ascent.py with a stand-in for Cargo."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

import stand_in

UNREAL = Path(__file__).resolve().parents[1]


class AscentTest(unittest.TestCase):
    def test_the_private_clock_never_reaches_the_library_that_people_play(self):
        with TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            for name in ("Unreal/Tools/ascent.py", "Unreal/Tools/host.py", "Unreal/Tools/playclock.py",
                         "Unreal/Bridge/Cargo.toml",
                         "Unreal/Bridge/build.rs"):
                target = root / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(UNREAL.parent / name, target)
            (root / "QuestCore/src").mkdir(parents=True)
            (root / "QuestCore/build.rs").touch()
            cargo = root / "bin/cargo"
            stand_in.program(cargo, 'import os, sys\n'
                                    'assert sys.argv[1] == "test" and "--no-run" in sys.argv\n'
                                    'assert os.environ["CARGO_BUILD_BUILD_DIR"] == os.environ["CARGO_TARGET_DIR"]\n'
                                    'open(os.environ["SEEN"], "w").write(os.environ["CARGO_TARGET_DIR"])')
            real = root / "Unreal/Bridge/target"
            env = {**os.environ, "PATH": f"{cargo.parent}{os.pathsep}{os.environ['PATH']}", "SEEN": str(root / "seen"),
                   "CARGO_TARGET_DIR": str(real), "CARGO_BUILD_BUILD_DIR": str(real)}
            subprocess.run([sys.executable, "-B", str(root / "Unreal/Tools/ascent.py"), "--build"], env=env,
                           check=True, stdout=subprocess.DEVNULL)
            used = Path((root / "seen").read_text().strip())
            self.assertIn(root / "Unreal/Saved/Ascent", used.parents)
            self.assertNotEqual(real, used)


if __name__ == "__main__":
    unittest.main()
