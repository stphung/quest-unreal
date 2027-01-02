"""A new camera or a visit to another area must respect the graphics menu."""
from contextlib import redirect_stdout
import io
from pathlib import Path
import re
import unittest

from check_display import measure, reflex_timing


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
