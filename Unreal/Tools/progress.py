"""Update the local Act I playtest report. No server or account is required."""
from __future__ import annotations

import argparse
from datetime import datetime
from html.parser import HTMLParser
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "Progress/Images"
REPORT = ROOT / "Progress/status.js"
CLIPS = ROOT / "Progress/Clips"
PREFIX, END = "receiveQuestStatus(", ");"


def load():
    src = REPORT.read_text(encoding="utf-8").strip()
    if not src.startswith(PREFIX) or not src.endswith(END):
        raise ValueError(f"Unexpected report format at {REPORT}")
    return json.loads(src[len(PREFIX):-len(END)])


def check(data, recordings=False, *, assets=None):
    def require(condition, detail):
        if not condition:
            raise ValueError(detail)

    def safe(name):
        require(re.fullmatch("[A-Za-z0-9_-]+", name), f"Bad identifier {name}")

    items = {item["id"]: item for item in data["items"]}
    require(len(items) == len(data["items"]), "Reused feature ID")
    images, films = set(), {}
    for key, (image, name, start, title, length) in data["covers"].items():
        safe(key)
        safe(name)
        images.add(image)
        require(start >= 0 and title and length, f"Check cover {key}")
        films[name] = max(start, films.get(name, 0))

    def media(asset):
        if asset not in data["covers"]:
            images.add(asset)

    for key, item in items.items():
        safe(key)
        require(item["state"] in data["states"] and item["area"] in data["areas"], key)
        require(item["name"] and item["summary"] and item["evidence"], key)
        if item.get("media"):
            media(item["media"])
        if item.get("extra"):
            images.add(item["extra"][0])
    for key, group, caption in data["videos"]:
        require(key in data["covers"] and group and caption, key)
    if "remaster" in items:
        # Keep the paired stills and excerpt controls usable in the offline report.
        page = REPORT.parent / "Remaster.html"

        class ReviewMedia(HTMLParser):
            def handle_starttag(self, tag, attrs):
                values = dict(attrs)
                for attr in ("src", "poster", "data-src", "data-poster"):
                    if attr not in values:
                        continue
                    path = values[attr]
                    still = re.fullmatch(r"Images/([A-Za-z0-9_-]+)\.jpg", path)
                    if still:
                        images.add(still[1])
                        continue
                    clip = re.fullmatch(r"Clips/([A-Za-z0-9_-]+)\.mp4", path)
                    require(clip and clip[1] in films, f"Unknown review media {path}")
                    if attr == "data-src":
                        start, end = float(values["data-start"]), float(values["data-end"])
                        require(0 <= start < end, f"Check the excerpt in {path}")
                        films[clip[1]] = max(films[clip[1]], end)

        review = ReviewMedia()
        review.feed(page.read_text(encoding="utf-8"))
        review.close()
        if assets is not None:
            assets.add(page)

    animatics = data.get("animatics", {})
    if animatics:
        for page in ["Departure.html", "Storyboard.html"]:
            companion = REPORT.parent / page
            require(companion.is_file(), f"Missing {page}")
            if assets is not None:
                assets.add(companion)
        require(items["departure"]["media"] in animatics, "Missing featured animatic")
    for name, cut in animatics.items():
        require(name in films and name in data["chapters"] and name in data["covers"], name)
        require(cut["fps"] == 24 and cut["shots"], f"Check animatic {name}")
        if cut.get("sourceRevision"):
            safe(name)
            source = REPORT.parent / "Sources" / (name + ".zip")
            with ZipFile(source) as archive:
                require(archive.comment.decode() == cut["sourceRevision"], f"Source mismatch for {name}")
                if recordings or assets is not None:
                    require(archive.testzip() is None, f"Damaged sources for {name}")
            if assets is not None:
                assets.add(source)
        for image, second, label in cut["shots"]:
            require(second >= 0 and label, f"Invalid shot for {name}")
            images.add(image)
            films[name] = max(films[name], second)
    for name, chapters in data.get("chapters", {}).items():
        require(name in films and chapters, f"Missing film for chapters in {name}")
        previous = -1
        for frame, label in chapters:
            require(isinstance(frame, int) and frame > previous and label, f"Check chapters in {name}")
            films[name] = max(films[name], frame / animatics.get(name, {}).get('fps', 30))
            previous = frame
    focus = data["focus"]
    require(focus["media"] in data["covers"] and focus["id"] in items, "Check cover story")
    for row in data["updates"] + data["checks"]:
        require(row[3] in items, row[3])
    for row in data["updates"]:
        if len(row) > 4 and row[4]:
            media(row[4])
    dates = [datetime.fromisoformat(data["updated"])]
    dates += [datetime.fromisoformat(row[0]) for row in data["updates"]]
    require(all(d.tzinfo is not None for d in dates), "Include the UTC offset in each timestamp")
    require(dates == sorted(dates, reverse=True), "Put the latest update first")
    require(len({g["id"] for g in data["trials"]}) == len(data["trials"]), "Duplicate board")
    for i, trial in enumerate(data["trials"]):
        require(trial["frame"] == 135 * i, "Check challenge chapter offsets")
    for kind, win in data["victories"].items():
        require(any(g["id"] == kind for g in data["trials"]), kind)
        media(win["proof"])
        if "reward" in win:
            key = win["proof"]
            require(key in data["covers"] and win["reward"], kind)
            require(0 <= win["finish"] < win["claim"], f"Check {kind} markers")
            name = data["covers"][key][1]
            films[name] = max(films[name], win["claim"])
    gallery = data.get("bestiary", {})
    require(len(gallery) <= data.get("formCount", 0), "Unexpected Bestiary size")
    seen = set()
    for mesh, entry in gallery.items():
        safe(mesh)
        key = entry["proof"]
        require(key in data["covers"] and key not in seen, f"Check Bestiary clip for {mesh}")
        seen.add(key)
        cover = data["covers"][key]
        require(cover[1] == key and cover[3] == entry["name"] and key.startswith("Form-"), mesh)
        require(entry["zone"] > 0 and entry["bones"] > 0 and entry["role"], mesh)
    for image in images:
        safe(image)
        require((ART / (image + ".jpg")).is_file(), f"Missing screenshot {image}")
    if assets is not None:
        assets.update(ART / (name + ".jpg") for name in images)
        assets.update(CLIPS / (name + ".mp4") for name in films)
    if recordings:
        for name, start in films.items():
            info = subprocess.check_output([
                "ffprobe", "-v", "error", "-of", "json",
                "-show_entries", "stream=codec_type,duration,width,height,r_frame_rate", CLIPS / (name + ".mp4")
            ])
            streams = json.loads(info)["streams"]
            stream = next(s for s in streams if s["codec_type"] == "video")
            fps = animatics.get(name, {}).get("fps", 30)
            require(stream["r_frame_rate"] == f"{fps}/1", f"Check frame rate in {name}")
            if name in animatics:
                require(any(s["codec_type"] == "audio" for s in streams), f"Missing music in {name}")
            require(float(stream["duration"]) > start, f"Missing timestamp in {name}")
            if name in seen:
                require(abs(float(stream["duration"]) - 3) < .001, f"Check three-second study {name}")
            if name == data["covers"]["all"][1]:
                require(float(stream["duration"]) >= len(data["trials"]) * 4.5, name)
    return f"{len(items)} items, {len(images)} images, {len(films)} movies, {len(data['updates'])} updates"


