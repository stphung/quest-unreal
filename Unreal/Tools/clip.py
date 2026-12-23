"""Render a recorded Quest journey in Unreal at 30 fps. Keep a verified MP4 and render log."""

import argparse
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from editor_log import has_presentation_error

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
    width, height = args.height * 16 // 9, args.height
    stem = name + ("-Clean" if args.clean else "")
    output = CLIPS / f"{stem}.mp4"
    number = 1
    while output.exists() or output.is_symlink():
        number += 1
        output = CLIPS / f"{stem}-{number}.mp4"
    if args.trim * 2 >= frames:
        raise SystemExit("Trim exceeds clip length")
    length = frames - 2 * args.trim
    print(f"{name}   {length} frames   {width} × {height}   {output}", flush=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    log = output.with_suffix(".log")
    with tempfile.TemporaryDirectory(prefix="Render_", dir=CLIPS) as tmp:
        work = Path(tmp)
        (work / "take.json").write_bytes(source)
        cmd = [EDITOR, ROOT / "Quest.uproject", "-game", "-RenderOffscreen", "-unattended",
               "-NoSplash", "-NoSound", "-NoP4", "-windowed", f"-ResX={width}", f"-ResY={height}",
               "-ForceRes", "-stdout", "-FullStdOutLogOutput", "-QuestReview", "-QuestMotion",
               "-QuestClip", f"-QuestTake={work.name}", f"-ModelContextProtocolPort={args.port}"]
        if args.clean:
            cmd.append("-QuestClean")
        if args.frames:
            cmd.append("-QuestFrames")
        if args.smooth:
            cmd.append("-ExecCmds=" + (ROOT / "Config/Smooth.txt").read_text().strip())
        with log.open("w") as handle:
            sub = subprocess.run(cmd, cwd=ROOT, env=env, stdout=handle, stderr=subprocess.STDOUT,
                                 timeout=180 + 2 * frames)
        text = log.read_text(errors="replace")
        if sub.returncode or has_presentation_error(text):
            raise SystemExit(f"Review rendering errors in {log}")
        if any(not (work / f"frame-{i:04}.png").is_file() for i in range(frames)):
            raise SystemExit(f"Incomplete take. Check {log}")
        movie = work / "movie.mp4"
        subprocess.run(["ffmpeg", "-v", "error", "-framerate", "30", "-start_number", str(args.trim),
                        "-i", work / "frame-%04d.png", "-frames:v", str(length), "-an", "-c:v", "libx264",
                        "-crf", "16", "-pix_fmt", "yuv420p", "-preset", "veryfast", "-movflags", "+faststart",
                        movie], check=True)
        info = subprocess.check_output([
            "ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0",
            "-show_entries", "stream=nb_read_frames,width,height", "-of", "json", movie,
        ])
        video = json.loads(info)["streams"][0]
        actual = video["width"], video["height"], int(video["nb_read_frames"])
        if actual != (width, height, length):
            raise SystemExit(f"{name} expected {width} × {height} and {length} frames, got {actual}")
        # Publish without replacing a previous review, even if two renders race.
        os.link(movie, output)
        print(f"Verified {length / 30:.2f}s", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recordings", nargs="+")
    parser.add_argument("--frames", action="store_true", help="one sample per frame for 30 fps challenge recordings")
    parser.add_argument("--trim", type=int, default=0, help="trim this many frames at both ends")
    parser.add_argument("--smooth", action="store_true", help="render with local play settings")
    parser.add_argument("--clean", action="store_true", help="hide the HUD as with F2 during travel or combat")
    parser.add_argument("--height", type=int, default=900, choices=(900, 1080, 1440, 1800, 2160),
                        help="16:9 output height in pixels (default 900)")
    parser.add_argument("--port", type=int, default=8068)
    args = parser.parse_args()
    if args.trim < 0:
        parser.error("--trim cannot be negative")
    if not shutil.which("ffmpeg") or not shutil.which("ffprobe"):
        parser.error("Install FFmpeg with ffprobe to export MP4 clips")
    CLIPS.mkdir(parents=True, exist_ok=True)
    for name in args.recordings:
        export(name, args)
