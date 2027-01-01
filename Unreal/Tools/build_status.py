"""Prove that the last successful Mac build in this checkout is still current.

The fast path runs before importing the launcher, Cargo, UBT or the art planner.
Keep it standard-library only. A receipt never installs files or travels between
checkouts. Any difference hands the whole decision back to the usual build.
"""
from hashlib import sha256
import os
import stat
from struct import Struct
import sys

RECEIPT = "Saved/SourceBuild/launcher.stamp"
STAMP = Struct("<QQQqqI")
OPTIONS = ("PATH", "HOME", "BLENDER", "BUILD_COMMIT", "BUILD_DATE", "CC", "CXX", "CFLAGS", "CXXFLAGS",
           "LDFLAGS", "ARCHFLAGS", "DEVELOPER_DIR", "MACOSX_DEPLOYMENT_TARGET", "SDKROOT", "CPATH", "LIBRARY_PATH")
PREFIXES = ("QUEST_", "UE_", "UBT_", "UnrealBuildTool_", "RUST", "CARGO_", "SCCACHE_", "DOTNET_", "COMPlus_",
            "DYLD_", "PYTHON")


def fingerprint(paths):
    """Include directory changes (new files) and inode/ctime (replaced or backdated files)."""
    environment = sorted((k, v) for k, v in os.environ.items()
                         if k != "RUST_LOG" and (k in OPTIONS or k.startswith(PREFIXES)))
    context = (os.getcwd(), os.uname(), os.path.realpath(sys.executable), sys.version, environment)
    digest = sha256(os.fsencode(repr(context)))
    digest.update(paths)
    pack, update = STAMP.pack, digest.update
    for path in paths.split(b"\0"):
        try:
            info = os.lstat(path)
        except FileNotFoundError:
            # An absent compiler override or optional config must stay absent.
            update(b"-")
            continue
        update(pack(info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns, info.st_mode))
        if stat.S_ISLNK(info.st_mode):
            # Tool selectors such as rustup can be links. Local products cannot.
            info = os.stat(path)
            update(pack(info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns, info.st_mode))
    return digest.digest()


def current():
    """Called from the Unreal directory. A partial, redirected or stale receipt is a miss."""
    try:
        if os.path.realpath(RECEIPT) != os.path.abspath(RECEIPT) or not stat.S_ISREG(os.lstat(RECEIPT).st_mode):
            return False
        with open(RECEIPT, "rb") as stream:
            expected, paths = stream.read(32), stream.read(4 * 1024 * 1024)
            return (bool(paths) and not stream.read(1) and fingerprint(paths) == expected
                    and os.path.samestat(os.fstat(stream.fileno()), os.lstat(RECEIPT)))
    except (OSError, ValueError, AttributeError):
        return False


def tree(path):
    if path.is_symlink():
        raise ValueError(f"Linked build input {path}")
    yield path
    if path.is_dir():
        for child in path.iterdir():
            if child.name != "__pycache__":
                yield from tree(child)
    elif not path.is_file():
        raise ValueError(f"Missing build input {path}")


def inputs(root):
    import binary_cache
    import host
    from pathlib import Path

    project = (*binary_cache.editor_sources(root), "Tools", "Motion", "Content/Python", "Content/Slate", "play.sh")
    for path in (*map(Path, project), *(Path("..") / p for p in binary_cache.RUST_SOURCES)):
        if path.resolve() != Path(os.path.abspath(path)):
            raise ValueError(f"Linked build input {path}")
        yield from tree(path)
    yield Path("Plugins")
    for name in ("rust-toolchain", "rust-toolchain.toml", "Cargo.toml", "Cargo.lock"):
        yield Path(name)
        yield Path("..") / name
    yield from binary_cache.cargo_configs(root)
    yield from host.mac_build_tools(root)