def stamp():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def publish(data, item, title, detail):
    """Publish in one rename so an open page never sees a partial update."""
    data["updated"] = stamp()
    # Each history entry keeps its own evidence when a later test changes the feature.
    current = next(row for row in data["items"] if row["id"] == item)
    focus = data["focus"]
    proof = focus["media"] if (focus["id"], focus["title"]) == (item, title) else current.get("media")
    data["updates"].insert(0, [data["updated"], title, detail, item, proof])
    print(check(data))
    text = PREFIX + json.dumps(data, indent=2, ensure_ascii=False) + END + "\n"
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=REPORT.parent, delete=False) as f:
        f.write(text)
    os.chmod(f.name, 0o644)
    os.replace(f.name, REPORT)


def export(data):
    """Keep an offline snapshot without including profiles, logs or unreferenced captures."""
    files = {ROOT / "Progress.html", REPORT.parent / "report.js", REPORT.parent / "report.css",
             REPORT.parent / "Continuing.html"}
    print(check(data, recordings=True, assets=files))
    gallery = CLIPS / "Quest-Act-I.html"
    if gallery.is_file():
        groups = json.loads(gallery.read_text().split("const groups=", 1)[1].split(";\n", 1)[0])
        for group in groups:
            if group["id"] == "progress":
                for row in group["items"]:
                    if not re.fullmatch(r"Journal/[A-Za-z0-9_-]+\.png", row[3]):
                        raise ValueError("Unexpected journal path")
                    files.add(CLIPS / row[3])
            else:
                films = [group["film"]] if group.get("film") else [row[3] for row in group["items"]]
                for name in films:
                    if not re.fullmatch(r"[A-Za-z0-9_-]+", name):
                        raise ValueError("Unexpected chapter path")
                    files.add(CLIPS / (name + ".mp4"))
        files.add(CLIPS / "MoonlitBay-CarpAndPerch.png")
    snapshot = {**data, "snapshot": True, "hasChapters": gallery.is_file()}
    text = PREFIX + json.dumps(snapshot, indent=2, ensure_ascii=False) + END + "\n"
    prefix = "Quest Act I/"
    # Never overwrite an earlier review. Finish and verify the archive off to
    # the side so a reader cannot open a half-written copy.
    with tempfile.TemporaryDirectory(prefix="Bundle_", dir=CLIPS) as tmp:
        path = Path(tmp) / "report.zip"
        with ZipFile(path, "w") as bundle:
            for source in sorted(files):
                if not source.is_file() or source.resolve() != source:
                    raise ValueError(f"Missing or redirected asset {source.name}")
                bundle.write(source, prefix + source.relative_to(ROOT).as_posix())
            if gallery.is_file():
                chapter_page = gallery.read_text(encoding="utf-8")
                chapter_page = chapter_page.replace("../../IMPORTING.md", "../../Progress.html#item-import")
                chapter_page = chapter_page.replace("../../README.md", "../../Progress.html#controls")
                chapter_page = chapter_page.replace("Save import guide ↗", "Terminal saves ↗")
                bundle.writestr(prefix + "Progress/Clips/Quest-Act-I.html", chapter_page)
            bundle.writestr(prefix + "Progress/status.js", text)
        total = len(files) + 1 + int(gallery.is_file())
        with ZipFile(path) as bundle:
            if bundle.testzip() is not None or len(bundle.namelist()) != total:
                raise RuntimeError("Incomplete review archive")
        stamp_id = datetime.now().strftime("%Y%m%d-%H%M%S")
        destination = ROOT / f"Quest-Act-I-Report-{stamp_id}.zip"
        os.link(path, destination)
        print(f"Verified {total} files in {destination}")


