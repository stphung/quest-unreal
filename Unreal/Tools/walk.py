#!/usr/bin/env python3
"""Film and measure how the hero walks, on a plain floor in the real game.

  walk.py film OUT.mp4 [Haven]   the study from every side, and OUT.tsv with the place of every joint
  walk.py measure OUT.tsv ...    its joint angles, sway and slide beside those of a person
  walk.py check OUT.tsv ...      fails if they are not those of a walk

To film, the game must be running. See playtest.py. WALKING.md says what the numbers mean.
"""
from __future__ import annotations

import argparse
import math
from pathlib import Path
import shutil
import sys
import time

from playtest import Game
from scene import ffmpeg


def film(game, output, scene):
    folder = game.home / "Scenes/Walk"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    game.send(["send Debug:Close", "wait 0.2", f"record 30 {folder}"])
    game.do([f"film {scene}"])
    end = time.monotonic() + 1500
    while not (folder / "done").exists():
        if time.monotonic() > end:
            raise SystemExit("The scene did not end")
        game.send(["wait 1"])
    time.sleep(1)
    output.parent.mkdir(parents=True, exist_ok=True)
    ffmpeg("-framerate", 30, "-i", folder / "frame-%05d.png", "-c:v", "libx264", "-crf", 17, "-pix_fmt", "yuv420p",
           "-movflags", "+faststart", output)
    shutil.copyfile(folder / "joints.tsv", output.with_suffix(".tsv"))
    shutil.rmtree(folder)
    game.send(["key Escape"])
    print(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--account", default="Robot", help="the test heroes that playtest.py started")
    parser.add_argument("action", choices=("film", "measure", "check"))
    parser.add_argument("files", nargs="+")
    args = parser.parse_args()
    if args.action == "film":
        game = Game(args.account)
        if not game.running():
            raise SystemExit("The game is not running. See playtest.py")
        film(game, Path(args.files[0]).resolve(), args.files[1] if len(args.files) > 1 else "Walk")
    else:
        import gait
        if args.action == "check":
            return min(1, gait.check(args.files))
        gait.report(args.files)


if __name__ == "__main__":
    sys.exit(main())
