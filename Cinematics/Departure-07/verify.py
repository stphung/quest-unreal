"""Check the cut against the authored Quest lines, then optionally its encoded picture and sound.

--source needs only Python and the pinned rules. The movie checks also need FFmpeg.
"""
from __future__ import annotations

import argparse
from array import array
import json
from math import atan, atan2, degrees, isfinite, log10
from pathlib import Path
import re
from statistics import mean
from subprocess import PIPE, Popen, check_output
import sys

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path.insert(0, str(REPO / "Unreal/Tools"))
import host  # Makes Windows read these files as UTF-8.

FPS, SECONDS = 24, 102
GAME = HERE / "Quest-Departure-07.mp4"
MASTER = HERE / "Quest-Departure-07-4K.mp4"
FRAMES = FPS * SECONDS


def expect(condition, detail):
    if not condition:
        raise ValueError(detail)


def source():
    transcript = (REPO / "QuestCore/src/vessel/transition.rs").read_text()
    beats = re.findall(r'heading: "([^"]+)",\s*lines:\s*&\[(.*?)\]', transcript, re.S)
    expect([title for title, _ in beats] ==
           ["Farewell", "Unweaving", "Construction", "Launch", "Void"],
           "Check the five original beats against the pinned rules")
    spoken = [line for _, block in beats[:-1] for line in re.findall(r'^\s*"([^"]+)",', block, re.M)]
    timeline = (HERE / "timeline.hpp").read_text()
    cues = re.findall(r'\{([\d.]+),([\d.]+),"([^"]+)"\}', timeline)
    expect(len(cues) == 12 and [line for _, _, line in cues] == spoken,
           "Film dialogue differs from QuestCore")
    previous = 0
    for start, end, line in cues:
        start, end = float(start), float(end)
        expect(previous <= start and 2.5 < end-start and end <= 80, f"Check caption at {start}")
        previous = end
    chapters = re.findall(r'TIMEBASE=1/1000\nSTART=(\d+)\nEND=(\d+)\ntitle=(.+)',
                          (HERE / "chapters.ffmeta").read_text())
    expect(len(chapters) == 11, "Missing navigation chapters")
    previous = 0
    for start, end, name in chapters:
        expect(int(start) == previous < int(end), f"Check chapter {name}")
        previous = int(end)
    expect(previous == SECONDS*1000, "Chapters must cover the entire movie")
    original = HERE.parent / "Departure-06/source"
    # Both computers' drawing files are required on either one.
    required = ["film.cpp", "metal.mm", "metal.shader", "direct3d.cpp", "direct3d.shader", "check.cpp",
                "stage.hpp", "hero_check.hpp", "rowan.py", "render.sh", "render.py", "mix.py",
                "type/LibreBaskerville.ttf", "type/OFL.txt", "Ridge.opus",
                "../Departure-06/source/mix.sh", "../Departure-06/source/score.sh"]
    for file in [path for kind in ("hpp", "mm", "cpp", "shader") for path in HERE.glob("*." + kind)]:
        required.extend(re.findall(r'^#include "([^"]+)"', file.read_text(), re.M))
    for name in set(required):
        expect((HERE / name).is_file() and (HERE / name).stat().st_size, f"Missing {name}")
    for glob in ("music-12s-*.wav", "music-18s-*.wav", "music-72s-*.wav"):
        files = list(original.glob(glob))
        expect(len(files) == 1 and files[0].stat().st_size > 100000, f"Missing recording {glob}")
    with (HERE / "Ridge.opus").open("rb") as fx:
        expect(b"OpusHead" in fx.read(64), "Missing the additional effects recording")
    print("Five beats, twelve original Quest lines, eleven chapters and source inputs verified.")
    return chapters


