#!/usr/bin/env python3
"""Prove that both heroes' hands bend like hands, without Unreal.

Builds the game's own Hand.h into hand_study.cpp and puts the skin under each
kind of glove through every pose, between poses, and around every shaft
that a hero holds. The forearms from Blender have to end where these hands
begin. Add --all to see every measure, or --dense to check every percentage
point between poses.
"""
import ast
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

import host

HERE = Path(__file__).resolve().parent


def bodies():
    """The measures of each hand in Tailor.cpp, and the wrists for which each body is made."""
    game = (HERE.parent / "Source/Quest/Tailor.cpp").read_text(encoding="utf-8")
    line = re.search(r"static const Hand::Build ([^;]+);", game)[1]
    builds = re.findall(r"(\w+)\s*\{([^}]+)\}", line)
    if not {"Rowan", "Aspen"} <= {name for name, _ in builds}:
        raise ValueError("Missing hand measurements in Tailor.cpp")
    for name, numbers in builds:
        body = (HERE / f"{name.lower()}.py").read_text(encoding="utf-8")
        heels = ast.literal_eval(re.search(r"\bheels=(\{.*?\})", body)[1])
        radii = ast.literal_eval(re.search(r"\bguard_radii=(\(.*?\))", body)[1])
        values = [*numbers.split(","), *heels[-1], *heels[1], *radii]
        if len(values) != 15:
            raise ValueError(f"Check the palm, wrists and guard radii for {name}")
        yield name
        yield from (str(float(x)) for x in values)


def main():
    with TemporaryDirectory(prefix="quest-hands-") as folder:
        study = host.compile_cpp(HERE / "hand_study.cpp", Path(folder) / "hand_study", "-Wall", "-Wextra", "-Werror")
        return subprocess.run([str(study), *bodies(), *sys.argv[1:]]).returncode


if __name__ == "__main__":
    sys.exit(main())
