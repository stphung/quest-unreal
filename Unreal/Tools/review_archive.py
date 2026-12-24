"""Validate the editable review inputs and optionally rebuild local download ZIPs."""
from __future__ import annotations

import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
REPLAY = ROOT / "Review/Remaster"
DRAFT = ROOT.parent / "Cinematics/Departure-06"
SOURCES = ROOT / "Progress/Sources"
KIT = SOURCES / "Quest-Remaster-01-04.zip"
FILM = "Quest-Departure-06"
REVISION = "8f16fc17c6015aa76ad4b990ed06b02dc936e64d"

# Keep the original member order, including the two title strips.
TAKES = {"Field": 96, "Pond": 160, "Sword": 1, "Wardrobe": 8, "Cast": 5,
         "Portraits": 48, "Crossguard": 35, "Giants": 38, "Scenes": 4, "Sockets": 8}
MEMBERS = ["README.md", "SwordTitle.png", "FieldTitle.png", *(f"Reforge{k}.json" for k in TAKES)]
RENDERER = """
    bough.hpp build.sh chapters.ffmeta check_export.py controls.hpp cut.hpp departure.sh
    engine.hpp film.mm flight_check.mm launch.hpp lift.hpp light.metal mix.sh render.sh
    score.sh ship.hpp stills.sh takeoff.sh test-flight.sh weave.hpp world.hpp
""".split()
RECORDINGS = {
    "music-12s-2f46d7a3aef0.wav": 2_304_044,
    "music-18s-409c9fca4676.wav": 3_456_044,
    "music-72s-9b34e0dffd93.wav": 13_824_044,
}


def inputs():
    """Run even on a fresh checkout without Git history, screenshots or movies."""
    files = {REPLAY / name for name in [*MEMBERS, "REVISION"]}
    files.update(DRAFT / name for name in ("README.md", "Review.html"))
    files.update(DRAFT / "source" / name for name in [*RENDERER, *RECORDINGS])
    for path in sorted(files):
        if not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Missing or empty review input {path}")
    for name, size in RECORDINGS.items():
        if (DRAFT / "source" / name).stat().st_size != size:
            raise ValueError(f"Check the original recording {name}")
    revision = (REPLAY / "REVISION").read_text(encoding="ascii").strip()
    guide = (REPLAY / "README.md").read_text(encoding="utf-8")
    if not re.fullmatch(r"[0-9a-f]{40}", revision) or revision not in guide:
        raise ValueError("Missing reviewed game revision in the replay guide")
    for name in ("SwordTitle.png", "FieldTitle.png"):
        if not (REPLAY / name).read_bytes().startswith(b"\x89PNG\r\n\x1a\n"):
            raise ValueError(f"Check the replay title strip {name}")
    for take, count in TAKES.items():
        rows = json.loads((REPLAY / f"Reforge{take}.json").read_text(encoding="utf-8"))
        if not isinstance(rows, dict) or len(rows) != count or not all(
                isinstance(row, dict) and row.get("hero") in ("Rowan", "Aster")
                and row.get("tickMs") == 100 for row in rows.values()):
            raise ValueError(f"Check the {take} recording")
    return files, revision


def verify(path, revision):
    """Read every member to check CRCs, including for previously published archives."""
    with ZipFile(path) as archive:
        if archive.comment != revision.encode() or archive.testzip() is not None:
            raise ValueError(f"Damaged or mismatched review archive {path}")
        if path.name == KIT.name:
            if sorted(archive.namelist()) != sorted(MEMBERS) or any(
                    archive.read(name) != (REPLAY / name).read_bytes() for name in MEMBERS):
                raise ValueError("The archived replay kit differs from the reviewed inputs")
        elif path.stem == FILM:
            required = ["README.md", "Review.html", "Ignition.jpg", *(f"shot{i}.jpg" for i in range(11))]
            required.extend(f"source/{name}" for name in [*RENDERER, *RECORDINGS])
            members = {i.filename: i.file_size for i in archive.infolist()}
            for name in required:
                if not members.get(f"Departure-06/{name}"):
                    raise ValueError(f"Missing archived draft input {name}")


def restore(departure=False):
    """Publish complete archives locally without replacing an existing download."""
    _, revision = inputs()
    SOURCES.mkdir(parents=True, exist_ok=True)
    targets = [(KIT, revision)]
    if departure:
        targets.append((SOURCES / f"{FILM}.zip", REVISION))
    for path, commit in targets:
        if not path.exists():
            with tempfile.TemporaryDirectory(dir=SOURCES) as temp:
                part = Path(temp) / path.name
                if path == KIT:
                    with ZipFile(part, "w") as archive:
                        archive.comment = commit.encode()
                        for name in MEMBERS:
                            entry = ZipInfo(name, (2026, 12, 23, 0, 0, 0))
                            entry.external_attr = 0o100644 << 16
                            archive.writestr(entry, (REPLAY / name).read_bytes(), ZIP_DEFLATED, 9)
                else:
                    # Only this explicit option needs history. The tagged draft includes
                    # older reference stills and notes missing from the current tree.
                    result = subprocess.run(
                        ["git", "archive", "--format=zip", "--prefix=Departure-06/", f"--output={part}", commit],
                        cwd=ROOT.parent, stderr=subprocess.PIPE, text=True,
                        env={**os.environ, "GIT_NO_LAZY_FETCH": "1", "GIT_ALLOW_PROTOCOL": ""},
                    )
                    if result.returncode:
                        raise ValueError(f"The original draft needs local revision {commit} "
                                         f"or the preserved {path.name}.\n{result.stderr.strip()}")
                verify(part, commit)
                os.link(part, path)
        else:
            verify(path, commit)
        print(f"Verified {path}")
