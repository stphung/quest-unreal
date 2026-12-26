"""Share finished art between the checkouts on this computer.

A recipe's key covers every input and tool that shaped its files, so two
checkouts with the same key need the same art. Files are cloned, which takes no
extra space on APFS until one changes. Only build_art.py writes here, and it
checks every file again on the way out. Delete the folder at any time.
"""
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile
from typing import NamedTuple

HOME = Path(os.environ.get("QUEST_ART_CACHE", "~/Library/Caches/QuestUnreal/Art")).expanduser()
CLONE = ["-c"] if sys.platform == "darwin" else []
KEEP = 4  # Versions of each recipe. A branch and main often differ.


class Stamp(NamedTuple):
    inode: int
    size: int
    mtime: int
    ctime: int


def stamp(path):
    """Identify a regular file without following a link or reading its contents."""
    try:
        info = path.lstat()
    except FileNotFoundError:
        return None
    if stat.S_ISLNK(info.st_mode):
        raise RuntimeError(f"Unexpected symlink at {path}. Preserve it outside the generated tree.")
    if not stat.S_ISREG(info.st_mode):
        raise RuntimeError(f"Expected a file at {path}")
    return Stamp(info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns)


def digest(file):
    h = sha256()
    with file.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def clone(pairs):
    """Copy files as APFS clones where the volume allows it."""
    folders = {}
    for source, target in pairs:
        folders.setdefault(target.parent, []).append(source)
    for folder, sources in folders.items():
        folder.mkdir(parents=True, exist_ok=True)
        if sys.platform == "win32":
            for source in sources:
                shutil.copyfile(source, folder / source.name)
            continue
        for i in range(0, len(sources), 200):
            subprocess.run(["/bin/cp", *CLONE, *sources[i:i + 200], folder], check=True)


def store(step, root, files):
    """Keep a finished recipe. A full disk or a race only costs the next build time."""
    entry = HOME / step.name / step.key
    if entry.exists():
        return
    try:
        entry.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=".new-", dir=entry.parent) as folder:
            made = Path(folder) / "entry"
            clone([(root / path, made / path) for path in step.outputs])
            (made / "files.json").write_text(json.dumps({p: info["sha256"] for p, info in files.items()}))
            made.rename(entry)
        kept = sorted((p for p in entry.parent.iterdir() if not p.name.startswith(".")),
                      key=lambda p: p.stat().st_mtime, reverse=True)
        for old in kept[KEEP:]:
            shutil.rmtree(old, ignore_errors=True)
    except (OSError, subprocess.CalledProcessError) as problem:
        print(f"Could not share {step.name}. {problem}", flush=True)


def restore(step, stage_path, paths=None):
    """Check only the requested outputs. Return their stamps and verified hashes, or a miss."""
    entry = HOME / step.name / step.key
    try:
        expected = json.loads((entry / "files.json").read_text())
    except (OSError, ValueError):
        return None
    if not isinstance(expected, dict) or set(expected) != {str(path) for path in step.outputs}:
        return None
    paths = step.outputs if paths is None else paths
    checked = {}
    try:
        clone([(entry / path, stage_path(path)) for path in paths])
        for path in paths:
            target = stage_path(path)
            before = stamp(target)
            checksum = digest(target)
            if checksum != expected[str(path)]:
                print(f"Rebuilding {step.name}. Its shared copy is damaged", flush=True)
                shutil.rmtree(entry, ignore_errors=True)
                break
            checked[path] = (before, checksum)
        else:
            os.utime(entry)
            return checked
    except (OSError, subprocess.CalledProcessError):
        pass
    for path in paths:
        stage_path(path).unlink(missing_ok=True)
    return None