def begin(root):
    """Only the ordinary library and installed default toolchains can qualify."""
    import binary_cache
    import gameplay_audio
    import host
    from pathlib import Path

    if not host.MAC or os.getenv("QUEST_BINARY_CACHE") == "0" or os.getenv("QUEST_AUDIO_WAVES"):
        return None
    try:
        if not all(binary_cache.eligible(root, name) for name in ("Bridge", "QuestEditor")):
            return None
        # Keep normal audio verification and installation for configured libraries.
        audio = (Path("Saved/Audio/ActOne.json"), Path("Content") / gameplay_audio.PRODUCTION,
                 Path.home() / "Music/Quest-M24-Playable/Waves")
        absent = (*audio, Path("Platforms"), Path("Restricted"))
        if any(path.exists() or path.is_symlink() for path in absent):
            return None
        paths = b"\0".join(dict.fromkeys(map(os.fsencode, (*inputs(root), *absent))))
        return paths, fingerprint(paths)
    except binary_cache.UNAVAILABLE:
        return None


def outputs(root, manifest):
    import binary_cache
    import build_art
    import host
    from pathlib import Path

    if not manifest:
        raise ValueError("No installed art manifest")
    yield build_art.MANIFEST.relative_to(root)
    for entry in manifest.values():
        for name in entry["files"]:
            path = Path(name)
            if path.is_absolute() or ".." in path.parts:
                raise ValueError("Invalid output")
            yield path
    yield from binary_cache.editor_outputs(root)
    yield (binary_cache.destination(root, "Bridge") / host.LIBRARY).relative_to(root)


def remember(root, before):
    """Publish only after all targets succeeded and the inputs stayed put."""
    import binary_cache
    import build_art
    import host
    from pathlib import Path
    import tempfile

    receipt = Path(RECEIPT)
    try:
        if (before is None or receipt.resolve() != root / receipt or (receipt.parent / "build.lock").is_symlink()
                or not binary_cache.eligible(root, "QuestEditor")):
            return
        with (receipt.parent / "build.lock").open("a") as guard:
            host.lock(guard)
            source, previous = before
            binary_cache.editor_sources(root)  # Reject new, unrecognized plugin inputs.
            manifest = build_art.load_manifest()
            products = list(outputs(root, manifest))
            folders = {p.parent for p in products}
            if any(p.resolve() != root / p for p in folders):
                return
            # Compiling creates these directories. Watch later changes, including
            # the addition of a new plugin config or removal of shared art.
            extra = [*host.mac_build_configs(root), binary_cache.METALFX, Path("Intermediate/Build") / host.PLATFORM,
                     binary_cache.METALFX / "Intermediate/Build" / host.PLATFORM]
            for name in ("Bridge", "QuestEditor"):
                extra.append(binary_cache.destination(root, name) / binary_cache.RECEIPT)
            for name, step in manifest.items():
                extra.append(build_art.art_cache.HOME / name / step["key"] / "files.json")
            paths = b"\0".join([source, *map(os.fsencode, products), *map(os.fsencode, folders - {receipt.parent}),
                               *map(os.fsencode, extra)])
            result = fingerprint(paths)
            if previous != fingerprint(source) or any(not stat.S_ISREG(p.lstat().st_mode) for p in products):
                return
            with tempfile.TemporaryDirectory(dir=receipt.parent) as temp:
                draft = Path(temp) / receipt.name
                draft.write_bytes(result + paths)
                draft.replace(receipt)
    except binary_cache.UNAVAILABLE:
        return


if __name__ == "__main__":
    # Only play.sh --build enters here. Use normal Python startup on a miss.
    if sys.argv[1:] != ["--build"]:
        raise SystemExit("Use ./Unreal/play.sh --build")
    launch = os.getcwd()
    os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    if current():
        print("Build up to date · verified local Rust, QuestEditor and art.")
    else:
        script = os.path.abspath("Tools/play.py")
        os.chdir(launch)
        os.execv(sys.executable, [sys.executable, "-B", script, *sys.argv[1:]])
