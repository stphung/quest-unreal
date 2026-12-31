"""Exercise landmark failures using synthetic imports and private copies of gear inputs."""
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
import unittest

import check_hands
import landmarks


class LandmarkTests(unittest.TestCase):
    def setUp(self):
        self.reference = {}
        for name, marks in landmarks.HEROES.items():
            self.reference[name] = {k.lower(): (landmarks.HERO_PARENTS[k].lower(), (y, -x, z)) for k, (x, y, z) in marks.items()}
        for name, marks in landmarks.RECRUITS.items():
            self.reference[name] = {k.lower(): (landmarks.RECRUIT_PARENTS[k].lower(), (-y, -x, z)) for k, (x, y, z) in marks.items()}

    def test_import_axes_and_tolerance(self):
        self.reference["Aspen"]["leadfoot"] = ("leadcalf", (25, -14, 13.009))
        landmarks.imported(self.reference)

    def test_shifted_shoulder(self):
        self.reference["Rowan"]["swordarm"] = ("clavicler", (-2, 23, 194))
        with self.assertRaisesRegex(ValueError, r"Rowan/SwordArm .*expected \(-24, -2, 194\).*observed \(-23, -2, 194\)"):
            landmarks.imported(self.reference)

    def test_shifted_helmet_and_breastplate_pivots(self):
        for body, key, parent, xyz in (
                ("Rowan", "Head", "Neck", (9, 0, 211)),
                ("Aspen", "Head", "Neck", (8.6, 0, 19750)),  # repeated meter conversion
                ("Rowan", "Chest", "Spine", (0, -5, 158)),  # repeated axis conversion
                ("Aspen", "Chest", "Spine", (3.2, 0, 161))):
            with self.subTest(body=body, key=key):
                changed = {**self.reference[body], key.lower(): (parent.lower(), xyz)}
                with self.assertRaisesRegex(ValueError, rf"{body}/{key} .*expected .*observed"):
                    landmarks.imported({**self.reference, body: changed})

    def test_shifted_hips(self):
        for name in landmarks.HEROES:
            for key in ("RearThigh", "LeadThigh"):
                with self.subTest(name=name, key=key):
                    joints = self.reference[name]
                    parent, xyz = joints[key.lower()]
                    joints[key.lower()] = parent, (*xyz[:2], xyz[2] + .011)
                    with self.assertRaisesRegex(ValueError, rf"{name}/{key} .*expected .*observed"):
                        landmarks.imported(self.reference)
                    joints[key.lower()] = parent, xyz

    def test_recruit_parent(self):
        joints = self.reference["MercVanguardCommonThree"]
        joints["guard"] = "handnear", joints["guard"][1]
        with self.assertRaisesRegex(ValueError, "CommonThree/Guard .*expected parent HandFar, observed handnear"):
            landmarks.imported(self.reference)

    def test_recruit_grips(self):
        for name in landmarks.RECRUITS:
            with self.subTest(name=name):
                previous = self.reference[name].pop("maul")
                with self.assertRaisesRegex(ValueError, rf"{name}/Maul .*expected .*observed None"):
                    landmarks.imported(self.reference)
                self.reference[name]["maul"] = previous

    def test_wrong_wrist_offset(self):
        with self.assertRaisesRegex(ValueError, "Aspen/ForearmTwistR .*expected .*observed"):
            landmarks.wrists("Aspen", {-1: (5.05, -8.38, -2.09), 1: (3.95, -8.38, -2.09)})

    def check_edits(self, filename, changes, reference=landmarks.HEROES):
        with TemporaryDirectory() as folder:
            game = check_hands.HERE.parent / "Source/Quest"
            for name in ("Physique.h", "Meadow.cpp", "Tailor.cpp", "Cloth.h", "Hand.h"):
                shutil.copyfile(game / name, Path(folder) / name)
            path = Path(folder) / filename
            original = path.read_text(encoding="utf-8")
            for old, new, key in changes:
                with self.subTest(key=key):
                    self.assertEqual(original.count(old), 1)
                    path.write_text(original.replace(old, new), encoding="utf-8")
                    with self.assertRaisesRegex(ValueError, rf"{key} .*expected .*observed"):
                        check_hands.fittings(folder, Path(folder), reference=reference)

    def test_stale_attachments(self):
        self.check_edits("Meadow.cpp", [
            ("FVector(-42, -6, 114)", "FVector(-41, -6, 114)", "Rowan/HipHook"),
            ("FVector(-2., 5., 1.)", "FVector(-2., 4., 1.)", "Aspen/HipHook"),
            ("FVector(-3.8, .1, 4.)", "FVector(-3.8, .1, 5.)", "Aspen/ArmoredHipHook"),
            ("Strap.Hook.Z", "Strap.Hook.Z + 1.", "Rowan/BackHook"),
        ])

    def test_stale_tailor_pivots(self):
        self.check_edits("Tailor.cpp", [
            ("{0, 9, 210}", "{0, 9, 211}", "Rowan/Head"),
            ("{0, 3.2, 160}", "{0, 3.2, 161}", "Aspen/Chest"),
        ])

    def test_import_and_gear_cannot_each_spend_the_tolerance(self):
        # Each measurement is within 0.01 cm of the approved value, but on
        # opposite sides. The helmet must fit the mesh that Unreal loaded.
        self.reference["Rowan"]["head"] = ("neck", (9, 0, 209.991))
        self.check_edits("Tailor.cpp", [
            ("{0, 9, 210}", "{0, 9, 210.009}", "Rowan/Head"),
        ], reference=landmarks.imported(self.reference))


if __name__ == "__main__":
    unittest.main()
