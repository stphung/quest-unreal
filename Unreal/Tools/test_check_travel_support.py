"""The travel audit must see the same fitted boot, hero and instant on both runs."""

from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest

import check_travel_support as support


def journey():
    return [SimpleNamespace(frame=i, cover=0, arrived=True, travel=.8 + .03 * i,
                            lead=(10., 9., -3.), rear=(0., 0., -3.)) for i in range(5)]


def soles():
    return [f"Quest footing {i} Aspen Helm {side} -3 0 42 1 -3"
            for i in range(5) for side in support.SIDES]


def pose(i):
    row = dict(time=i / 30, cut={883: 5, 1164: 7}.get(i, 6), walk=0, steps=3, heading=0,
               LeadBottom=0, RearBottom=0, Heel=12, Ball=16, Toe=33, Sole=13)
    for name in ("Feet", "LeadFoot", "RearFoot", "Pelvis"):
        for axis, value in zip("xyz", (0, 0, 0 if name == "Feet" else 13)):
            row[name + "." + axis] = value
    for name in ("LeadSole", "RearSole"):
        for axis, value in zip("xyzw", (0, 0, 0, 1)):
            row[name + ".q" + axis] = value
    for side in support.SIDES:
        for suffix, value in zip(("Down", "Index", "X", "Y"), (1, 2, 0, 0)):
            row[side + suffix] = value
    return row


