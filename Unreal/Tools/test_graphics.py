"""A new camera or a visit to another area must respect the graphics menu."""
from contextlib import redirect_stdout
import io
from pathlib import Path
import re
import tempfile
import unittest

from check_display import measure, reflex_timing
from check_hdr import evidence, sdr
from check_paths import opaque, read_pool, verify
from check_xefg import delivery, reading
from check_xess import records, verify as verify_xess
from install_xess import install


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


class FrameGeneration(unittest.TestCase):
    @staticmethod
    def observation(name, rendered, generated, dxgi, missing=0):
        total = rendered + generated
        text = (f"Quest xefg {name} 1 1 1 1 2 {rendered} {total} {generated} 0 {missing} 0 0\n"
                f"Quest output {name} dx12 1 enabled 0\n"
                f"Quest swap {name} active 1 count {dxgi}\n")
        return text

    def test_generation_uses_two_independent_counters(self):
        first = reading(self.observation("A", 135, 117, 450), "A")
        last = self.observation("B", 203, 165, 566)
        with redirect_stdout(io.StringIO()) as out:
            delivery(first, reading(last, "B"))
        self.assertIn("68 rendered, 48 generated, 116 SDK presents", out.getvalue())
        for bad in (last + last, last.replace(" 368 ", " 406 "), last.replace(" 566", " 450"),
                    last.replace(" 566", " 518"), last.replace(" 203 ", " 70 "), last.replace(" 1 1 1 1 ", " 1 1 0 1 "),
                    self.observation("B", 203, 165, 566, missing=1)):
            with self.assertRaises((AssertionError, ValueError)):
                delivery(first, reading(bad, "B"))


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


class XeSS(unittest.TestCase):
    def test_require_live_matching_submissions_and_correct_gpu_pass(self):
        line = "Quest xess Field 1 1 7 3 1 3 50 50 .55 3 720 405 1440 810 100 0 1"
        limits = "Quest XeSS limits 3 1440 810 720 405 640 360 960 540"
        a, = records(line, "Field")
        b = a._replace(completed=102)

        def check(result, passes="ThirdParty FXeSSUpscaler 720x405 -> 1440x810/XeSS::Main Pass", log=limits):
            verify_xess([a, result], 3, (1440, 810), passes, log)

        check(b)
        for bad in (a, b._replace(failed=1), b._replace(mode=2), b._replace(provider=0), b._replace(x=400),
                    b._replace(resets=0), b._replace(width=1920), b._replace(scale=83), b._replace(completed=float("inf"))):
            with self.assertRaises(AssertionError):
                check(bad)
        for passes in ("", "TemporalSuperResolution", "XeSS::Main Pass TemporalSuperResolution"):
            with self.assertRaises(AssertionError):
                check(b, passes)
        with self.assertRaises(AssertionError):
            check(b, log=limits.replace("1440", "1280"))
        off = b._replace(method=4, enabled=0)
        verify_xess([off, off], None, (1440, 810), "TemporalSuperResolution", "")
        with self.assertRaises(AssertionError):
            verify_xess([off, off._replace(completed=104)], None, (1440, 810), "TemporalSuperResolution", "")

    def test_installer_rejects_an_unknown_archive_and_preserves_existing_plugin(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            archive = root / "other.zip"
            archive.write_bytes(b"not the verified release")
            with self.assertRaises(ValueError):
                install(archive, root)
            plugin = root / "Plugins/XeSS"
            self.assertFalse(plugin.exists())
            plugin.mkdir(parents=True)
            with self.assertRaises(FileExistsError):
                install(archive, root)
            self.assertTrue(plugin.is_dir())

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
