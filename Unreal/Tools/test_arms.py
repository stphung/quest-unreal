"""Exercise the fitting log without an editor or a save."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import re
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import check_arms as arms


class ArmLog(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.logs = Path(folder.name)
        self.lines = [f"{arms.TAG}{suit} {side} {name} {limit} 0"
                      for suit in arms.WARDROBE for side in ("left", "right")
                      for name, (limit, _) in arms.LIMITS.items()]

    def read(self, lines):
        (self.logs / "Arms-test.log").write_text("\n".join(lines))
        with patch.object(arms, "LOGS", self.logs):
            return arms.measure("test", None, True)

    def test_invalid_samples(self):
        key = self.lines[0].rsplit(" ", 2)[0]
        for sample in ("nan 18", "inf 18", "-inf 18", "0 -1", "0 345", "0 missing"):
            with self.subTest(sample=sample), self.assertRaises(SystemExit):
                self.read([f"{key} {sample}", *self.lines[1:]])

    def test_duplicate_cannot_replace_a_failure(self):
        key = self.lines[0].rsplit(" ", 2)[0]
        for sample in ("nan", "100", "0"):
            with self.subTest(sample=sample), self.assertRaises(SystemExit):
                self.read([f"{key} {sample} 18", *self.lines])

    def test_log_precision(self):
        source = (Path(__file__).resolve().parents[1] / "Source/Quest/ArmStudy.cpp").read_text(encoding="utf-8")
        output = re.search(r"Quest arms %s %s %s (%[.0-9]+[fg]) %d", source)
        self.assertIsNotNone(output)
        self.assertEqual(float(output[1] % 1.504), 1.504)

    def test_limits(self):
        rows = self.read(self.lines)
        with redirect_stdout(StringIO()):
            self.assertEqual(arms.judge("test", rows), [])
            row = next(iter(rows.values()))
            for value in (1.504, float("nan"), float("inf"), -float("inf")):
                row["snap"] = value, arms.FRAMES - 1
                faults = arms.judge("test", rows)
                self.assertEqual(len(faults), 1)
                self.assertIn(str(value), faults[0])
