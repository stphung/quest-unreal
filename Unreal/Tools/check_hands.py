#!/usr/bin/env python3
"""Prove that both heroes' hands bend like hands, without Unreal.

Builds the game's own Hand.h into hand_study.cpp and puts bare hands, gloves and
mitts through every pose, from each pose to each other, and around every shaft
that a hero holds. The forearms from Blender have to end where these hands
begin. Add --all to see every measure.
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
    line = re.search(r"static const Hand::Build (Rowan\{.*?), (Aspen\{.*?);", game)
    for found in line.groups():
        name, numbers = found.rstrip("}").split("{")
        body = (HERE / f"{name.lower()}.py").read_text(encoding="utf-8")
        heels = ast.literal_eval(re.search(r"\bheels=(\{.*?\})", body)[1])
        yield from (name, *numbers.replace(" ", "").split(","), *(str(x) for side in (-1, 1) for x in heels[side]))


def main():
    with TemporaryDirectory(prefix="quest-hands-") as folder:
        study = host.compile_cpp(HERE / "hand_study.cpp", Path(folder) / "hand_study", "-Wall", "-Wextra", "-Werror")
        return subprocess.run([str(study), *bodies(), *sys.argv[1:]]).returncode


if __name__ == "__main__":
    sys.exit(main())
