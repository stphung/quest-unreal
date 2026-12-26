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
from zipfile import BadZipFile, ZipFile

import host  # Text is UTF-8 on Windows too.
import review_archive

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "Progress/Images"
REPORT = ROOT / "Progress/status.js"
CLIPS = ROOT / "Progress/Clips"
GALLERY = CLIPS / "Quest-Act-I.html"
PAGES = {ROOT / "Progress.html", GALLERY} | {
    REPORT.parent / f"{name}.html"
    for name in ("Continuing", "Departure", "Reforged", "Remaster", "Storyboard")
}
STATIC = {REPORT.parent / "report.js", REPORT.parent / "report.css"}
PREFIX, END = "receiveQuestStatus(", ");"


def load():
    src = REPORT.read_text(encoding="utf-8").strip()
    if not src.startswith(PREFIX) or not src.endswith(END):
        raise ValueError(f"Unexpected report format at {REPORT}")
    return json.loads(src[len(PREFIX):-len(END)])


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def review_pages(images, films, archives):
    """Check source links and collect media references without opening movies."""
    pictures = set()
    downloads = set()
    links = PAGES | STATIC | {REPORT, ROOT / "IMPORTING.md", ROOT / "README.md"}

    class ReviewMedia(HTMLParser):
        def handle_starttag(self, tag, attrs):
            values = dict(attrs)
            for attr in ("src", "href", "poster", "data-src", "data-poster", "data-before",
                         "data-after", "data-film", "data-sun", "data-torch", "data-guard"):
                if attr not in values:
                    continue
                path = values[attr]
                if path.startswith(("#", "https://", "http://", "data:image/")):
                    continue
                path = path.partition("#")[0].partition("?")[0]
                target = Path(os.path.normpath(page.parent / path))
                if target.parent == ART and re.fullmatch(r"[A-Za-z0-9_-]+\.jpg", target.name):
                    images.add(target.stem)
                elif target.parent == CLIPS and target.suffix == ".mp4":
                    require(target.stem in films, f"Unknown review movie {path}")
                    if attr == "data-src":
                        start, end = float(values["data-start"]), float(values["data-end"])
                        require(0 <= start < end, f"Check the excerpt in {path}")
                        films[target.stem] = max(films[target.stem], end)
                elif target in archives:
                    downloads.add(target)
                elif target == CLIPS / "MoonlitBay-CarpAndPerch.png":
                    pictures.add(target)
                else:
                    require(target in links, f"Unknown link in {page.name}: {path}")

    for path in links:
        require(path.is_file() and path.stat().st_size, f"Missing or empty report file {path}")
    for page in sorted(PAGES):
        review = ReviewMedia()
        text = page.read_text(encoding="utf-8")
        require("<title>" in text, f"Missing report title in {page}")
        review.feed(text)
        review.close()

    # The chapter page has its own playlist and progression journal.
    _, declaration, text = GALLERY.read_text(encoding="utf-8").partition("const groups=")
    require(declaration, "Missing chapter index")
    groups, _ = json.JSONDecoder().raw_decode(text.lstrip())
    require(groups, "Missing chapter groups")
    for group in groups:
        require(group["items"], f"Empty chapter group {group['id']}")
        for row in group["items"]:
            if group["id"] == "progress":
                require(re.fullmatch(r"Journal/[A-Za-z0-9_-]+\.png", row[3]), "Unexpected journal path")
                pictures.add(CLIPS / row[3])
            else:
                name = group.get("film") or row[3]
                require(name in films and row[1] >= 0, f"Invalid chapter for {name}")
                films[name] = max(films[name], row[1] / 30)
    return pictures, downloads


