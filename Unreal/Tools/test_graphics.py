"""A new camera or a visit to another area must respect the graphics menu."""
from contextlib import redirect_stdout
import io
from pathlib import Path
import re
import unittest

from check_display import measure, reflex_timing
from check_hdr import evidence, sdr
from check_paths import opaque, read_pool, verify


ROOT = Path(__file__).resolve().parents[1]


class FrameTiming(unittest.TestCase):
    def test_match_only_consecutive_frames_and_fresh_values(self):
        first = "Quest timing A 90 1 60 16 8 83 .45 1 60 2 12"
        second = "Quest timing A 91 1.020 58 17 7 79 .45 1 60 2 12"
        third = "Quest timing A 92 1.030 62 15 6 80 .45 1 60 2 15"
        with redirect_stdout(io.StringIO()) as log:
            measure("\n".join([first, second, third]), "A", 3)
        self.assertIn("66.7 rendered/s, 20.00 ms p95", log.getvalue())
        self.assertIn("1 changing input-to-flip readings, 15.00 ms median", log.getvalue())
        for bad in ("", first, third, second.replace("1.020", "1"), second.replace("58", "nan")):
            with self.assertRaises(AssertionError):
                measure(first + "\n" + bad, "A", 2)

    def test_no_latency_from_stale_or_unrelated_samples(self):
        frame = "Quest timing A 90 1 60 16 0 83 .45 1 60 2 12"
        last = "Quest timing A 91 2 60 16 0 83 .45 1 60 2 12"
        key = "LogLatencyMarkers: VeryVerbose: AverageTotalLatencyMs: "
        with redirect_stdout(io.StringIO()) as log:
            measure(frame + "\n" + last, "A", 2)
            reflex_timing("\n".join([key + "5", frame, key + "20", key + "20", last, key + "3"]), "A")
        self.assertIn("input-to-flip unavailable", log.getvalue())
        self.assertIn("Reflex timing unavailable", log.getvalue())


class DisplayOutput(unittest.TestCase):
    # A 10-bit swap chain may report PQ support on an SDR desktop.
    screen = ("Quest output Start dx12 1 allowed 1 screen 1 desktop 0 offered 0 trial 0 requested 0 "
              "enabled 0 scene 0 window 0 ready 0 gamma 2.530 peak 0 override 1 white 150 view 203\n")
    swap = "Quest swap Start active 1 format 24 linear 0 pq 1 count 279\n"

    def test_output_needs_both_readings_from_this_run(self):
        for text in [self.screen, self.swap, self.screen + self.swap * 2, self.screen + self.swap.replace("Start", "Prior")]:
            with self.assertRaises(AssertionError):
                evidence(text, "Start")

    def test_sdr_requires_real_window_and_unchanged_brightness(self):
        row = evidence(self.screen + self.swap, "Start")
        sdr(row, "sdr")
        for bad in [dict(active=0), dict(scene=1), dict(offered=1), dict(desktop=1), dict(requested=1),
                    dict(white=203), dict(gamma=2.2), dict(allowed=0)]:
            with self.assertRaises(AssertionError):
                sdr({**row, **bad}, "sdr")
        with self.assertRaises(AssertionError):
            sdr(row, "nohdr")
        with self.assertRaises(AssertionError):
            sdr(row, "offscreen")


class RendererPaths(unittest.TestCase):
    def test_water_cannot_establish_the_opaque_reflection_method(self):
        tree = [{"Name": "Scene", "Children": [
            {"Name": "SingleLayerWater", "Children": [{"Name": "SSR RayMarch"}]},
            {"Name": "LumenReflections", "Children": [{"Name": "TraceVoxels(Scene)"}]}]}]
        self.assertEqual(list(opaque(tree)), ["Scene", "Scene/LumenReflections",
                                              "Scene/LumenReflections/TraceVoxels(Scene)"])

    def test_only_active_allocations_count(self):
        rows = ("dx12 1\nPooled Render Targets:\n"
                "512.000MB 64x64 1mip(s) Shadow.Virtual.PhysicalPagePool (R32_UINT) Unused frames: 3\n"
                "9.875MB 64x64 1mip(s) Lumen.Reflections.SpecularAndSecondMoment (FloatRGBA) Unused frames: 2\n")
        with self.assertRaises(AssertionError):
            read_pool(rows)
        flags, live = read_pool(rows + "521.875MB total, 9.875MB used, 512.000MB unused, 2 render targets\n")
        self.assertEqual(flags, {"dx12": 1})
        self.assertEqual(live, [("Lumen.Reflections.SpecularAndSecondMoment", 9.875)])

    def test_settings_alone_cannot_prove_an_ultra_frame(self):
        flags = dict(dx12=1, lumen=1, rays_allowed=1, hardware=1, rays_enabled=1, virtual_supported=1, virtual_enabled=1)
        state = dict(preset=(5, 2), render=(1, 1, 1, 0), screen=(100, 0), smoothing=(4,))
        passes = "RenderVirtualShadowMaps\nLumenReflections/ReflectionHardwareRayTracingRGS"
        live = [("Shadow.Virtual.PhysicalPagePool", 512.), ("Lumen.Reflections.NumFramesAccumulated", 1.)]
        verify("dx12", 5, state, flags, passes, live)
        for wrong in ("", passes + "\nSSR RayMarch", passes.splitlines()[1], passes.replace("LumenReflections", "GI")):
            with self.assertRaises(AssertionError):
                verify("dx12", 5, state, flags, wrong, live)
        with self.assertRaises(AssertionError):
            verify("dx12", 5, state, flags, passes, live[:1])


class Graphics(unittest.TestCase):
    def test_scenes_leave_the_renderer_to_the_player(self):
        # Cameras can compose a shot, set exposure and pull focus. Graphics
        # methods and sampling budgets belong to the player's preferences.
        override = re.compile(
            r"bOverride_(?:DynamicGlobalIlluminationMethod|ReflectionMethod|bMegaLights|"
            r"LumenSceneLightingUpdateSpeed|LumenFinalGatherLightingUpdateSpeed)\s*=\s*true"
            r'|TEXT\("r\.(?:ScreenPercentage|AntiAliasingMethod|DynamicGlobalIlluminationMethod|'
            r'ReflectionMethod|Shadow\.|MegaLights\.|Lumen(?:Scene)?\.|TSR\.)'
        )
        violations = []
        for source in sorted((ROOT / "Source/Quest").glob("*.cpp")):
            if source.name in {"Preferences.cpp", "Rehearsal.cpp"}:
                continue
            for number, line in enumerate(source.read_text(encoding="utf-8").splitlines(), 1):
                if "FindConsoleVariable" not in line and override.search(line):
                    violations.append(f"{source.name}:{number} {line.strip()}")
        self.assertFalse(violations, "\n".join(violations))