def media(path, width, chapters):
    data = json.loads(check_output(["ffprobe", "-v", "error", "-show_chapters",
                                    "-show_streams", "-of", "json", path]))
    tracks = data["streams"]
    video, = [s for s in tracks if s["codec_type"] == "video"]
    audio, = [s for s in tracks if s["codec_type"] == "audio"]
    expect([video["width"], video["height"]] == [width, width//2] and
           video["codec_name"] == "h264" and video["pix_fmt"] == "yuv420p" and
           video["color_space"] == "bt709" and video["avg_frame_rate"] == f"{FPS}/1" and
           int(video["nb_frames"]) == FRAMES, "Unexpected picture format or frame count")
    expect(audio["codec_name"] == "aac" and audio["channels"] == 2 and
           audio["sample_rate"] == "48000", "Expected stereo AAC at 48 kHz")
    for stream in (video, audio):
        expect(abs(float(stream["start_time"])) < .001 and
               abs(float(stream["duration"]) - SECONDS) < 1/FPS, "Unexpected track timing")
    table = [(round(float(c["start_time"])*1000), round(float(c["end_time"])*1000),
              c["tags"]["title"]) for c in data["chapters"]]
    expect(table == [(int(a), int(b), label) for a, b, label in chapters], "Chapter mismatch")
    print(f"{path.name}   {width} × {width//2}, {FRAMES} frames at {FPS} fps, stereo, {SECONDS}s")


def decode(path):
    """Read every frame. Check for black gaps, stalls and a transient jump at the weave dissolve."""
    count = 0
    last = None
    freeze = 0
    with Popen(["ffmpeg", "-nostdin", "-v", "error", "-xerror", "-i", path, "-an",
                "-vf", "scale=128:64:flags=area,format=gray", "-fps_mode", "passthrough",
                "-f", "rawvideo", "-"], stdout=PIPE) as proc:
        while frame := proc.stdout.read(8192):
            expect(len(frame) == 8192, "Partial decoded video frame")
            time = count / FPS
            if 1.25 <= time < 100.5 and not 17.4 <= time <= 18.45:
                expect(max(frame) > 45, f"Black frame at {time:.3f}s")
                freeze = freeze + 1 if frame == last else 0
                expect(freeze < 5, f"Frozen picture at {time:.3f}s")
            if 31.1 <= time <= 31.4 or 85.69 <= time <= 85.82:
                # A strict time comparison used to reveal the valley for one frame.
                change = sum(abs(a-b) for a, b in zip(last, frame)) / len(frame)
                expect(change < 7, f"Flash through the scenery at {time:.3f}s")
            last = frame
            count += 1
        expect(proc.wait() == 0 and count == FRAMES, f"Decoded {count} frames")
    cmd = ["ffmpeg", "-nostdin", "-v", "error", "-xerror", "-i", path, "-map", "0:a:0",
           "-vn", "-ar", "48000", "-f", "f32le", "-"]
    peak, length = 0, 0
    with Popen(cmd, stdout=PIPE) as proc:
        while block := proc.stdout.read(48000*8):
            samples = array("f", block)
            high = max(map(abs, samples))
            expect(isfinite(high) and high < 1, f"Overload in second {length//96000}")
            if length < 94*96000:
                expect(high > .0005, f"Unexpected silence in second {length//96000}")
            peak = max(peak, high)
            length += len(samples)
        expect(proc.wait() == 0 and abs(length-SECONDS*96000) < 4096, "Incomplete soundtrack")
    print(f"Decoded the full film. Soundtrack peak {20*log10(peak):.1f} dBFS.")


def window(frame, dt):
    # Track one cabin window during the wide flight past Haven.
    x0, y0 = round(738+29.76*dt), round(281-8.95*dt)
    dots = [(x, y) for x in range(x0-25, x0+26) for y in range(y0-26, y0+27)
            if frame[y*1000+x] > 207]
    expect(len(dots) >= 180, f"Lost the cabin at {81+dt:.3f}s")
    return tuple(map(mean, zip(*dots)))


def exhaust(frame):
    # Fit a line to bright points in the encoded wake, independent of the rig.
    samples = []
    for x in range(50, 415, 4):
        y = round(400.2+.3006*(554.42-x))
        weights = [max(0,frame[(y+k)*1000+x]-225)**2 for k in range(-42, 43)]
        if sum(weights) > 100:
            offset = sum((j-42)*w for j,w in enumerate(weights))/sum(weights)
            samples.append((x,y+offset))
    expect(len(samples) >= 50, "Lost the plume")
    xm, ym = map(mean, zip(*samples))
    slope = sum((x-xm)*(ym-y) for x,y in samples)/sum((x-xm)**2 for x,y in samples)
    return degrees(atan(slope))


def direction(path):
    points, jets = [], []
    cmd = ["ffmpeg", "-v", "error", "-xerror", "-ss", "79.5", "-i", path, "-frames:v", "97",
           "-vf", "scale=1920:960:flags=lanczos,crop=1000:620:0:160", "-pix_fmt", "gray",
           "-f", "rawvideo", "-"]
    with Popen(cmd, stdout=PIPE) as proc:
        for i in range(97):
            frame = proc.stdout.read(620000)
            expect(len(frame) == 620000, "Incomplete frame in cloud break")
            points.append(window(frame, i/24-1.5))
            jets.append(exhaust(frame))
        expect(proc.wait() == 0, "Decode failed")
    for i in range(0,96,24):
        x, y = points[i]
        xx, yy = points[i+24]
        motion = degrees(atan2(y-yy,xx-x))
        angle = mean(jets[i:i+24])
        print(f"{79.5+i/24:.1f}–{80.5+i/24:.1f}s   window {motion:.2f}°   wake {angle:.2f}°")
        expect(xx > x and yy < y and abs(angle-motion) < 1,
               "Check the direction of flight in the export")


def verify(path, width):
    media(path, width, source())
    decode(path)
    direction(path)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    check = parser.add_mutually_exclusive_group()
    check.add_argument("--source", action="store_true", help="CI. No game launch, FFmpeg or render")
    check.add_argument("--master", action="store_true")
    args = parser.parse_args()
    if args.source:
        source()
    else:
        verify(MASTER, 3840) if args.master else verify(GAME, 1920)