def check(data, recordings=False, *, assets=None):
    """Collect source files for project checks, or portable files for a full media export."""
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
        require(item["area"] in data["areas"], key)
        if "issue" in item:
            require(type(item["issue"]) is int and item["issue"] > 0, f"Invalid GitHub issue for {key}")
        require(item["name"] and item["summary"] and item["evidence"], key)
        if item.get("media"):
            media(item["media"])
        if item.get("extra"):
            images.add(item["extra"][0])
    for key, group, caption in data["videos"]:
        require(key in data["covers"] and group and caption, key)
    sources, revision = review_archive.inputs()
    archives = {review_archive.KIT: revision}
    animatics = data.get("animatics", {})
    require(items["departure"]["media"] in animatics, "Missing featured departure cut")
    require(animatics.get(review_archive.FILM, {}).get("sourceRevision") == review_archive.REVISION,
            "Missing original Departure 06 source revision")
    for name, cut in animatics.items():
        require(name in films and name in data["chapters"] and name in data["covers"], name)
        require(cut["fps"] == 24 and cut["shots"], f"Check animatic {name}")
        if cut.get("sourceRevision"):
            safe(name)
            require(re.fullmatch(r"[0-9a-f]{40}", cut["sourceRevision"]), f"Check source revision for {name}")
            archives[review_archive.SOURCES / f"{name}.zip"] = cut["sourceRevision"]
        if "live" in cut:
            require(cut["live"] in films and cut["live"].startswith("Live-"),
                    f"Missing game proof for {name}")
        for original, replacement, at, description in cut.get("comparisons", []):
            before = cut.get("before")
            require(before in animatics and before in films and before != name,
                    f"Missing comparison cut for {name}")
            require(at >= 0 and description and original != replacement, f"Check comparison {name}")
            images.update((original, replacement))
            for clip in (before, name):
                films[clip] = max(films[clip], at)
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
    pictures, downloads = review_pages(images, films, archives)
    for image in images:
        safe(image)
    if not recordings and assets is not None:
        assets.update(sources | PAGES | STATIC | {REPORT})
    if recordings:
        media_files = pictures | {ART / f"{name}.jpg" for name in images}
        media_files.update(CLIPS / f"{name}.mp4" for name in films)
        for path in sorted(media_files):
            require(path.is_file() and path.stat().st_size, f"Missing or empty report media {path}")
            if path.suffix in (".jpg", ".png"):
                signature = b"\xff\xd8" if path.suffix == ".jpg" else b"\x89PNG\r\n\x1a\n"
                with path.open("rb") as image:
                    require(image.read(len(signature)) == signature, f"Invalid report image {path}")
        for path, revision in archives.items():
            if path.exists():
                review_archive.verify(path, revision)
            elif assets is not None and path in downloads:
                raise ValueError(f"Missing download {path.name}. Restore the original or run "
                                 "progress.py sources --departure before exporting.")
        if assets is not None:
            # The exporter rewrites the chapter index and status for offline use.
            assets.update((PAGES - {GALLERY}) | STATIC | downloads | media_files)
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
    scope = "Verified media" if recordings else "Verified sources and references"
    return (f"{scope} · {len(items)} items, {len(pictures) + len(images)} images, "
            f"{len(films)} movies, {len(data['updates'])} updates")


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
    files = set()
    print(check(data, recordings=True, assets=files))
    snapshot = {**data, "snapshot": True, "hasChapters": True}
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
            chapter_page = GALLERY.read_text(encoding="utf-8")
            chapter_page = chapter_page.replace("../../IMPORTING.md", "../../Progress.html#item-import")
            chapter_page = chapter_page.replace("../../README.md", "../../Progress.html#controls")
            chapter_page = chapter_page.replace("Save import guide ↗", "Terminal saves ↗")
            bundle.writestr(prefix + "Progress/Clips/Quest-Act-I.html", chapter_page)
            bundle.writestr(prefix + "Progress/status.js", text)
        total = len(files) + 2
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
    sources = commands.add_parser("sources", help="rebuild the remaster replay ZIP from local inputs")
    sources.add_argument("--departure", action="store_true",
                         help="also recover the original draft ZIP from local history")
    validate = commands.add_parser("check", help="validate source files, links and the timeline")
    validate.add_argument("--media", action="store_true",
                          help="also check local stills, available ZIPs and movie metadata")
    note = commands.add_parser("note", help="record evidence and an optional GitHub issue number")
    note.add_argument("item", choices=[x["id"] for x in data["items"]])
    note.add_argument("title")
    note.add_argument("detail")
    note.add_argument("--issue", type=int, help="link an existing GitHub issue by positive number")
    note.add_argument("--summary")
    note.add_argument("--evidence")
    note.add_argument("--next", help="what to look for when reviewing the featured evidence")
    note.add_argument("--cover", choices=data["covers"], help="feature this update and film at the top")
    args = parser.parse_args()
    if args.command == "sources":
        review_archive.restore(args.departure)
        return
    if args.command == "export":
        export(data)
        return
    if args.command == "check":
        print(check(data, args.media))
        return
    current = next(x for x in data["items"] if x["id"] == args.item)
    if args.issue is not None and args.issue <= 0:
        parser.error("--issue must be a positive integer")
    for field in ("issue", "summary", "evidence", "next"):
        if getattr(args, field) is not None:
            current[field] = getattr(args, field)
    if args.cover:
        data["focus"] = dict(id=args.item, title=args.title, media=args.cover,
                             body=args.detail, next=args.next or "", label="Latest change")
    publish(data, args.item, args.title, args.detail)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, BadZipFile, subprocess.CalledProcessError) as error:
        raise SystemExit(str(error)) from None
