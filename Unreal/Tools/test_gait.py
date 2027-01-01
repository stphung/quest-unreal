"""Check the walk measurements and recording playback."""
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from gait import Frame, slid
import check_travel


def pose(x, z):
    row = dict(time=0, cut=0, walk=1, steps=0, heading=0, Heel=12, Ball=16, Toe=33, Sole=13)
    for name in ("Feet", "LeadFoot", "RearFoot"):
        for axis, value in zip("xyz", (x, 0, z + 13) if name != "Feet" else (0, 0, 0)):
            row[name + "." + axis] = value
    for name in ("LeadSole", "RearSole"):
        for axis, value in zip("xyzw", (0, 0, 0, 1)):
            row[name + ".q" + axis] = value
    return Frame(row)


class Contact(unittest.TestCase):
    def test_departure_uses_its_own_take_while_validators_read_the_project(self):
        with TemporaryDirectory() as root, patch.object(check_travel.subprocess, "run") as run:
            project, home = Path(root) / "project", Path(root) / "home"
            source = Path(root) / "BossEnrage.json"
            source.write_text('{"first": {"figure": "male"}}')
            with patch.object(check_travel, "TAKES", source.parent), patch.dict(
                    os.environ, QUEST_CHECK_USER_DIR=str(home), QUEST_CHECK_PROJECT=str(project / "Quest.uproject")):
                log = check_travel.run("BossEnrage", 54321, "female", project=project)
                cmd = run.call_args.args[0]
                self.assertIn("-UserDir=" + home.as_posix(), cmd)
                self.assertIn("-NoAssetRegistryCacheWrite", cmd)
                self.assertIn("-QuestLateReview", cmd)
                self.assertNotIn("QUEST_CHECK_USER_DIR", run.call_args.kwargs["env"])
                self.assertEqual(log.parent, project / "Saved/Playtests")
                take = Path("Saved/ArtReview/Walk_BossEnrage_female.json")
                self.assertEqual((home / take).read_bytes(), (project / take).read_bytes())
                self.assertEqual(json.loads((home / take).read_text())["first"]["figure"], "female")

    def test_road_needs_measured_support(self):
        # A foot entirely below ground doesn't enter the heel-slip sample.
        with self.assertRaisesRegex(AssertionError, "no planted heel"):
            check_travel.check_support("Trail", [(-14.1, 107)], [])
        with self.assertRaisesRegex(AssertionError, "through ground"):
            check_travel.check_support("Trail", [(0., 4), (-14.1, 107)], [(0., 4)])
        with self.assertRaisesRegex(AssertionError, "heel slid"):
            check_travel.check_support("Trail", [(0., 4)], [(1., 4)])
        check_travel.check_support("Trail", [(-.2, 4), (1.2, 8)], [(.03, 4)])
        # A change of opponent at the same spot doesn't require a step.
        check_travel.check_support("Handoff", [], [])

    def test_slide_starts_at_contact(self):
        # A heel still 1.17 mm in the air in the picture before contact.
        self.assertEqual(slid([pose(-.64, .117), pose(0, 0)])[0], 0)
        self.assertAlmostEqual(slid([pose(0, 0), pose(.64, .004)])[0], .64)
