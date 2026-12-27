"""A new camera or a visit to another area must respect the graphics menu."""
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[1]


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
