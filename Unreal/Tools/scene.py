#!/usr/bin/env python3
"""Look at a cinematic scene of Act I in the real game: stills, a film with sound, and its speed.

  scene.py stills Haven 1.5 8 12.4 20    one sheet with these seconds of the scene, held still
  scene.py film Haven OUT.mp4            the whole scene at 30 pictures a second, with its sound
  scene.py film Haven OUT.mp4 popup.2    the same, but started by the game's own card
  scene.py road 8 OUT.mp4 win            8 seconds of the ordinary view from the order win on
  scene.py pace Haven                    frames per second through a first and a second play

The game must be running. See playtest.py. CINEMATICS.md says how a scene is made.
"""
from __future__ import annotations

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import time

import host
from playtest import Game


def ffmpeg(*arguments):
    subprocess.run(["ffmpeg", "-v", "error", "-y", *map(str, arguments)], check=True)


def stills(game, name, seconds):
    folder = game.home / "Scenes"
    folder.mkdir(exist_ok=True)
    pictures = []
    for second in seconds:
        game.send([f"film {name} {second}", "wait 2"])
        path = folder / f"{name}-{second}.png"
        path.unlink(missing_ok=True)
        game.send([f"shot {path}", "wait 0.3"])
        pictures.append(path)
    game.send(["key Escape"])
    sheet = folder / f"{name}.png"
    inputs = [part for path in pictures for part in ("-i", path)]
    scaled = "".join(f"[{i}:v]scale=960:-1[p{i}];" for i in range(len(pictures)))
    joined = "".join(f"[p{i}]" for i in range(len(pictures)))
    rows = (len(pictures) + 1) // 2
    ffmpeg(*inputs, "-filter_complex", f"{scaled}{joined}concat=n={len(pictures)}:v=1,tile=2x{rows}[o]",
           "-map", "[o]", "-frames:v", "1", "-update", "1", sheet)
    print(sheet)


def emptied(folder):
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    return folder


def film(game, name, output, order):
    folder = emptied(game.home / "Scenes/Frames")
    game.send([f"record 30 {folder}"])
    game.do([order or f"film {name}"])
    develop(game, folder, output)


def road(game, seconds, output, orders):
    """The orders wait for the picture, so the clock of the film starts with them."""
    folder = emptied(game.home / "Scenes/Frames")
    lines = [f"send Debug:Do:{o}" if "." in o.split(" ")[0] or " " not in o else o for o in orders]
    game.send([f"roll 30 {seconds} {folder}", *lines])
    develop(game, folder, output)


def develop(game, folder, output):
    end = time.monotonic() + 900
    while not (folder / "done").exists():
        if time.monotonic() > end or not game.running():
            raise SystemExit(f"The scene never ended. {len(list(folder.glob('*.png')))} pictures are in {folder}")
        time.sleep(1)
    time.sleep(1)
    output.parent.mkdir(parents=True, exist_ok=True)
    ffmpeg("-framerate", 30, "-i", folder / "frame-%05d.png", "-i", folder / "sound.wav", "-c:v", "libx264", "-crf", 18,
           "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-shortest", "-movflags", "+faststart", output)
    shutil.rmtree(folder)
    print(output)


def since(log, seen):
    """What the log gained after its first `seen` bytes. Its lines end in two of them on Windows."""
    return log.read_bytes()[seen:].decode(errors="replace")


def pace(game, name):
    if others := host.editors() - 1:
        print(f"{others} more copies of Unreal are running, so these numbers are too low")
    log = Path(game.running()["folder"]) / "game.log"
    seen = log.stat().st_size
    game.send(["tune t.MaxFPS 0", "tune r.VSync 0", "wait 4"])
    for play in ("first", "second"):
        game.send([f"film {name}"])
        start = time.monotonic()
        while time.monotonic() < start + 90 and "longest frame" not in since(log, seen):
            game.send(["wait 1", f"pace {play}"])
        text = since(log, seen)
        speeds = [float(line.split(":")[-1].split()[0]) for line in text.splitlines() if f"Quest pace {play}" in line]
        ending = [line.split("Quest scene ")[-1] for line in text.splitlines() if "longest frame" in line]
        print(f"{play}: lowest {min(speeds):.0f}   {' '.join(f'{s:.0f}' for s in speeds)}")
        print(f"       {ending[-1] if ending else 'The scene did not end in 90 s'}")
        seen = log.stat().st_size
        game.send(["wait 6"])
    game.send(["tune t.MaxFPS 60"])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--account", default="Robot", help="the test heroes that playtest.py started")
    parser.add_argument("action", choices=("stills", "film", "road", "pace"))
    parser.add_argument("scene", help="the name of its moment, such as Haven. For road, the seconds")
    parser.add_argument("more", nargs="*")
    args = parser.parse_args()
    if args.action != "pace" and not shutil.which("ffmpeg"):
        raise SystemExit("This needs ffmpeg")
    game = Game(args.account)
    if not game.running():
        raise SystemExit("The game is not running. Use playtest.py start first")
    if args.action == "stills":
        stills(game, args.scene, args.more or parser.error("Name some seconds"))
    elif args.action == "film":
        if not 1 <= len(args.more) <= 2:
            parser.error("Name the file to write")
        film(game, args.scene, Path(args.more[0]).resolve(), args.more[1] if len(args.more) > 1 else None)
    elif args.action == "road":
        if not args.more:
            parser.error("Name the file to write")
        road(game, args.scene, Path(args.more[0]).resolve(), args.more[1:])
    else:
        pace(game, args.scene)


if __name__ == "__main__":
    sys.exit(main())