class FittedSupport(unittest.TestCase):
    def test_every_leg_and_frame_must_show_the_right_figure_and_helmet(self):
        lines = soles()
        for bad in (lines[:-1], lines + lines[:1], [line.replace("Aspen", "Rowan") for line in lines],
                    [line.replace("Helm", "Crown") for line in lines],
                    [line.replace("42 1", "42 nan") for line in lines],
                    [line.replace("-3 0", "-2 0") for line in lines]):
            with self.subTest(lines=bad), self.assertRaises(AssertionError):
                support.road_feet(bad, journey(), "Aspen", ["Helm"] * 5)

    def test_moving_toe_cannot_hide_behind_stationary_airborne_heel(self):
        samples = journey()
        lines = [line.replace("Lead -3 0 42 1", "Lead 1 0 42 -3") for line in soles()]
        lines[4] = lines[4].replace("42", "49.24")
        feet = support.road_feet(lines, samples, "Aspen", ["Helm"] * 5)
        with self.assertRaisesRegex(AssertionError, "slid"):
            support.road_support(samples, feet)

    def test_fitted_vertex_fails_even_with_level_endpoints(self):
        samples = journey()
        feet = support.road_feet(soles(), samples, "Aspen", ["Helm"] * 5)
        with redirect_stdout(StringIO()):
            support.road_support(samples, feet)

    def test_toe_marker_is_not_support_when_the_entire_sole_is_airborne(self):
        samples = journey()
        lines = [line.replace("Lead -3 0 42 1", "Lead 1 0 42 -3") for line in soles()]
        lines[4] = lines[4].replace("42 -3 -3", "49.24 -3 -2.35")
        feet = support.road_feet(lines, samples, "Aspen", ["Helm"] * 5)
        with redirect_stdout(StringIO()):
            support.road_support(samples, feet)
        feet[2, "Lead"] = (*feet[2, "Lead"][:2], -5.)
        with self.assertRaisesRegex(AssertionError, "through ground"):
            support.road_support(samples, feet)

    def test_no_support_comparison_across_an_opaque_cut(self):
        samples = journey()
        samples[2].cover = 1
        for s in samples[3:]:
            s.lead = (50., 50., -3.)
        with redirect_stdout(StringIO()):
            support.road_support(samples, support.road_feet(soles(), samples, "Aspen", ["Helm"] * 5))

    def test_same_recording_except_helmet_on_a_real_braking_tick(self):
        samples = journey()
        self.assertEqual(support.braking_tick(samples, 100), (3, 1))
        states = {i: dict(equipment=[["Helmet", "Empty", "", ""], ["Boots", str(i)]]) for i in range(3)}
        fixed, changed = support.outfit(states), support.outfit(states, 1)
        self.assertEqual(fixed[0], changed[0])
        self.assertEqual(changed[1]["equipment"][0][2], "Crown")
        self.assertEqual(changed[2]["equipment"][1], ["Boots", "0"])
        self.assertEqual(states[1]["equipment"][0][2], "")
        for s in samples:
            s.arrived = False
        with self.assertRaisesRegex(AssertionError, "braking"):
            support.braking_tick(samples, 100)

    def test_study_does_not_compare_two_different_vertices(self):
        before = dict(RearDown=1, RearIndex=21, RearBottom=0., RearX=5, RearY=8)
        after = dict(before, RearX=12.24)
        self.assertAlmostEqual(support.vertex_step(before, after, "Rear"), 7.24)
        for row in (dict(after, RearIndex=22), dict(after, RearDown=0), dict(after, RearBottom=1.)):
            self.assertIsNone(support.vertex_step(before, row, "Rear"))

    def test_study_rejects_missing_samples_and_a_swap_one_sample_late(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "joints.tsv"
            header = "time\tAspen\tHelm\tCrown\n"
            rows = [f"{i/30:.4f}\t1\t{int(i < 1076)}\t{int(i >= 1076)}\n" for i in range(1, 1928)]
            path.write_text(header + "".join(rows))
            self.assertEqual(len(support.study_rows(path, "Aspen", True)), len(rows))
            path.write_text(header + "".join(rows[:1075] + rows[1076:]))
            with self.assertRaisesRegex(AssertionError, "incomplete"):
                support.study_rows(path, "Aspen", True)
            path.write_text(header + "".join(rows).replace("0.0333", "0.0400", 1))
            with self.assertRaisesRegex(AssertionError, "30 Hz"):
                support.study_rows(path, "Aspen", True)
            rows[1075] = rows[1075].replace("\t0\t1\n", "\t1\t0\n")
            path.write_text(header + "".join(rows))
            with self.assertRaisesRegex(AssertionError, "helmet"):
                support.study_rows(path, "Aspen", True)
            path.write_text("time\tAspen\tCap\tCoif\tHelm\tCrown\n" + "".join(
                f"{i/30:.4f}\t1\t{int(i < 1076)}\t{int(i >= 1076)}\t0\t0\n" for i in range(1, 1928)))
            self.assertEqual(len(support.study_rows(path, "Aspen", True, light=True)), len(rows))
            with self.assertRaisesRegex(AssertionError, "helmet"):
                support.study_rows(path, "Aspen", True)

    def test_study_catches_reported_helmet_stop_regression(self):
        fixed = {i: pose(i) for i in (883, 1164, *range(1075, 1092))}
        changed = {i: dict(row) for i, row in fixed.items()}
        with redirect_stdout(StringIO()):
            support.check_swap(fixed, changed)
            changed[1076]["RearFoot.x"] = 7.24
            with self.assertRaisesRegex(AssertionError, "support slipped"):
                support.check_swap(fixed, changed)
            changed[1076]["RearFoot.z"] = 20
            with self.assertRaisesRegex(AssertionError, "changed stance"):
                support.check_swap(fixed, changed)

    def test_both_feet_need_sustained_contact_in_each_lane(self):
        rows = {i: dict(pose(i), cut=(i - 1) // 3) for i in range(1, 3 * len(support.LANES) + 1)}
        with redirect_stdout(StringIO()):
            support.study_support(rows)
            for i, delta, text in ((2, dict(RearDown=0), "no sustained"), (1, dict(LeadBottom=-1.5), "through ground"),
                                   (1, dict(LeadBottom=3, RearBottom=3), "off ground"), (1, dict(RearX=2), "sliding boot")):
                with self.subTest(delta=delta), self.assertRaisesRegex(AssertionError, text):
                    support.study_support({**rows, i: dict(rows[i], **delta)})

    def test_study_rejects_mismatched_controls_and_missing_swap_contact(self):
        fixed = {i: pose(i) for i in (883, 960, 1075, 1076, 1092, 1164, 1800)}
        fixed[1800]["cut"] = 10
        with redirect_stdout(StringIO()):
            for i, delta, text in ((960, {"Pelvis.z": 14}, "before swap"), (960, {"walk": 1}, "control"),
                                   (1076, dict(LeadBottom=.1, RearBottom=.2), "no fitted support"),
                                   (1092, dict(RearBottom=1.404), "no fitted support"),
                                   (1800, {"RearFoot.y": 7}, "changed stance"),
                                   (1800, dict(LeadBottom=.5), "different fitted support")):
                with self.subTest(i=i, delta=delta), self.assertRaisesRegex(AssertionError, text):
                    support.check_swap(fixed, {**fixed, i: {**fixed[i], **delta}})
