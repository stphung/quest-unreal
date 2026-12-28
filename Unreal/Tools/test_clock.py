"""Run the live presentation clock for six days of frames without running Quest."""
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
import unittest

import host

SOURCE = Path(host.__file__).resolve().parents[1] / "Source/Quest"
HUD = (SOURCE / "Meadow.h").read_text(encoding="utf-8").split("class AMeadowHUD :")[1]


class ClockTests(unittest.TestCase):
    def test_frame_accumulation(self):
        # Compile the member declaration and the live update. Use the engine's
        # float delta as the reference, including its rounding at each rate.
        member = re.search(r"(?:float|double) Clock\s*=[^;]+;", HUD)[0]
        tick = (SOURCE / "Meadow.cpp").read_text(encoding="utf-8").split("void AMeadowHUD::Tick(float Dt)")[1]
        update = re.search(r"Clock\s*\+=\s*Dt;", tick)[0]
        program = """\
#include <cmath>
#include <cstdio>
int main() {
    for (int fps = 60; fps <= 240; fps *= 4) {
        MEMBER
        const float Dt = 1.f / fps;
        const int day = 86400 * fps;
        double worst = 0.;
        for (int frame = 1; frame <= 6 * day; ++frame) {
            const double before = Clock;
            UPDATE
            const double rate = (Clock - before) / Dt;
            worst = std::fmax(worst, std::abs(rate - 1.));
            if (Clock == before || frame % day == 0) {
                const double error = Clock - frame * double(Dt);
                std::printf("%d %d %.9f %.9f %.9f %.9f\\n", fps, frame, Clock, error, rate, worst);
                if (Clock == before) break;
            }
        }
    }
}
"""
        with TemporaryDirectory() as folder:
            path = Path(folder) / "clock.cpp"
            path.write_text(program.replace("MEMBER", member).replace("UPDATE", update), encoding="utf-8")
            study = host.compile_cpp(path, path.with_suffix(""))
            rows = subprocess.check_output([study], text=True).splitlines()
        for fps in (60, 240):
            with self.subTest(fps=fps):
                samples = [line.split() for line in rows if line.startswith(f"{fps} ")]
                self.assertEqual([int(row[1]) for row in samples], [86400 * fps * day for day in range(1, 7)], samples)
                for _, _, clock, error, rate, worst in samples:
                    self.assertLess(abs(float(error)), .001, clock)
                    self.assertLess(float(worst), 1.e-6, (clock, rate))

    def test_presentation_timestamps(self):
        # Absolute starts must survive a round trip before subtraction.
        # Short elapsed durations and normalized progress can stay floats.
        for name in ("FocusAt", "ForgeTime", "CofferAt", "RoomChanged", "TravelStart",
                     "RoomStart", "PoleStart", "FallTime", "PresentTime", "AisleStart", "AisleEnd",
                     "PassageAt", "HuntStart", "SettledAt", "PacedAt"):
            with self.subTest(name=name):
                declaration = re.search(rf"\b(float|double) [^;\n]*\b{name}\s*=", HUD)
                self.assertEqual(declaration[1], "double", name)
        self.assertTrue("TArray<double> HomeTimes" in HUD, "HomeTimes")
        journey = (SOURCE / "Journey.cpp").read_text(encoding="utf-8")
        self.assertTrue("const double Dry = Clock" in journey, "Dry")


if __name__ == "__main__":
    unittest.main()
