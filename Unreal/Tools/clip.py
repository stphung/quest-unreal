"""Render a Quest recording or rig study in Unreal at 30 fps. Keep a verified MP4 and log."""

import argparse
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from editor_log import has_presentation_error
from frame_check import add_presets
import host

ROOT = Path(__file__).resolve().parents[1]
CLIPS = ROOT / "Progress/Clips"
TAKES = ROOT / "Saved/ArtReview"
EDITOR = host.EDITOR


def check_length(movie, width, height, length):
    info = subprocess.check_output([
        "ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0",
        "-show_entries", "stream=nb_read_frames,width,height,avg_frame_rate", "-of", "json", movie,
    ])
    video = json.loads(info)["streams"][0]
    actual = video["width"], video["height"], int(video["nb_read_frames"]), video["avg_frame_rate"]
    if actual != (width, height, length, "30/1"):
        raise SystemExit(f"{movie.name} expected {width} × {height} and {length} frames at 30fps, got {actual}")


def export(name, args):
    tape = TAKES / f"{name}.json"
    if not tape.exists() and not tape.is_symlink():
        tape = ROOT / "Review/Remaster" / tape.name
    if not name.isidentifier() or not tape.is_file() or tape.is_symlink():
        raise SystemExit(f"Missing or invalid recording in {TAKES} or Review/Remaster: {name}")
    source = tape.read_bytes()
    data = json.loads(source)
    if not data:
        raise SystemExit("Empty recording")
    if args.study:
        frames = (168 if args.quartet else 90) * len(data)
    else:
        ticks = next(iter(data.values()))["tickMs"]
        frames = len(data) if args.frames else math.ceil(len(data) * ticks * .03)
    width, height = args.height * 16 // 9, args.height
    stem = name + ("-Look" if args.look else "") + ("-Clean" if args.clean else "") + ("-Reply" if args.reply else "")
    if args.study == "solo":
        stem += "-Solo"
    if args.study == "offhand":
        stem += "-Thrust"
    if args.quartet:
        stem += "-Four"
    if args.no_trails:
        stem += "-UnlitBlade"
    if args.high:
        stem += "-High"
    clips = ROOT / "Saved/Clips" if name.startswith("Clearance_") else CLIPS
    output = clips / f"{stem}.mp4"
    number = 1
    while output.exists() or output.is_symlink():
        number += 1
        output = clips / f"{stem}-{number}.mp4"
    if args.trim * 2 >= frames:
        raise SystemExit("Trim exceeds clip length")
    length = frames - 2 * args.trim
    print(f"{name}   {length} frames   {width} × {height}   {output}", flush=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    # The Unreal capture path is ProjectSavedDir()/Clips/<take>.
    # Keep temporary frames and logs outside the review movies.
    scratch = ROOT / "Saved/Clips"
    scratch.mkdir(parents=True, exist_ok=True)
    log = scratch / output.with_suffix(".log").name
    with tempfile.TemporaryDirectory(prefix="Render_", dir=scratch) as tmp:
        work = Path(tmp)
        (work / "take.json").write_bytes(source)
        cmd = [EDITOR, ROOT / "Quest.uproject", "-game", "-RenderOffscreen", "-unattended",
               "-NoSplash", "-NoSound", "-NoP4", "-windowed", f"-ResX={width}", f"-ResY={height}",
               "-ForceRes", "-stdout", "-FullStdOutLogOutput", "-QuestReview",
               "-QuestClip", f"-QuestTake={work.name}", f"-ModelContextProtocolPort={args.port}"]
        if args.study:
            cmd.append("-QuestStudy")
            if args.study in ("hero", "solo", "offhand", "clearance"):
                cmd.append("-QuestForms")
            if args.study == "clearance":
                import check_clearance
                cmd.extend(check_clearance.replay_flags(name, data))
            if args.study == "offhand":
                import check_offhand
                cmd.extend(("-QuestStrikeAudit", "-QuestMotionAudit", "-QuestOffHandAudit",
                            f"-QuestStroke={check_offhand.DRIVE}"))
            if args.study == "solo":
                cmd.append("-QuestSolo")
            if args.reply:
                cmd.append("-QuestReply")
        else:
            cmd.append("-QuestMotion")
        if args.quartet:
            cmd.append("-QuestQuartet")
        if args.high:
            cmd.append("-QuestHigh")
        if args.no_trails:
            cmd.append("-QuestNoTrails")
        if args.clean:
            cmd.append("-QuestClean")
        if args.frames:
            cmd.append("-QuestFrames")
        if args.look:
            cmd.append(f"-QuestLook={args.look}")
        if args.preset:
            cmd.append(f"-QuestQuality={args.preset}")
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
        check_length(movie, width, height, length)
        # Publish without replacing a previous review, even if two renders race.
        os.link(movie, output)
        if args.study == "offhand":
            # Keep the private film even when it shows a bad pose.
            hero = check_offhand.HEROES[next(iter(data.values()))["figure"]]
            expected = {name: shot["equipment"][0][2] or "Starter" for name, shot in data.items()}
            check_offhand.check(text, hero, expected, live=False)
        print(f"Verified {length / 30:.2f}s", flush=True)
        return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recordings", nargs="+")
    parser.add_argument("--frames", action="store_true", help="one sample per frame for 30 fps challenge recordings")
    parser.add_argument("--study", choices=("hero", "enemies", "solo", "offhand", "clearance"),
                        help="compare 3-second rig rehearsals or replay a check_clearance.py strike")
    parser.add_argument("--high", action="store_true", help="check the blade from above during a solo study")
    parser.add_argument("--quartet", action="store_true", help="show the four consecutive fitted blows at 30 fps")
    parser.add_argument("--no-trails", action="store_true", help="hide blade glints and trails for motion review")
    parser.add_argument("--reply", action="store_true", help="second attack of each hero weapon")
    parser.add_argument("--trim", type=int, default=0, help="trim this many frames at both ends")
    add_presets(parser)
    parser.add_argument("--clean", action="store_true", help="hide the HUD as with F2 during travel or combat")
    parser.add_argument("--look", metavar="DEGREES,DISTANCE", type=lambda text: ",".join(str(float(n)) for n in text.split(",")),
                        help="stand beside the hero's head, as look does in playtest.py")
    parser.add_argument("--height", type=int, default=900, choices=(900, 1080, 1440, 1800, 2160),
                        help="16:9 output height in pixels (default 900)")
    parser.add_argument("--port", type=int, default=host.free_port())
    args = parser.parse_args()
    if args.study in ("offhand", "clearance"):
        CLIPS = ROOT / "Saved/Clips"
        if args.trim:
            parser.error(f"Keep all frames for the {args.study} study")
    if args.study and (args.clean or args.frames):
        parser.error("Rig studies have fixed timing and captions")
    if args.high and args.study != "solo":
        parser.error("--high needs --study solo")
    if args.quartet and (args.study not in ("hero", "solo") or args.reply):
        parser.error("--quartet needs --study hero or --study solo without --reply")
    if args.reply and args.study != "hero":
        parser.error("--reply needs --study hero")
    if args.trim < 0:
        parser.error("--trim cannot be negative")
    if not shutil.which("ffmpeg") or not shutil.which("ffprobe"):
        parser.error("Install FFmpeg with ffprobe to export MP4 clips")
    CLIPS.mkdir(parents=True, exist_ok=True)
    for name in args.recordings:
        export(name, args)
