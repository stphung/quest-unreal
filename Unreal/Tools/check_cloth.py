#!/usr/bin/env python3
"""Exercise the cloaks and the split tunic on their wearers, without Unreal.

Builds the game's own Cloth.h into cloth_study.cpp and puts it through standing,
walking, turning, strikes, pauses and jumps. Also holds its wind against the
breeze that bends the grass, so that both feel the same gust. The tunic study
checks the split, attachment and contacts at two frame rates.
"""
import math
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

import host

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
    with TemporaryDirectory(prefix="quest-cloth-") as folder:
        study = host.compile_cpp(HERE / "cloth_study.cpp", Path(folder) / "cloth_study", "-Wall", "-Wextra", "-Werror")
        source = (HERE / "breeze.ush").read_text()
        for place in ((0, 0, 100, 0), (35, -131, 90, 12.5), (-240, 410, 20, 87.25), (900, -60, 150, 301.75)):
            cloak = float(subprocess.run([str(study), *map(str, place)], check=True, capture_output=True, text=True).stdout)
            if abs(cloak - grass(source, *place)) > 2e-3:
                sys.exit(f"The wind on the cloaks is not the wind in the grass at {place}: "
                         f"{cloak:.4f} against {grass(source, *place):.4f}. Match Bend in Cloth.h to breeze.ush.")
        cloak_status = subprocess.run([str(study)]).returncode
        if cloak_status:
            return cloak_status
        tunic = host.compile_cpp(HERE / "tunic_study.cpp", Path(folder) / "tunic_study", "-Wall", "-Wextra", "-Werror")
        return subprocess.run([str(tunic)]).returncode


if __name__ == "__main__":
    sys.exit(main())
