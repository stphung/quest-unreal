"""Check clearance reports and corrupt traces without Unreal or a save."""
from contextlib import redirect_stdout
from io import StringIO
import unittest

import check_clearance as study


def fixture(aspen=True, hair=True, bare=False):
    # Uneven steps on either side of the turn, followed by a fresh drape.
    lines = ["Quest clearance controls passed, visible heads, corner step 0.250 cm, contact 0.010 cm"]
    for n, (clock, sweep) in enumerate(((8., 0), (8.05, 1), (8.058, 1), (8.07, 0)), 43):
        body = "Aspen" if aspen else "Rowan"
        sizes = [98 if hair else 0, 0 if bare else 54, 10, *([0] * 5 if bare else [3, 42, 5, 29, 29])]
        lines.append(f"Quest fit frame {n} {body} {clock} {sweep} 1 " + " ".join(map(str, sizes)))
        if n in (44, 45):
            lines.append(f"Quest route {n - 43} .2 0 0 0 0 1" + " 0" * 18)
            lines.append(f"Quest visor {n - 43} 24.00")
        for pair in study.PAIRS:
            if all(sizes[study.PARTS.index(name)] for name in pair.split("-")):
                lines.append(f"Quest fit pair {n} {pair} {sweep} 4 2 0 0 0 0 0")
    return "\n".join(lines)


class Clearance(unittest.TestCase):
    def read(self, text, figure="female", suit="Lancer"):
        with redirect_stdout(StringIO()):
            return study.inspect(text, figure, suit, "Pond", 43, 4)

    def test_near_miss_and_shared_cape(self):
        self.assertEqual(self.read(fixture()), [])
        self.assertEqual(self.read(fixture(False), "male"), [])

    def test_visible_heads_and_gear_only(self):
        for figure in ("female", "male"):
            aspen = figure == "female"
            covered = fixture(aspen, hair=False)
            self.assertEqual(self.read(covered, figure, "Legendary"), [])
            self.assertEqual(self.read(fixture(aspen, bare=True), figure, "Bare"), [])
            with self.assertRaisesRegex(ValueError, "missing surfaces.*hair"):
                self.read(covered, figure)
            with self.assertRaisesRegex(ValueError, "hidden surfaces.*hair"):
                self.read(fixture(aspen), figure, "Legendary")
            with self.assertRaisesRegex(ValueError, "hidden surfaces.*cape"):
                self.read(fixture(aspen), figure, "Bare")
        with self.assertRaisesRegex(ValueError, "visible-head controls"):
            self.read(fixture().replace(", visible heads", ""))

    def test_transient_then_deeper_crossing_on_reversal(self):
        text = fixture().replace("44 hair-cape 1 4 2 0 0 0 0 0", "44 hair-cape 1 4 .25 .5 .06 3 4 5")
        text = text.replace("45 hair-cape 1 4 2 0 0 0 0 0", "45 hair-cape 1 4 .25 .75 .8 1 2 3")
        fault, = self.read(text)
        self.assertIn("hair-cape crossed in 2 intervals, first frame 0.250", fault)
        self.assertIn("worst 0.800 cm at frame 1.750 (0.0560 s)", fault)

    def test_bracer_and_stowed_gear(self):
        for pair in ("bracer-helmet", "cuff-helmet", "cape-weapon", "hair-weapon", "farshoulder-helmet"):
            with self.subTest(pair=pair):
                fault, = self.read(fixture().replace(f"44 {pair} 1 4 2 0 0", f"44 {pair} 1 4 .5 .5 .7"))
                self.assertIn(pair + " crossed", fault)

    def test_missing_or_corrupt_measurements_cannot_pass(self):
        lines = fixture().splitlines()
        for text in ("\n".join(lines[1:]), "\n".join(lines[:-1]), fixture() + "\n" + lines[-1],
                     fixture() + "\n" + lines[1], fixture(False), "Error: controls failed\n" + fixture(),
                     fixture().replace(" 98 54 ", " 0 54 "), fixture().replace(" 1 98 ", " 0 98 "),
                     fixture().replace("8.058", "nan"), fixture().replace("8.058", "8.04"),
                     fixture().replace("44 cuff-helmet 1", "44 cuff-helmet 0"),
                     fixture().replace("46 hair-weapon 0", "46 hair-weapon 1"),
                     fixture().replace(" 4 2 0 0 ", " 4 .75 .5 .2 "),
                     fixture().replace(" 4 2 0 0 ", " 4 2 0 nan ")):
            with self.subTest(text=text[:100]), self.assertRaises(ValueError):
                self.read(text)

    def test_spear_over_the_eye_without_a_mesh_crossing(self):
        text = fixture().replace("Quest visor 2 24.00", "Quest visor 2 6.45")
        fault, = self.read(text)
        self.assertIn("spear across face at frame 2", fault)
        returning = text.replace(".2 0 0 0 0 1", ".8 1 0 0 1 0")
        self.assertEqual(study.visor_gap(returning, 4), (6.45, 2))
        for broken in ("", "Quest visor 2 nan", "Quest visor 1 32", "Quest visor 3 32"):
            with self.subTest(broken=broken), self.assertRaises(ValueError):
                self.read(text.replace("Quest visor 2 6.45", broken))

    def test_rehearsal_warmup_is_excluded(self):
        self.assertEqual(study.span("FirstCut", {}), (13, 90))
        self.assertEqual(study.span("Arms", {}), (2, study.FRAMES))
        self.assertEqual(study.span("Pond", {"tick": {"tickMs": 100}}), (43, 3))


if __name__ == "__main__":
    unittest.main()
