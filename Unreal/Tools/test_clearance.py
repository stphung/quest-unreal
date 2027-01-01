"""Check clearance reports and corrupt traces without Unreal or a save."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import check_clearance as study
import clip


def fixture(aspen=True, hair=True, bare=False):
    # Uneven steps on either side of the turn, followed by a fresh drape.
    lines = ["Quest clearance controls passed, visible heads, window probe, corner step 0.250 cm, contact 0.010 cm"]
    for n, (clock, sweep) in enumerate(((8., 0), (8.05, 1), (8.058, 1), (8.07, 0)), 43):
        body = "Aspen" if aspen else "Rowan"
        sizes = [98 if hair else 0, 0 if bare else 54, 10, *([0] * 5 if bare else [3, 42, 5, 29, 29])]
        lines.append(f"Quest fit frame {n} {body} {clock} {sweep} 1 " + " ".join(map(str, sizes)))
        if n in (44, 45):
            lines.append(f"Quest route {n - 43} .2 0 0 0 0 1" + " 0" * 18)
            lines.append(f"Quest visor {n - 43} 24.00")
        for pair in study.PAIRS:
            if all(sizes[study.PARTS.index(name)] for name in pair.split("-")):
                lines.append(f"Quest fit pair {n} {pair} {sweep} {4 if sweep else 1} 2 0 0 0 0 0 0")
    return "\n".join(lines)


class Clearance(unittest.TestCase):
    def read(self, text, figure="female", suit="Lancer"):
        with redirect_stdout(StringIO()):
            return study.inspect(text, figure, suit, "Pond", 43, 4)

    def test_near_miss_and_shared_cape(self):
        self.assertEqual(self.read(fixture()), [])
        self.assertEqual(self.read(fixture(False), "male"), [])

    def test_controls_must_match_the_sampling_limits(self):
        for text in (fixture().replace("0.250 cm", "0.500 cm"), fixture().replace("0.010 cm", "0.100 cm"),
                     fixture().replace(", window probe", ""), fixture() + "\n" + fixture().splitlines()[0]):
            with self.subTest(controls=text.splitlines()[0]), self.assertRaisesRegex(ValueError, "controls"):
                self.read(text)

    def test_strike_movie_uses_the_measured_height_and_clock(self):
        with TemporaryDirectory() as tmp, patch.object(clip, "ROOT", Path(tmp)), patch.object(clip, "TAKES", Path(tmp)):
            args = SimpleNamespace(study="clearance", quartet=False, reply=False, frames=False, high=False, clean=False,
                                   no_trails=False, height=900, trim=0, look="90,260,6,40,-30", preset="Smooth", port=8999)
            for index, action in enumerate(study.STROKES):
                name = "Clearance_male_Legendary_" + action + "High"
                take = {"FitLegendaryHigh": {"figure": "male", "studyHeight": 139}}
                (Path(tmp) / (name + ".json")).write_text(json.dumps(take))
                def capture(command, **options):
                    folder = next(c.partition("=")[2] for c in command if str(c).startswith("-QuestTake="))
                    self.assertEqual(json.loads((Path(tmp) / "Saved/Clips" / folder / "take.json").read_text()), take)
                    for flag in ("-QuestStudy", "-QuestForms", "-QuestStrikeAudit", f"-QuestStroke={index}",
                                 "-QuestQuality=Smooth", "-QuestLook=" + args.look):
                        self.assertIn(flag, command)
                    self.assertNotIn("-QuestOffHandAudit", command)
                    raise RuntimeError("Captured command")
                with self.subTest(action=action), patch.object(clip.subprocess, "run", capture), \
                        redirect_stdout(StringIO()), self.assertRaisesRegex(RuntimeError, "Captured command"):
                    clip.export(name, args)

    def test_replay_rejects_a_different_strike_fixture(self):
        name = "Clearance_female_Lancer_FirstCutMid"
        take = {"FitLancerMid": {"figure": "female", "studyHeight": 105}}
        self.assertEqual(study.replay_flags(name, take), study.strike_flags("FirstCut"))
        for wrong in ("Clearance_female_Lancer_FirstCut", "Clearance_male_Lancer_FirstCutMid",
                      "Clearance_female_Legendary_FirstCutMid", "Clearance_female_Lancer_Pond"):
            with self.subTest(wrong=wrong), self.assertRaises(SystemExit):
                study.replay_flags(wrong, take)
        take["FitLancerMid"]["studyHeight"] = 139
        with self.assertRaises(SystemExit):
            study.replay_flags(name, take)

    def test_logs_reject_substituted_take(self):
        args = ["check_clearance.py", "Pond", "--figure", "female", "--suit", "Lancer", "--logs"]
        with TemporaryDirectory() as tmp, patch.object(study, "LOGS", Path(tmp)), \
                patch.object(study, "TAKES", Path(tmp)), patch.object(sys, "argv", args), redirect_stdout(StringIO()):
            take = Path(tmp) / "Clearance_female_Lancer_Pond.json"
            take.write_text(json.dumps({"tick": {"tickMs": 120}}))
            take.with_suffix(".log").write_text(fixture() + "\n" + study.stamp(take) + "\n")
            study.main()
            take.write_text(json.dumps({"tick": {"tickMs": 121}}))
            with self.assertRaisesRegex(SystemExit, "does not match"):
                study.main()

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
        text = fixture().replace("44 hair-cape 1 4 2 0 0 0 0 0 0", "44 hair-cape 1 4 .25 .5 .06 3 4 5 4")
        text = text.replace("45 hair-cape 1 4 2 0 0 0 0 0 0", "45 hair-cape 1 4 .25 .75 .8 1 2 3 3")
        fault, = self.read(text)
        self.assertIn("Aspen Lancer hair-cape crossed in 2 intervals, first frame 0.250", fault)
        self.assertIn("worst 0.800 cm at frame 1.750 (0.0560 s)", fault)
        self.assertIn("frames 1–2, 3 subdivisions, chest-local (1.0, 2.0, 3.0)", fault)

    def test_visibility_and_reproducible_cameras(self):
        for move, mode, angle in (("Pond", "--clean", 180), ("FirstCut", "--study clearance", 0)):
            with self.subTest(move=move), redirect_stdout(StringIO()) as report:
                name = f"Clearance_female_Lancer_{move}"
                study.review(name, move, "female", "Lancer")
                self.assertIn("camera visibility", report.getvalue())
                for view in (angle, 90):
                    self.assertIn(f"clip.py {name} {mode} --smooth --look {view},260,6,40,-30", report.getvalue())

    def test_bracer_and_stowed_gear(self):
        for pair in ("bracer-helmet", "cuff-helmet", "cape-weapon", "hair-weapon", "farshoulder-helmet"):
            with self.subTest(pair=pair):
                fault, = self.read(fixture().replace(f"44 {pair} 1 4 2 0 0 0 0 0 0", f"44 {pair} 1 4 .5 .5 .7 0 0 0 2"))
                self.assertIn(pair + " crossed", fault)

    def test_missing_or_corrupt_measurements_cannot_pass(self):
        lines = fixture().splitlines()
        for text in ("\n".join(lines[1:]), "\n".join(lines[:-1]), fixture() + "\n" + lines[-1],
                     fixture() + "\n" + lines[1], fixture(False), "Error: controls failed\n" + fixture(),
                     fixture().replace(" 98 54 ", " 0 54 "), fixture().replace(" 1 98 ", " 0 98 "),
                     fixture().replace("8.058", "nan"), fixture().replace("8.058", "8.04"),
                     fixture().replace("44 cuff-helmet 1", "44 cuff-helmet 0"),
                     fixture().replace("46 hair-weapon 0", "46 hair-weapon 1"),
                     fixture().replace("46 hair-weapon 0 1", "46 hair-weapon 0 2"),
                     fixture().replace("1 4 2 0 0 0 0 0 0", "1 4 .25 .75 .7 0 0 0 0"),
                     fixture().replace("1 4 2 0 0 0 0 0 0", "1 4 .25 .75 .7 0 0 0 5"),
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
