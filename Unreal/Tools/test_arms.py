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
                      for name, (limit, _) in arms.LIMITS.items()] + list(holds())

    def read(self, lines, figure="test"):
        (self.logs / f"Arms-{figure}.log").write_text("\n".join(lines))
        with patch.object(arms, "LOGS", self.logs):
            return arms.measure(figure, None, True)

    def test_aspen_front_panels(self):
        coats = [f"Quest coat {suit} 26.168 25.857 29.812 30.583 7.834 30.1 29.1 32.9"
                 for suit, armored in arms.WARDROBE.items() if armored]
        riding = "Quest riding coat Bare 25.062 22.729 19.088 19.205"
        log = "\n".join([*self.lines, riding, *coats])
        self.read([log], "female")
        # The original hip, hem and lip measurements all passed even
        # with the shirt coming through on just one side of the seam.
        for pair, fault in (("19.088 19.205", "16.28 19.205"), ("19.088 19.205", "19.088 16.10"),
                            ("30.1 29.1", "26.1 29.1"), ("30.1 29.1", "30.1 21.14"),
                            ("29.1 32.9", "29.1 17.4"), ("30.1 29.1", "30.1"),
                            ("19.088 19.205", "nan 19.205")):
            with self.subTest(fault=fault), self.assertRaises(SystemExit):
                self.read([log.replace(pair, fault, 1)], "female")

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
        rows, faults = self.read(self.lines)
        self.assertEqual(faults, [])
        with redirect_stdout(StringIO()):
            self.assertEqual(arms.judge("test", rows), [])
            row = next(iter(rows.values()))
            for value in (1.504, float("nan"), float("inf"), -float("inf")):
                row["snap"] = value, arms.FRAMES - 1
                faults = arms.judge("test", rows)
                self.assertEqual(len(faults), 1)
                self.assertIn(str(value), faults[0])


def holds():
    for suit in arms.WARDROBE:
        offset = {"Lancer": "46 0", "Legendary": "-21 0", "God": "-18 0"}.get(suit, "12 40")
        for frame in range(252, 313):
            yield f"Quest exercise grip {suit} {frame} {offset}"


class WeaponExercise(unittest.TestCase):
    def test_inspection_keeps_the_selected_weapons_and_original_camera_indices(self):
        suits = {name: {"equipment": [[(models or ["Starter"])[0]]]} for name, models in arms.WARDROBE.items()}
        views = arms.views(suits, ("Bare", "Lancer", "Legendary"), ("side", "front"))
        self.assertEqual(len(views), 6)
        self.assertEqual(views["Bare_side"], dict(equipment=[["Starter"]], armView=1))
        self.assertEqual(views["Lancer_front"], dict(equipment=[["Spear"]], armView=0))
        self.assertEqual(views["Legendary_side"]["equipment"], [["Greatsword"]])
        self.assertEqual(arms.views(suits, None, ("side",))["Light_side"]["equipment"], [["Greatsword"]])
        self.assertEqual(suits["Common"]["equipment"], [["Dagger"]])

    def test_both_lancer_shoulders_still_fail_at_frame_279_with_a_correct_guide(self):
        self.assertEqual(arms.check_grips(holds(), "male"), [])
        row = {name: (limit, 279) for name, (limit, _) in arms.LIMITS.items()}
        row["strap"] = (61., 279)
        with redirect_stdout(StringIO()):
            faults = arms.judge("male", {("Lancer", side): row for side in ("right", "left")})
        self.assertEqual(len(faults), 2)
        for side in ("right", "left"):
            self.assertTrue(any(f"Lancer {side}, frame 279" in fault for fault in faults))

    def test_full_hold(self):
        self.assertEqual(arms.check_grips(holds(), "male"), [])

    def test_correct_palms_cannot_hide_an_intersection(self):
        rows = [*holds(), "Quest shaft crosses chest Lancer 279"]
        fault, = arms.check_grips(rows, "female")
        self.assertIn("Lancer frame 279, spear crosses the chest", fault)

    def test_wrong_side_and_missed_shaft(self):
        for name, offset in (("Bare", "-21 0"), ("Lancer", "-21 0"), ("Lancer", "46 4"),
                             ("Lancer", "110 0"), ("Legendary", "21 0"), ("God", "-21 2")):
            with self.subTest(name=name, offset=offset):
                prefix = f"Quest exercise grip {name} 279 "
                samples = [prefix + offset if line.startswith(prefix) else line for line in holds()]
                error, = arms.check_grips(samples, "female")
                self.assertIn(f"{name} frame 279", error)

    def test_incomplete_duplicate_and_nonfinite(self):
        lines = list(holds())
        for broken in (lines[1:], lines + lines[:1], lines + ["Quest exercise grip Bare 251 nan 0"]):
            with self.assertRaises(ValueError):
                arms.check_grips(broken, "male")
