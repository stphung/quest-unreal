#!/usr/bin/env python3
"""Prove that the cloaks move like cloth and stay off the hero, without Unreal.

Builds the game's own Cloth.h into cloth_study.cpp and puts it through standing,
walking, turning, strikes, pauses and jumps. Also holds its wind against the
breeze that bends the grass, so that both feel the same gust.
"""
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent


def grass(source, x, y, z, seconds):
    """Work out breeze.ush's own formula. Its numbers are the ones that count."""
    names = {"sin": math.sin, "Seconds": seconds, "px": x, "py": y, "pz": z}
    for name in ("wave", "ripple", "gust", "bend"):
        found = re.search(rf"^float {name} = ([^;]+);$", source, re.M)
        if not found:
            sys.exit(f"breeze.ush no longer has a line for {name}. Update Bend in Cloth.h and this check together.")
        names[name] = eval(re.sub(r"\bp\.([xyz])", r"p\1", found[1]), {"__builtins__": {}}, names)
    return names["bend"]


def main():
    compiler = shutil.which(os.environ.get("CXX", "c++")) or sys.exit("No C++ compiler. Set CXX or install c++.")
    with TemporaryDirectory(prefix="quest-cloth-") as folder:
        study = Path(folder) / "cloth_study"
        subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                        str(HERE / "cloth_study.cpp"), "-o", str(study)], check=True)
        source = (HERE / "breeze.ush").read_text()
        for place in ((0, 0, 100, 0), (35, -131, 90, 12.5), (-240, 410, 20, 87.25), (900, -60, 150, 301.75)):
            cloak = float(subprocess.run([str(study), *map(str, place)], check=True, capture_output=True, text=True).stdout)
            if abs(cloak - grass(source, *place)) > 2e-3:
                sys.exit(f"The wind on the cloaks is not the wind in the grass at {place}: "
                         f"{cloak:.4f} against {grass(source, *place):.4f}. Match Bend in Cloth.h to breeze.ush.")
        return subprocess.run([str(study)]).returncode


if __name__ == "__main__":
    sys.exit(main())
