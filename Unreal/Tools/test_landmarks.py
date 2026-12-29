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

    def test_stale_attachments(self):
        with TemporaryDirectory() as folder:
            game = check_hands.HERE.parent / "Source/Quest"
            for name in ("Physique.h", "Tailor.cpp", "Cloth.h", "Hand.h"):
                shutil.copyfile(game / name, Path(folder) / name)
            meadow = (game / "Meadow.cpp").read_text(encoding="utf-8")
            changes = [
                ("FVector(-42, -6, 114)", "FVector(-41, -6, 114)", "Rowan/HipHook"),
                ("FVector(-2., 5., 1.)", "FVector(-2., 4., 1.)", "Aspen/HipHook"),
                ("FVector(-3.8, .1, 4.)", "FVector(-3.8, .1, 5.)", "Aspen/ArmoredHipHook"),
                ("Strap.Hook.Z", "Strap.Hook.Z + 1.", "Rowan/BackHook"),
            ]
            for old, new, key in changes:
                with self.subTest(key=key):
                    self.assertEqual(meadow.count(old), 1)
                    (Path(folder) / "Meadow.cpp").write_text(meadow.replace(old, new), encoding="utf-8")
                    with self.assertRaisesRegex(ValueError, rf"{key} .*expected .*observed"):
                        check_hands.fittings(folder, Path(folder))


if __name__ == "__main__":
    unittest.main()
