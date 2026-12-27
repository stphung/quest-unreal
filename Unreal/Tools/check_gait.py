#!/usr/bin/env python3
"""Prove that heroes of any build walk like a person, without Unreal.

Builds the game's own Gait.h into gait_study.cpp and walks four builds along a
road, up a hill, up stairs, around a bend and to a stop. Planted boots must not
slide, sink or leave the leg behind, and the steps must be as narrow, the knees
as straight and the shoulders as level as in WALKING.md. The walk that the game had
before is still in the study. It must fail, or the limits prove nothing.
"""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import host

HERE = Path(__file__).resolve().parent
# What made the old walk waddle. Each of these must still catch it.
CAUGHT = ("slide of a boot", "step width", "bend of the bearing knee", "both boots down", "toes up", "heel up",
          "chest tilts with the hips", "tilt of the chest", "chest turned to one side")


def main():
    with TemporaryDirectory(prefix="quest-gait-") as folder:
        study = host.compile_cpp(HERE / "gait_study.cpp", Path(folder) / "gait_study", "-Wall", "-Wextra", "-Werror")
        old = subprocess.run([str(study), "old"], capture_output=True, text=True)
        missed = [name for name in CAUGHT if name not in old.stdout]
        if not old.returncode or missed:
            sys.exit(f"The study no longer catches the old walk by its {', '.join(missed) or 'numbers'}. Tighten Judge in gait_study.cpp.")
        return subprocess.run([str(study), *sys.argv[1:]]).returncode


if __name__ == "__main__":
    sys.exit(main())