def main():
    data = load()
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("export", help="make a portable offline zip of the report, including its videos")
    validate = commands.add_parser("check", help="validate links, statuses and the timeline")
    validate.add_argument("--media", action="store_true", help="verify the local films with ffprobe")
    note = commands.add_parser("note", help="record a milestone, with an optional change of status")
    note.add_argument("item", choices=[x["id"] for x in data["items"]])
    note.add_argument("title")
    note.add_argument("detail")
    note.add_argument("--state", choices=data["states"])
    note.add_argument("--summary")
    note.add_argument("--evidence")
    note.add_argument("--next", help="next step for that item")
    note.add_argument("--cover", choices=data["covers"], help="feature this update and film at the top")
    args = parser.parse_args()
    if args.command == "export":
        export(data)
        return
    if args.command == "check":
        print(check(data, args.media))
        return
    current = next(x for x in data["items"] if x["id"] == args.item)
    for field in ("state", "summary", "evidence", "next"):
        if getattr(args, field) is not None:
            current[field] = getattr(args, field)
    if current["state"] == "done":
        current.pop("next", None)
    if args.cover:
        data["focus"] = dict(id=args.item, title=args.title, media=args.cover,
                             body=args.detail, next=args.next or "", label="Latest change")
    publish(data, args.item, args.title, args.detail)


if __name__ == "__main__":
    main()
