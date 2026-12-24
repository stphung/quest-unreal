"""Encode and publish directly captured pictures from a disposable Unreal playtest."""
from __future__ import annotations

from itertools import count
import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import progress

# Only these disposable menu tests support extended viewing pauses.
GUIDES = {
    "New": ("roster", "A new adventure", 5.0,
            "Create Nia, inspect her character sheet and achievements, then rejoin the adventure from the roster."),
    "Panels": ("journal", "Inside a late-game save", 11.2,
               "Inspect the Loom, back out of a demolition, then visit the Chronicle, Journey and Deep pages."),
    "Import": ("import", "Find both heroes after an import", 14.0,
               "Copy Rowan, return to Nia with L and find Rowan again without making a second copy. A restart checks that both heroes stay visible."),
    "MixedImport": ("import", "Stay with the original hero", 17.3,
                    "Review three damaged exports and copy the readable saves. Press Esc to stay with Nia, then open Rowan’s copy from Accounts."),
}


def movie(views: Path, name: str):
    """Keep wall-clock timing by holding the last drawn frame until the next one arrives."""
    frames = sorted(views.glob("view-*.jpg"))
    if len(frames) < 2:
        raise ValueError("Unreal did not capture this viewport")
    micros = [int(f.stem.split("-")[-1]) for f in frames]
    length = 1 + round((micros[-1] - micros[0]) * 30 / 1_000_000)
    if length < 30 or length > 30 * 1800:
        raise ValueError("Unexpected capture time")
    progress.CLIPS.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="Play_", dir=progress.CLIPS) as tmp:
        encoded = Path(tmp) / "game.mp4"
        process = subprocess.Popen([
            "ffmpeg", "-v", "error", "-f", "image2pipe", "-framerate", "30", "-c:v", "mjpeg",
            "-i", "pipe:0", "-an", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "16",
            "-preset", "veryfast", "-movflags", "+faststart", encoded,
        ], stdin=subprocess.PIPE)
        i, last, packet = 0, None, None
        with process:
            for n in range(length):
                while i + 1 < len(frames) and (micros[i + 1] - micros[0]) * 30 <= n * 1_000_000:
                    i += 1
                if last != i:
                    last = i
                    packet = frames[i].read_bytes()
                process.stdin.write(packet)
        if process.returncode:
            raise RuntimeError("Could not encode the recording")
        meta = json.loads(subprocess.check_output([
            "ffprobe", "-v", "error", "-select_streams", "v:0", "-count_frames", "-of", "json",
            "-show_entries", "stream=width,height,nb_read_frames,r_frame_rate", encoded,
        ]))["streams"][0]
        if (meta["width"], meta["height"], meta["r_frame_rate"], int(meta["nb_read_frames"])) != (
                1600, 900, "30/1", length):
            raise RuntimeError(f"Incorrect dimensions or length {meta}")
        for number in count(1):
            out = progress.CLIPS / (name + (f"-{number}" if number != 1 else "") + ".mp4")
            try:
                os.link(encoded, out)
                break
            except FileExistsError:
                pass
    print(f"Verified {len(frames)} timed samples, {length} movie frames, {out}", flush=True)
    return out, length


def attach(report, key, title, category, detail, file, length, shot):
    progress.ART.mkdir(parents=True, exist_ok=True)
    seconds = round(length / 30)
    shot = min(shot, (length - 2) / 30)
    with TemporaryDirectory(prefix="Still_", dir=progress.CLIPS) as temp:
        image = Path(temp) / "frame.jpg"
        subprocess.run(["ffmpeg", "-v", "error", "-ss", str(shot), "-i", file, "-frames:v", "1",
                        "-vf", "scale=1280:-2", "-q:v", "3", image], check=True)
        os.replace(image, progress.ART / f"{key}.jpg")
    report["covers"][key] = [key, file.stem, 0, title, f"{seconds//60}:{seconds%60:02}"]
    report["videos"] = [v for v in report["videos"] if v[0] != key]
    report["videos"].insert(0, [key, category, detail])


def guide(mode, views, publish):
    # Called after all the assertions, including a second boot for an import.
    file, length = movie(views, "Live-" + mode)
    if not publish:
        return
    feature, title, shot, detail = GUIDES[mode]
    report = progress.load()
    # Keep earlier takes reachable from their original progress updates.
    key = "guide-" + file.stem.removeprefix("Live-")
    report["videos"] = [v for v in report["videos"]
                        if not (v[0] == "guide-" + mode or v[0].startswith("guide-" + mode + "-"))]
    attach(report, key, title, "Menus", detail, file, length, shot)
    entry = next(i for i in report["items"] if i["id"] == feature)
    if entry.get("media") not in report["covers"] and entry.get("media"):
        entry.setdefault("extra", [entry["media"], "View screenshot"])
    entry["media"] = key
    progress.publish(report, feature, title, detail)
