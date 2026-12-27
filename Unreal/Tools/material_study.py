"""Make a blind greyscale study from four neutral 1600 x 900 game captures."""
import argparse
from pathlib import Path
import random
import shutil
import subprocess

import host
from bestiary import FINISH

# Same row order as the editor-only board in Debug.cpp.
PAGES = (
    ("Steel", "Mail", "Leather", "Linen", "Fur", "Skin", "Wood", "Stone"),
    ("Gold", "WornSteel", "Iron", "Bronze", "Rawhide", "Wool", "Velvet", "Bark"),
    ("Brick", "Rock", "Ice", "Crystal", "Bone", "Horn", "Rune", "Soil"),
    ("Grass", "Leaf", "Needles", "Snow", "Water", "Scales", "Chitin", "Feather"),
)


def study(pages, output, seed=None):
    if not shutil.which("ffmpeg"):
        raise SystemExit(host.FFMPEG)
    output.mkdir(parents=True, exist_ok=False)
    names = [role for page in PAGES for role in page]
    order = list(range(len(names)))
    random.Random(seed).shuffle(order)
    args = ["ffmpeg", "-v", "error"]
    filters = []
    for page, source in enumerate(pages):
        args.extend(["-i", str(source)])
        # Stay inside the curved face even at the far corners. Keep the
        # original exposure and contrast. Only the colour is removed.
        labels = "".join(f"[s{8*page+i}]" for i in range(8))
        filters.append(f"[{page}:v]format=gray,split=8{labels}")
        for i in range(8):
            x = round(800 + (i % 4 - 1.5)*379) - 160
            y = 450 + (-197 if i < 4 else 197) - 160
            k = 8*page + i
            filters.append(f"[s{k}]crop=320:320:{x}:{y}[c{k}]")
    layout = "|".join(f"{i%4*328}_{i//4*328}" for i in range(len(order)))
    filters.append("".join(f"[c{k}]" for k in order) + f"xstack=inputs={len(order)}:layout={layout}:fill=black")
    subprocess.run([*args, "-filter_complex", ";".join(filters), "-frames:v", "1", "-update", "1",
                    str(output / "study.png")], check=True)
    with (output / "answers.txt").open("w", encoding="utf-8") as key:
        for row in range(0, len(order), 4):
            print("  ".join(names[k] for k in order[row:row+4]), file=key)
    print("Name the surfaces in study.png before opening answers.txt.")
    print("Choices:", ", ".join(sorted(FINISH)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pages", nargs=len(PAGES), type=Path, help="Screenshots of look materials 1, 3, 5 and 7, in that order")
    parser.add_argument("output", type=Path, help="New directory for the study and answer key")
    parser.add_argument("--seed", type=int, help="Repeat a particular shuffle")
    args = parser.parse_args()
    study(args.pages, args.output, args.seed)
