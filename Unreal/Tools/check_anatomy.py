#!/usr/bin/env python3
"""Prove that the arms bend like arms and that armor stays strapped to them, without Unreal.

Builds the game's own Anatomy.h into anatomy_study.cpp and swings an arm between
every two of fifteen places that a hero reaches for, on four arms. Add --poses to
read how the shoulder, the elbow and the plate stand in each of them. Every hand is
tried three times: in one piece with its forearm, bent at a wrist 11 cm behind the grip,
and with the wrists of the sculpted hands, which lie behind the shaft.
Add --wrist 9 to try another length.
"""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import host

HERE = Path(__file__).resolve().parent


def main():
    with TemporaryDirectory(prefix="quest-anatomy-") as folder:
        study = host.compile_cpp(HERE / "anatomy_study.cpp", Path(folder) / "anatomy_study", "-Wall", "-Wextra", "-Werror")
        return subprocess.run([str(study), *sys.argv[1:]]).returncode


if __name__ == "__main__":
    sys.exit(main())
