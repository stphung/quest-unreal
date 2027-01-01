"""Rehearse weapon grips and monster attacks from Quest's isolated art captures.

Run record.py, check_strikes.py and check_rigs.py first. Only these visual
studies swap the wardrobe. Unmodified playthrough recordings use clip.py.
"""
import argparse
from itertools import count
import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import clip
import host

# Keep chapter order stable across retakes. The third column selects an
# existing grip and full suit, never an inventory on a playable character.
WEAPONS = [
    ("01-Beetle", "Sword", "Magic"),
    ("02-Broodmother Arachne", "Dagger", "Common"),
    ("01-Field Guardian", "Greatsword", "Legendary"),
    ("01-Mantis", "Spear", "Lancer"),
    ("02-Spider", "Mace", "Epic"),
    ("01-Boar", "Axe", "Rare"),
    ("01-Beetle", "", "Bare"),
]
CREATURES = [
    "01-Serpent", "01-Grub", "03-Ram", "06-Mammoth", "06-Bear", "05-Hellhound",
    "03-Eagle", "05-Phoenix", "03-Bandit", "03-Bandit King", "03-Troll",
    "05-Drake", "03-Frost Wyrm", "08-Ray", "08-Kraken", "08-Hydra",
    "05-Elemental", "07-Prism Elemental", "09-Wind Elemental Lord",
    "31-Threader", "31-Weaver", "31-Bobbin",
    "50-The Origin", "43-The Grand Architect", "42-The Unmaker",
]
CASTERS = CREATURES[16:19] + CREATURES[-3:]


def lineup():
    book = json.loads((clip.TAKES / "Book.json").read_bytes())
    suits = json.loads((clip.TAKES / "Armory.json").read_bytes())
    def dress(key, suit):
        return {**book[key], "equipment": suits["Fit" + suit]["equipment"]}

    hero = {}
    for key, grip, suit in WEAPONS:
        sample = dress(key, suit)
        if sample["equipment"][0][2] != grip:
            raise ValueError(f"Unexpected grip for {suit}")
        hero[grip or "Starter"] = sample
    actors = {key: dress(key, "Magic" if key[:2] in ("01", "03") else "Epic") for key in CREATURES}
    # A mace at the end of the arm can mask the hands at the release.
    for key in CASTERS:
        actors[key] = dress(key, "Magic")
    return {"HeroForms": hero, "EnemyForms": actors, "SpellForms": {key: actors[key] for key in CASTERS}}


def join(segments, name, frames):
    """Copy the matching H.264 streams without re-encoding or losing an impact frame."""
    with TemporaryDirectory(dir=clip.CLIPS, prefix="Join_") as temp:
        folder = Path(temp)
        script = folder / "chapters.txt"
        lines = []
        for i, path in enumerate(segments):
            # Relative plain filenames also work in checkouts with spaces or apostrophes.
            short = f"part{i}.mp4"
            os.link(path, folder / short)
            lines.append(f"file '{short}'\n")
        script.write_text("".join(lines))
        joined = folder / "joined.mp4"
        subprocess.run(["ffmpeg", "-v", "error", "-f", "concat", "-i", script, "-an",
                        "-c", "copy", "-movflags", "+faststart", joined], check=True)
        info = json.loads(subprocess.check_output([
            "ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0", "-of", "json",
            "-show_entries", "stream=nb_read_frames,r_frame_rate,avg_frame_rate,duration", joined,
        ]))["streams"][0]
        if (int(info["nb_read_frames"]) != frames or info["r_frame_rate"] != "30/1" or
                info["avg_frame_rate"] != "30/1" or abs(float(info["duration"]) - frames / 30) > .001):
            raise RuntimeError(f"Inconsistent frame count or timing {info}")
        for i in count(1):
            dest = clip.CLIPS / (name + ("" if i == 1 else f"-{i}") + ".mp4")
            try:
                os.link(joined, dest)
                return dest
            except FileExistsError:
                pass


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--focus", choices=["hero", "enemies", "casters"])
    parser.add_argument("--reply", action="store_true")
    parser.add_argument("--port", type=int, default=host.free_port())
    parser.add_argument("--prepare", action="store_true", help="only assemble the isolated takes")
    args = parser.parse_args()
    if args.reply and args.focus != "hero":
        parser.error("use --focus hero for the follow-up strikes")
    clip.CLIPS.mkdir(parents=True, exist_ok=True)
    casts = lineup()
    selection = {"hero": ["HeroForms"], "enemies": ["EnemyForms"], "casters": ["SpellForms"]}
    parts = []
    frames = 0
    for take in selection.get(args.focus, ["HeroForms", "EnemyForms"]):
        samples = casts[take]
        (clip.TAKES / (take + ".json")).write_text(json.dumps(samples))
        print(f"{take} · {len(samples)} sequences", flush=True)
        if args.prepare:
            continue
        options = argparse.Namespace(**vars(args), frames=False, height=900, trim=0, preset="Smooth", clean=False,
                                     quartet=False, no_trails=False, high=False,
                                     study="hero" if take == "HeroForms" else "enemies")
        parts.append(clip.export(take, options))
        frames += 90 * len(samples)
    if len(parts) > 1:
        result = join(parts, "Act-I-Combat", frames)
        print(f"Verified {frames} frames in {result}")


if __name__ == "__main__":
    main()
