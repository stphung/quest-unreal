"""A stationary graph root is compatible with a planted strike. Frozen legs are not."""
from types import SimpleNamespace
import unittest

from check_handoffs import sample
from check_hero_motion import reversed_at_contact
from check_roster import idle_motion
from check_strikes import lost_spear_grips, planted_transfer


class TransferTests(unittest.TestCase):
    def test_guide_on_axis_can_still_reverse_behind_the_spear_hand(self):
        # The bevel and side make a slanted shaft with direction (.6, 0, .8).
        def pose(frame, distance):
            return SimpleNamespace(frame=frame, bevel=(0, 1, 0), side=(-.8, 0, .6),
                                   grip=(10, 20, 30), guard_grip=(10+.6*distance, 20, 30+.8*distance))

        track = [pose(i, d) for i, d in enumerate((46, 17, -27, 0, 88, 34))]
        self.assertEqual(lost_spear_grips(track), [(1, 17), (2, -27), (3, 0), (4, 88)])

    def test_block_must_take_over_and_reverse_on_the_hit(self):
        positions = dict.fromkeys(range(90), 0.)
        positions[10] = .8
        for i in range(11, 36):
            positions[i] = 1. - abs(i - 23) / 12
        self.assertTrue(reversed_at_contact(positions))
        for frame, position in ((10, 0.), (16, .2), (23, .82), (25, 1.2), (30, float("nan"))):
            self.assertFalse(reversed_at_contact({**positions, frame: position}))
        del positions[40]
        self.assertFalse(reversed_at_contact(positions))

    def test_both_knees_must_load_and_neither_ankle_can_slide(self):
        def pose(a=0, b=0, c=0, d=0):
            return SimpleNamespace(stance=tuple((0., y, 0.) for y in (a, b, c, d)))

        guard = pose()
        self.assertEqual(planted_transfer([guard, pose(10, 6), guard]), (6, 0))
        self.assertEqual(planted_transfer([guard, pose(10), guard]), (0, 0))
        self.assertEqual(planted_transfer([guard, pose(10, 6, 2), guard]), (6, 2))
        self.assertEqual(planted_transfer([guard, pose(10, 6, 0, -3), guard]), (6, 3))


class RosterTests(unittest.TestCase):
    def test_frozen_torso_sliding_feet_and_swapped_gear_fail(self):
        def pose(chest=0, lead=0, rear=0, gear="Sword"):
            joints = dict(Chest=(0, 0, chest), LeadFoot=(lead, 0, 0), RearFoot=(0, rear, 0))
            return SimpleNamespace(gear=gear, joints=joints)

        self.assertEqual(idle_motion([pose(), pose(.5), pose()]), (.5, 0.))
        for bad in (pose(), pose(.5, lead=.3), pose(.5, rear=.3), pose(.5, gear="Axe")):
            with self.assertRaises(ValueError):
                idle_motion([pose(), bad, pose()])


class HandoffTests(unittest.TestCase):
    def setUp(self):
        self.lines = ["1 1 0", "Aspen", "clear", "Field", "role Haven 1 18 1 QuestSceneHero_7 1 1",
                      "gear Sword|Plate Mail|Crown||||"]
        bones = ("Pelvis", "Chest", "Head", "Grip", "GuardGrip", "LeadFoot", "RearFoot")
        self.lines += [f"joint {name} 0 0 {i * 10}" for i, name in enumerate(bones)]

    def test_actor_and_visible_hero_must_agree_with_request(self):
        self.assertEqual(sample(self.lines, "Aspen", "Haven", 1).binding, "QuestSceneHero_7")
        for hero, scene, second in (("Rowan", "Haven", 1), ("Aspen", "Haven", 2), ("Aspen", "Opening", 1)):
            with self.subTest(hero=hero, scene=scene, second=second), self.assertRaises(ValueError):
                sample(self.lines, hero, scene, second)
        for bad in (self.lines[:-1], self.lines + self.lines[-1:], self.lines[:-1] + ["joint RearFoot nan 0 0"]):
            with self.assertRaises(ValueError):
                sample(bad, "Aspen", "Haven", 1)
        for name in ("None", "-"):
            self.lines[4] = f"role Haven 1 18 1 {name} 1 1"
            with self.assertRaisesRegex(ValueError, "actor"):
                sample(self.lines, "Aspen", "Haven", 1)

    def test_escape_releases_the_scene(self):
        self.lines[4] = "role - 0 0 0 - 1 1"
        with self.assertRaisesRegex(ValueError, "still owns"):
            sample(self.lines, "Aspen", "-", 0)
        self.lines[4] = "role - 0 0 0 - 0 1"
        self.assertFalse(sample(self.lines, "Aspen", "-", 0).staged)

    def test_editor_label_preserves_the_actor_suffix(self):
        self.lines[4] = "role Haven 1 18 1 Quest Scene Hero 0_1 1 1"
        self.assertEqual(sample(self.lines, "Aspen", "Haven", 1).binding, "Quest Scene Hero 0_1")


if __name__ == "__main__":
    unittest.main()
