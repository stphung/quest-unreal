"""Checks for the sole contact measurements in walk.py."""
import unittest

from gait import Frame, slid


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
    def test_slide_starts_at_contact(self):
        # A heel still 1.17 mm in the air in the picture before contact.
        self.assertEqual(slid([pose(-.64, .117), pose(0, 0)])[0], 0)
        self.assertAlmostEqual(slid([pose(0, 0), pose(.64, .004)])[0], .64)
