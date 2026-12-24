"""Add a scored, chaptered Act I animatic to the local progress report."""
import argparse
import json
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
    parser.add_argument("--next", required=True, help="Where to resume")
    args = parser.parse_args()
    key = args.film.stem
    if not re.fullmatch(r"Quest-Departure-\d{2}\.mp4", args.film.name):
        parser.error("Expected Quest-Departure-NN.mp4")
    data = progress.load()
    if key in data["covers"]:
        parser.error("This cut already has a report entry. Publish a new revision or use progress.py note.")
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
    if any(not 0 <= t < duration for t in [args.poster] + [s for s, _ in args.shot]):
        parser.error("Frame outside the movie")
    length = "%d:%02d" % divmod(round(duration), 60)
    shots = [[f"{key}-{i}", t, label] for i, (t, label) in enumerate(args.shot, 1)]
    target = progress.CLIPS / args.film.name
    progress.CLIPS.mkdir(exist_ok=True, parents=True)
    progress.ART.mkdir(exist_ok=True, parents=True)
    if target.exists() and not args.film.samefile(target):
        parser.error(f"{target.name} already exists. Check the local copy before publishing.")
    with tempfile.TemporaryDirectory(dir=progress.CLIPS) as tmp:
        for name, second, _ in [[key, args.poster, ""]] + shots:
            subprocess.run(["ffmpeg", "-v", "error", "-ss", str(second), "-i", args.film,
                            "-frames:v", "1", "-vf", "scale=1280:-2", "-q:v", "2",
                            Path(tmp) / (name + ".jpg")], check=True)
        if not target.exists():
            shutil.copyfile(args.film, Path(tmp) / target.name)
        for file in Path(tmp).iterdir():
            file.rename((progress.ART if file.suffix == ".jpg" else progress.CLIPS) / file.name)
    title = "Departure · Animatic " + key[-2:]
    data["covers"][key] = [key, key, 0, title, length]
    data["chapters"][key] = chapters
    data.setdefault("animatics", {})[key] = dict(fps=fps, shots=shots)
    data["videos"].insert(0, [key, "Cinematics", args.summary])
    if "Cinematics" not in data["areas"]:
        data["areas"].insert(data["areas"].index("Progression") + 1, "Cinematics")
    item = next((r for r in data["items"] if r["id"] == "departure"), None)
    if item is None:
        item = dict(id="departure", name="The Vessel’s departure · Act I cinematic", area="Cinematics")
        data["items"].append(item)
    item.update(issue=3, summary=args.summary, media=key,
                evidence="The five story beats are mapped from Quest’s original twelve lines. "
                         "These are preproduction films. The Unreal playtest still ends with the Vessel docked.",
                next=args.next, extra=[shots[0][0], "View still"])
    data["focus"] = dict(id=item["id"], title=args.title, media=key, body=args.summary,
                         next=args.next, label="Cinematic review   ·   Act I finale")
    progress.check(data, recordings=True)
    progress.publish(data, item["id"], args.title, args.summary)


if __name__ == "__main__":
    main()
