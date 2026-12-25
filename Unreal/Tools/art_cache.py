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
import subprocess
import sys
import tempfile

HOME = Path(os.environ.get("QUEST_ART_CACHE", "~/Library/Caches/QuestUnreal/Art")).expanduser()
CLONE = ["-c"] if sys.platform == "darwin" else []
KEEP = 4  # Versions of each recipe. A branch and main often differ.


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
        target.parent.mkdir(parents=True, exist_ok=True)
        folders.setdefault(target.parent, []).append(source)
    for folder, sources in folders.items():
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


def restore(step, stage_path):
    """Copy a recipe into the stage. Say whether every file arrived intact."""
    entry = HOME / step.name / step.key
    try:
        expected = json.loads((entry / "files.json").read_text())
        if set(expected) != {str(path) for path in step.outputs}:
            return False
        clone([(entry / path, stage_path(path)) for path in step.outputs])
        if any(digest(stage_path(path)) != expected[str(path)] for path in step.outputs):
            print(f"Rebuilding {step.name}. Its shared copy is damaged", flush=True)
            shutil.rmtree(entry, ignore_errors=True)
            for path in step.outputs:
                stage_path(path).unlink(missing_ok=True)
            return False
        os.utime(entry)
        return True
    except (OSError, ValueError, subprocess.CalledProcessError):
        for path in step.outputs:
            stage_path(path).unlink(missing_ok=True)
        return False
