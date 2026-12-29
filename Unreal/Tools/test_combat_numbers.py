"""Run the HUD's combat number placement without an editor."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

import host


class CombatNumbers(unittest.TestCase):
    def test_placement(self):
        with TemporaryDirectory() as folder:
            test = host.compile_cpp(Path(__file__).with_suffix(".cpp"), Path(folder) / "numbers")
            subprocess.run([test], check=True)
