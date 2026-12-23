"""Verify or restore the six Bestiary examples from the existing spell study.

This is a local media check. It never starts Unreal or films new encounters.
"""
import argparse
import os
import re
import subprocess
from tempfile import TemporaryDirectory
from pathlib import Path

import clip
import progress


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--restore-missing", action="store_true",
                        help="recreate a missing example using the existing study reel and its log")
    args = parser.parse_args()
    report = progress.load()
    progress.check(report)
    reel = report["covers"]["casts"][1]
    source = clip.CLIPS / (reel + ".mp4")
    shots = report["bestiary"]
    clip.check_length(source, 1600, 900, len(shots) * 90)
    log = source.with_suffix(".log").read_text(errors="replace")
    order = re.findall(r"LogTemp: Display: Study (.+?) > ([A-Za-z0-9_]+)\s*$", log, re.M)
    if len(order) != len(shots) or set(order) != {(x["name"], mesh) for mesh,x in shots.items()}:
        raise ValueError("Unexpected cast in the spell study")
    for i, (name, mesh) in enumerate(order):
        file = clip.CLIPS / (shots[mesh]["proof"] + ".mp4")
        if args.restore_missing and not file.exists():
            with TemporaryDirectory(dir=clip.CLIPS, prefix="Excerpt_") as folder:
                temp = Path(folder) / file.name
                subprocess.run(["ffmpeg", "-v", "error", "-ss", str(i * 3), "-i", source,
                                "-frames:v", "90", "-an", "-c:v", "libx264", "-pix_fmt", "yuv420p",
                                "-preset", "veryfast", "-crf", "12", "-movflags", "+faststart", temp],
                               check=True)
                clip.check_length(temp, 1600, 900, 90)
                os.link(temp, file)
        clip.check_length(file, 1600, 900, 90)
        print(f"{name} · verified 90 frames")


if __name__ == "__main__":
    main()
