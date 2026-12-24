"""Add a scored animatic or production film to the local Act I report."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

import progress


def shot(text):
    try:
        seconds, label = text.split("=", 1)
        if float(seconds) >= 0 and label.strip():
            return float(seconds), label.strip()
    except ValueError:
        pass
    raise argparse.ArgumentTypeError("Expected seconds=description")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("film", type=Path, help="Quest-Departure-NN.mp4 with chapter metadata")
    parser.add_argument("--shot", type=shot, action="append", required=True,
                        help="Repeat for each review frame, in seconds=description format")
    parser.add_argument("--poster", type=float, required=True, help="Cover frame in seconds")
    parser.add_argument("--title", required=True, help="Headline for Progress and Updates")
    parser.add_argument("--summary", required=True, help="What this cut shows")
    parser.add_argument("--next", required=True, help="What to review next")
    parser.add_argument("--production", action="store_true", help="Identify this cut as the rendered movie")
    parser.add_argument("--evidence", help="State the tests and limitations of this cut")
    parser.add_argument("--before", help="Prior report cut to compare with the new film")
    parser.add_argument("--compare", type=shot, action="append", default=[], help="Matched still, seconds=label")
    parser.add_argument("--game-capture", type=Path, help="A separate, silent Live-*.mp4 from Unreal")
    parser.add_argument("--game-poster", type=float, default=.4, help="Game capture cover time in seconds")
    args = parser.parse_args()
    key = args.film.stem
    if not re.fullmatch(r"Quest-Departure-\d{2}\.mp4", args.film.name):
        parser.error("Expected Quest-Departure-NN.mp4")
    data = progress.load()
    if key in data["covers"]:
        parser.error("This cut already has a report entry. Publish a new revision or use progress.py note.")
    if args.production and not args.evidence:
        parser.error("Document the production checks with --evidence")
    if bool(args.before) != bool(args.compare) or args.before and args.before not in data["animatics"]:
        parser.error("Use --compare with --before and an existing departure cut")
    if args.before and data["animatics"][args.before]["fps"] != 24:
        parser.error("Use a matching frame rate for the comparison")
    if args.game_capture:
        capture = args.game_capture
        if not re.fullmatch(r"Live-[a-zA-Z0-9-]+\.mp4", capture.name):
            parser.error("Expected Live-*.mp4")
        destination = progress.CLIPS / capture.name
        if capture.stem in data["covers"] or (destination.exists() and not destination.samefile(capture)):
            parser.error("Use a new name for the game capture to preserve prior evidence")
        streams = json.loads(subprocess.check_output([
            "ffprobe", "-v", "error", "-of", "json", "-show_streams", capture]))["streams"]
        if len(streams) != 1 or streams[0]["codec_type"] != "video" or streams[0]["r_frame_rate"] != "30/1":
            parser.error("Use a silent 30 fps playtest recording")
        seconds = float(streams[0]["duration"])
        if not 0 <= args.game_poster < seconds:
            parser.error("Game poster outside the recording")
        title = "Departure · Unreal playback"
        data["covers"][capture.stem] = [capture.stem, capture.stem, 0, title, "%d:%02d" % divmod(round(seconds), 60)]
        data["videos"].insert(0, [capture.stem, "Cinematics",
            "Live Unreal test. A ready character opens the film in Journey, skips, then replays it. "
            "The recording omits the middle of the second screening."])
    meta = json.loads(subprocess.check_output([
        "ffprobe", "-v", "error", "-of", "json", "-show_chapters", "-show_streams", args.film]))
    video = next(s for s in meta["streams"] if s["codec_type"] == "video")
    fps = 24
    if video["r_frame_rate"] != f"{fps}/1" or not any(s["codec_type"] == "audio" for s in meta["streams"]):
        parser.error("Expected a 24 fps film with audio")
    chapters = [[round(fps * float(c["start_time"])), c["tags"]["title"]] for c in meta["chapters"]]
    if not chapters or chapters[0][0] != 0:
        parser.error("Include chapter markers starting at frame zero")
    duration = float(video["duration"])
    if any(not 0 <= t < duration for t in [args.poster] + [s for s, _ in args.shot + args.compare]):
        parser.error("Frame outside the movie")
    length = "%d:%02d" % divmod(round(duration), 60)
    shots = [[f"{key}-{i}", t, label] for i, (t, label) in enumerate(args.shot, 1)]
    pairs = [[f"{key}-before-{i}", f"{key}-after-{i}", t, label]
             for i, (t, label) in enumerate(args.compare, 1)]
    frames = [(key, args.poster, args.film)] + [(name, t, args.film) for name, t, _ in shots]
    for before, after, t, _ in pairs:
        frames.extend([(before, t, progress.CLIPS / (args.before + ".mp4")), (after, t, args.film)])
    if args.game_capture:
        frames.append((capture.stem, args.game_poster, capture))
    for name, _, _ in frames:
        if (progress.ART / (name + ".jpg")).exists():
            parser.error(f"Preserving existing still {name}")
    target = progress.CLIPS / args.film.name
    progress.CLIPS.mkdir(exist_ok=True, parents=True)
    progress.ART.mkdir(exist_ok=True, parents=True)
    if target.exists() and not args.film.samefile(target):
        parser.error(f"{target.name} already exists. Check the local copy before publishing.")
    title = ("Departure · Cinematic " if args.production else "Departure · Animatic ") + key[-2:]
    data["covers"][key] = [key, key, 0, title, length]
    data["chapters"][key] = chapters
    data.setdefault("animatics", {})[key] = dict(fps=fps, shots=shots)
    cut = data["animatics"][key]
    if args.production:
        cut["production"] = True
    if args.before:
        cut.update(before=args.before, comparisons=pairs)
    if args.game_capture:
        cut["live"] = capture.stem
    data["videos"].insert(0, [key, "Cinematics", args.summary])
    if "Cinematics" not in data["areas"]:
        data["areas"].insert(data["areas"].index("Progression") + 1, "Cinematics")
    item = next((r for r in data["items"] if r["id"] == "departure"), None)
    if item is None:
        item = dict(id="departure", name="The Vessel’s departure · Act I cinematic", area="Cinematics")
        data["items"].append(item)
    item.update(issue=3, summary=args.summary, media=key,
                evidence=args.evidence or "The five story beats are mapped from Quest’s original twelve lines. "
                         "These are preproduction films. The Unreal playtest still ends with the Vessel docked.",
                next=args.next, extra=[shots[0][0], "View still"])
    data["focus"] = dict(id=item["id"], title=args.title, media=key, body=args.summary,
                         next=args.next, label="Cinematic review   ·   Act I finale")
    with tempfile.TemporaryDirectory(dir=progress.CLIPS) as tmp:
        if args.game_capture and not destination.exists():
            shutil.copyfile(capture, Path(tmp) / capture.name)
        for name, second, source in frames:
            subprocess.run(["ffmpeg", "-v", "error", "-ss", str(second), "-i", source,
                            "-frames:v", "1", "-vf", "scale=1280:-2", "-q:v", "2",
                            Path(tmp) / (name + ".jpg")], check=True)
            if not (Path(tmp) / (name + ".jpg")).is_file():
                parser.error(f"Could not read {second} from {source.name}")
        if not target.exists():
            shutil.copyfile(args.film, Path(tmp) / target.name)
        added = []
        try:
            # Publish without replacing an existing review or proof. If any
            # check fails, leave the previous report playable and retryable.
            for src in Path(tmp).iterdir():
                dst = (progress.ART if src.suffix == ".jpg" else progress.CLIPS) / src.name
                os.link(src, dst)
                added.append((src, dst))
            progress.check(data, recordings=True)
            progress.publish(data, item["id"], args.title, args.summary)
        except BaseException:
            for src, dst in added:
                if dst.exists() and src.samefile(dst):
                    dst.unlink()
            raise


if __name__ == "__main__":
    main()
