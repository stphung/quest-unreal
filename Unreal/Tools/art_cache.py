"""Share finished art between the checkouts on this computer.

A recipe's key covers every input and tool that shaped its files, so two
checkouts with the same key need the same art. Files are cloned, which takes no
extra space on APFS until one changes. The launcher uses the same storage helpers
with a separate home for finished binaries. Delete the folder at any time.
"""
from hashlib import sha256
import errno
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
from typing import NamedTuple

import host

HOME = host.setting("QUEST_ART_CACHE", host.CACHES / "QuestUnreal/Art")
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
    folders = {}
    for source, target in pairs:
        folders.setdefault(target.parent, []).append(source)
    for folder, sources in folders.items():
        folder.mkdir(parents=True, exist_ok=True)
        host.copy(sources, folder)


def claim(step, stack, *, home=None):
    """One producer per key. Keep the lock outside entries so eviction cannot unlink it."""
    path = (home or HOME) / ".locks" / step.name / step.key
    try:
        path.parent.mkdir(parents=True, exist_ok=True)
        stream = stack.enter_context(path.open("a+b"))
        try:
            host.lock(stream, wait=False)
        except OSError as exc:
            if exc.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                raise
            print(f"Waiting for another worktree · {step.name}", flush=True)
            host.lock(stream)
        return True
    except OSError as exc:
        print(f"Cannot coordinate {step.name} · {exc}. Building locally.", flush=True)
        return False


def reason(step, prior, paths, force):
    """Explain a local change, or compare a fresh checkout to the last shared version."""
    if force:
        return "forced"
    if prior and prior.get("key") == step.key:
        return f"missing or edited output · {min(paths)}"
    old = prior.get("inputs") if prior else None
    if not prior:
        folder = HOME / step.name
        try:
            if not folder.is_dir():
                return "no local or shared version"
            entries = (p for p in folder.iterdir() if not p.name.startswith("."))
            latest = max(entries, key=lambda p: p.stat().st_mtime_ns, default=None)
            if latest is None:
                return "no local or shared version"
            if latest.name == step.key:
                return "no local version"
            old = json.loads((latest / "inputs.json").read_text())
        except FileNotFoundError:
            return "no previous input record"
        except (OSError, ValueError):
            return "shared input record unavailable"
    if isinstance(old, dict):
        changed = sorted(k for k in old.keys() | step.inputs.keys() if old.get(k) != step.inputs.get(k))
        if changed:
            return "changed " + ", ".join(changed)
    return f"recipe changed · {step.key[:12]}"


def store(step, root, files, *, relative_to=Path(), home=None, refresh=False):
    """Keep a finished recipe. A full disk or a race only costs the next build time."""
    entry = (home or HOME) / step.name / step.key
    if entry.exists() and not refresh:
        return
    try:
        entry.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=".new-", dir=entry.parent) as folder:
            made = Path(folder) / "entry"
            clone([(root / path.relative_to(relative_to), made / path) for path in step.outputs])
            (made / "files.json").write_text(json.dumps({p: info["sha256"] for p, info in files.items()}))
            (made / "inputs.json").write_text(json.dumps(step.inputs, sort_keys=True))
            if getattr(step, "models", None):
                (made / "models.json").write_text(json.dumps({"models": step.models, "inputs": step.inputs}))
            # Only a builder holding the recipe claim refreshes a forced result.
            backup = Path(folder) / "previous"
            if refresh and entry.exists():
                entry.rename(backup)
            try:
                made.rename(entry)
            except OSError:
                if backup.exists() and not entry.exists():
                    backup.rename(entry)
                raise
        kept = sorted((p for p in entry.parent.iterdir() if not p.name.startswith(".")),
                      key=lambda p: p.stat().st_mtime, reverse=True)
        for old in kept[KEEP:]:
            shutil.rmtree(old, ignore_errors=True)
    except (OSError, subprocess.CalledProcessError) as problem:
        print(f"Could not share {step.name}. {problem}", flush=True)


def model_versions(step):
    """Offer possible bases for an empty checkout. The caller verifies each key and every reused file."""
    try:
        versions = list((HOME / step.name).glob("*/models.json"))
    except OSError:
        return
    for path in versions:
        try:
            data = json.loads(path.read_text())
        except (OSError, ValueError):
            continue
        if isinstance(data, dict):
            yield {**data, "key": path.parent.name}


def restore(step, stage_path, paths=None, *, home=None):
    """Check only the requested outputs. Return their stamps and verified hashes, or a miss."""
    entry = (home or HOME) / step.name / step.key
    try:
        expected = json.loads((entry / "files.json").read_text())
    except FileNotFoundError:
        if not entry.is_dir():
            return None
        expected = None
    except ValueError:
        expected = None
    except OSError as exc:
        print(f"Cannot read shared {step.name} · {exc}", flush=True)
        return None
    if not isinstance(expected, dict) or set(expected) != {str(path) for path in step.outputs}:
        print(f"Rebuilding {step.name} · missing or invalid shared file list", flush=True)
        shutil.rmtree(entry, ignore_errors=True)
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
    except (OSError, subprocess.CalledProcessError) as exc:
        print(f"Cannot restore shared {step.name} · {exc}", flush=True)
        if any(not (entry / path).is_file() for path in paths):
            shutil.rmtree(entry, ignore_errors=True)
    for path in paths:
        stage_path(path).unlink(missing_ok=True)
    return None
