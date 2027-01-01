"""Fail closed on missing work, a mismatched preset, or a repeatable slowdown."""

from contextlib import redirect_stdout
from copy import deepcopy
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

import measure_hero_motion as cost


SHOT = "AspenLight"


def log():
    return "\n".join([
        "LogInit: Engine Version: 5.9",
        "LogInit: Build Configuration: Development",
        "LogInit: OS: Desktop, CPU: Eight cores, GPU: Test",
        "Quest timing AspenLight: 150 frames, 100.0 fps, 10.00 ms median, 12.00 ms p95, 15.00 ms worst",
        "Quest cost AspenLight Aspen RHI 1600 900 83.00 2 0 0 18 14",
        *(f"Quest work AspenLight {i} 3.25 4.25 8.75 {1000+i} 450" for i in range(150)),
    ])


def study(times=(10, 11, 12)):
    runs = []
    for t in times:
        result = cost.measured(log(), [SHOT], "Smooth")
        result[SHOT].update(median=t, p95=t + 1, worst=t + 4)
        runs.append(result)
    return dict(revision="base", inputs=dict(machine="desktop", shots=[SHOT], Smooth=["t.MaxFPS 0"]),
                runs={"Smooth": runs})


class MotionCost(unittest.TestCase):
    def test_populated_deep_uses_one_live_panel_without_replacing_the_load(self):
        frames = {"empty": {"panel": None}}
        for key, mode, missions, modal in (("small", "Active", 1, False), ("report", "Active", 5, True),
                                           ("build", "Layers", 6, False), ("full", "Active", 4, False)):
            world = dict(mercs=list(range(12)), missions=list(range(missions)), layers=list(range(29)))
            frames[key] = dict(panel=dict(deep=dict(mode=mode, world=world, modal=modal)))
        with self.assertRaises(ValueError):
            cost.populated_panel({"bad": frames["empty"], "small": frames["small"], "report": frames["report"]})
        with mock.patch.object(cost.frame_check, "ROOT", Path(cost.gear_review.__file__).resolve().parents[1]):
            shots = cost.outfits()
        control = deepcopy(shots)
        panel = cost.populated_panel(frames)
        self.assertEqual(panel, frames["full"]["panel"])
        costs = cost.with_panel(shots, panel)
        self.assertEqual(shots, control)
        self.assertEqual(list(costs), list(shots))
        for name, sample in costs.items():
            self.assertEqual(sample, dict(shots[name], panel=panel))

    def test_camera_and_panel_are_part_of_the_comparison(self):
        base = study()
        for params in (dict(look="0,260,6,40,-30"), dict(fixture="Deep")):
            changed = deepcopy(base)
            changed["inputs"].update(params)
            with self.assertRaises(ValueError):
                cost.report(changed, base)

    def test_light_and_heavy_share_the_weapon_opponent_and_staging(self):
        with mock.patch.object(cost.frame_check, "ROOT", Path(cost.gear_review.__file__).resolve().parents[1]):
            shots = cost.outfits()
        self.assertEqual(list(shots), ["AspenLight", "AspenHeavy", "RowanLight", "RowanHeavy"])
        self.assertEqual({s["figure"] for s in shots.values()}, {"female", "male"})
        self.assertEqual({s["equipment"][0][2] for s in shots.values()}, {"Greatsword"})
        self.assertEqual({s["equipment"][1][2] for s in shots.values()}, {"Leather Armor", "Plate Mail"})
        self.assertEqual(len({s["enemy"] for s in shots.values()}), 1)

    def test_distributions_are_per_scene_and_memory_uses_sampled_peak(self):
        data = cost.measured(log(), [SHOT], "Smooth")[SHOT]
        self.assertEqual((data["median"], data["p95"], data["gpu"], data["peakMiB"]), (10, 12, 8.75, 1149))
        self.assertIn("Eight cores", cost.machine(log())["hardware"])
        with self.assertRaises(ValueError):
            cost.measured(log(), [SHOT], "Native")

    def test_invalid_samples_and_mismatched_actual_settings(self):
        text = log()
        for a, b in ((" 150 frames", " 149 frames"), (" 149 3.25", " 148 3.25"),
                     (" 1600 900", " 1280 720"), (" 2 0 0 18", " 2 1 60 18"),
                     (" 8.75 ", " 0.0 "), (" 3.25 ", " nan "), (" Aspen RHI", " Rowan RHI")):
            with self.subTest(change=b), self.assertRaises(ValueError):
                cost.measured(text.replace(a, b), [SHOT], "Smooth")
        for bad in (text.rsplit("\n", 1)[0], text + "\n" + text.splitlines()[3]):
            with self.assertRaises(ValueError):
                cost.measured(bad, [SHOT], "Smooth")

    def test_metal_can_lack_draw_telemetry_for_the_whole_capture(self):
        metal = log().replace("Aspen RHI ", "Aspen Metal ")
        unavailable = metal.replace(" 450", " 0")
        result = cost.measured(unavailable, [SHOT], "Smooth")[SHOT]
        self.assertIsNone(result["draws"])
        second = metal.replace("AspenLight", "AspenHeavy")
        with self.assertRaises(ValueError):
            cost.measured(unavailable + "\n" + second, [SHOT, "AspenHeavy"], "Smooth")
        self.assertEqual((result["gpu"], result["rigSections"], result["gearSections"]), (8.75, 18, 14))
        self.assertEqual(cost.measured(metal, [SHOT], "Smooth")[SHOT]["draws"], 450)
        for bad in (log().replace(" 450", " 0"), unavailable.replace(" 8.75 ", " 0 "),
                    unavailable.replace(" 0\n", " 450\n", 1)):
            with self.assertRaises(ValueError):
                cost.measured(bad, [SHOT], "Smooth")

    def test_missing_metal_draws_are_labelled_and_frame_budget_still_applies(self):
        data = study((16, 16, 16))
        for run in data["runs"]["Smooth"]:
            run[SHOT].update(rhi="Metal", draws=None)
        with redirect_stdout(StringIO()) as output:
            issues = cost.report(data, data)
        self.assertIn("unavailable", output.getvalue())
        self.assertEqual(len(issues), 1)
        self.assertIn("p95 over the 60 fps", issues[0])
        data["runs"]["Smooth"][1][SHOT]["draws"] = 450
        with redirect_stdout(StringIO()), self.assertRaisesRegex(ValueError, "draw"):
            cost.report(data)

    def test_compare_requires_matched_repeated_runs(self):
        base = study()
        hardware = deepcopy(base)
        hardware["inputs"]["machine"] = "other"
        renderer = deepcopy(base)
        renderer["runs"]["Smooth"][2][SHOT]["rhi"] = "other"
        for bad in (hardware, renderer, study((11, 12))):
            with redirect_stdout(StringIO()), self.assertRaises(ValueError):
                cost.report(bad, base)

    def test_compare_reports_only_separated_ranges_and_smooth_budget(self):
        with redirect_stdout(StringIO()):
            self.assertFalse(cost.report(study((12, 13, 14)), study()))
            self.assertEqual(len(cost.report(study((13, 14, 15)), study())), 2)
            issues = cost.report(study((16, 16, 16)))
            self.assertEqual(len(issues), 1)
            self.assertIn("p95 over the 60 fps", issues[0])

    def test_screenshots_are_never_part_of_hero_timing(self):
        with self.assertRaisesRegex(ValueError, "screenshots"):
            cost.frame_check.run("test", {}, 0, [], True, preset="Smooth", hero=True)

    def test_close_camera_reaches_the_engine_for_timing_and_separate_stills(self):
        with TemporaryDirectory() as folder, \
                mock.patch.multiple(cost.frame_check, DATA=Path(folder), RESULTS=Path(folder)), \
                mock.patch("subprocess.run", side_effect=InterruptedError) as launch:
            for still in (False, True):
                with self.assertRaises(InterruptedError):
                    cost.frame_check.run("Near", {SHOT: {}}, 1, [], still, preset="Smooth",
                                         hero=not still, look=cost.LOOK)
                cmd = launch.call_args.args[0]
                self.assertIn("-QuestQuality=Smooth", cmd)
                self.assertIn("-QuestLook=0,260,6,40,-30", cmd)
                self.assertEqual("-QuestTiming" in cmd, not still)
                self.assertEqual("-QuestHeroCost" in cmd, not still)

    def test_trace_pass_is_separate_from_the_three_timed_runs(self):
        with TemporaryDirectory() as folder, mock.patch.object(cost.frame_check, "ROOT", Path(folder)), \
                mock.patch.object(cost.frame_check, "RESULTS", Path(folder)), mock.patch.object(cost, "revision", return_value="v1"), \
                mock.patch.object(cost, "outfits", return_value={SHOT: {}}), mock.patch.object(cost.frame_check, "run") as run:
            root = Path(folder)
            (root / "Config").mkdir()
            (root / "Config/Smooth.txt").write_text("r.ScreenPercentage 83")
            (root / "Source/Quest").mkdir(parents=True)
            (root / "Source/Quest/Rehearsal.cpp").write_text("void AMeadowHUD::MeasureFrameTimes()\n{\n}")
            (root / "Cost_Test_Smooth_Insights.utrace").write_bytes(b"trace")
            run.return_value = log()
            with redirect_stdout(StringIO()):
                data = cost.record("Test", False, True)
            self.assertEqual(len(data["runs"]["Smooth"]), 3)
            for call in run.call_args_list:
                self.assertTrue(call.kwargs["hero"])
                self.assertEqual(call.kwargs["preset"], "Smooth")
                self.assertEqual(call.args[3], ["t.MaxFPS 0", "r.VSync 0"])
            self.assertEqual([call.kwargs["trace"] for call in run.call_args_list], [False, False, False, True])
            run.reset_mock()
            with redirect_stdout(StringIO()):
                close = cost.record("Near", False, False, close=True)
            self.assertNotIn("look", data["inputs"])
            self.assertEqual(close["inputs"]["look"], "0,260,6,40,-30")
            self.assertEqual([call.kwargs["look"] for call in run.call_args_list], [close["inputs"]["look"]] * 3)
            run.reset_mock()
            panel = {"deep": {"mode": "Active"}}
            with redirect_stdout(StringIO()):
                deep = cost.record("Deep", False, False, deep=panel)
            self.assertEqual(deep["inputs"]["panel"], "Deep")
            self.assertNotEqual(deep["inputs"]["fixture"], data["inputs"]["fixture"])
            for call in run.call_args_list:
                self.assertIsNone(call.kwargs["look"])
                self.assertEqual(call.args[1], {SHOT: {"panel": panel}})
            with self.assertRaises(ValueError):
                cost.record("Mixed", False, False, close=True, deep={"deep": {}})
