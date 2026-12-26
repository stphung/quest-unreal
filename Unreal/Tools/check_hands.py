#!/usr/bin/env python3
"""Prove that both heroes' hands bend like hands, without Unreal.

Builds the game's own Hand.h into hand_study.cpp and puts bare hands, gloves and
mitts through every pose, from each pose to each other, and around every shaft
that a hero holds. Add --all to see every measure.
"""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import host

HERE = Path(__file__).resolve().parent


def main():
    with TemporaryDirectory(prefix="quest-hands-") as folder:
        study = host.compile_cpp(HERE / "hand_study.cpp", Path(folder) / "hand_study", "-Wall", "-Wextra", "-Werror")
        return subprocess.run([str(study), *sys.argv[1:]]).returncode


if __name__ == "__main__":
    sys.exit(main())
