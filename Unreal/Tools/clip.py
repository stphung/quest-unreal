"""Render a recorded Quest journey in Unreal at 30 fps. Keep a verified MP4 and render log."""

import argparse
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CLIPS = ROOT / "Saved/Clips"
TAKES = ROOT / "Saved/ArtReview"
ENGINE = Path(os.environ.get("UE_ROOT", "/Users/Shared/Epic Games/UE_5.9"))
EDITOR = ENGINE / "Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"


def export(name, args):
    tape = TAKES / f"{name}.json"
    if not name.isidentifier() or not tape.is_file() or tape.is_symlink():
        raise SystemExit(f"Missing recording in {TAKES}: {name}")
    source = tape.read_bytes()
    data = json.loads(source)
    if not data:
        raise SystemExit("Empty recording")
    ticks = next(iter(data.values()))["tickMs"]
    frames = len(data) if args.frames else math.ceil(len(data) * ticks * .03)
    output = CLIPS / f"{name}.mp4"
    number = 1
    while output.exists() or output.is_symlink():
        number += 1
        output = CLIPS / f"{name}-{number}.mp4"
    if args.trim * 2 >= frames:
        raise SystemExit("Trim exceeds clip length")
    length = frames - 2 * args.trim
    print(f"{name}   {length} frames   {output}", flush=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    log = output.with_suffix(".log")
    with tempfile.TemporaryDirectory(prefix="Render_", dir=CLIPS) as tmp:
        work = Path(tmp)
        (work / "take.json").write_bytes(source)
        cmd = [EDITOR, ROOT / "Quest.uproject", "-game", "-RenderOffscreen", "-unattended",
               "-NoSplash", "-NoSound", "-NoP4", "-windowed", "-ResX=1600", "-ResY=900",
               "-ForceRes", "-stdout", "-FullStdOutLogOutput", "-QuestReview", "-QuestMotion",
               "-QuestClip", f"-QuestTake={work.name}", f"-ModelContextProtocolPort={args.port}"]
        if args.frames:
            cmd.append("-QuestFrames")
        if args.smooth:
            cmd.append("-ExecCmds=" + (ROOT / "Config/Smooth.txt").read_text().strip())
        with log.open("w") as handle:
            sub = subprocess.run(cmd, cwd=ROOT, env=env, stdout=handle, stderr=subprocess.STDOUT,
                                 timeout=180 + 2 * frames)
        text = log.read_text(errors="replace")
        if sub.returncode or "Error:" in text or "Ensure condition failed" in text:
            raise SystemExit(f"Review rendering errors in {log}")
        if any(not (work / f"frame-{i:04}.png").is_file() for i in range(frames)):
            raise SystemExit(f"Incomplete take. Check {log}")
        movie = work / "movie.mp4"
        subprocess.run(["ffmpeg", "-v", "error", "-framerate", "30", "-start_number", str(args.trim),
                        "-i", work / "frame-%04d.png", "-frames:v", str(length), "-an", "-c:v", "libx264",
                        "-crf", "16", "-pix_fmt", "yuv420p", "-preset", "veryfast", "-movflags", "+faststart",
                        movie], check=True)
        count = subprocess.check_output(["ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0",
                                        "-show_entries", "stream=nb_read_frames", "-of", "csv=p=0", movie])
        if int(count) != length:
            raise SystemExit(f"{name} did not round trip")
        # Publish without replacing a previous review, even if two renders race.
        os.link(movie, output)
        print(f"Verified {length / 30:.2f}s", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recordings", nargs="+")
    parser.add_argument("--frames", action="store_true", help="one sample per frame for 30 fps challenge recordings")
    parser.add_argument("--trim", type=int, default=0, help="trim this many frames at both ends")
    parser.add_argument("--smooth", action="store_true", help="render with local play settings")
    parser.add_argument("--port", type=int, default=8068)
    args = parser.parse_args()
    if args.trim < 0:
        parser.error("--trim cannot be negative")
    if not shutil.which("ffmpeg") or not shutil.which("ffprobe"):
        parser.error("Install FFmpeg with ffprobe to export MP4 clips")
    CLIPS.mkdir(parents=True, exist_ok=True)
    for name in args.recordings:
        export(name, args)
