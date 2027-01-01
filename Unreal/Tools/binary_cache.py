"""Reuse linked launcher outputs in a fresh Mac checkout. Never transplant build state."""
from contextlib import ExitStack
from hashlib import sha256
import json
import os
from pathlib import Path
import platform
import subprocess
import tempfile
from typing import NamedTuple
import xml.etree.ElementTree as xml

import art_cache
import bridge
import host

RECEIPT = ".quest-binary.json"
EDITOR_DIR = Path("Binaries") / host.PLATFORM
METALFX = Path("Plugins/QuestMetalFX")
EDITOR_SOURCES = ("Source", "Config", "Build", "Quest.uproject")
RUST_SOURCES = ("rust-toolchain.toml", "QuestCore/src", "QuestCore/Cargo.toml", "Unreal/Bridge/src",
                "Unreal/Bridge/Presentation", "Unreal/Bridge/build.rs", "Unreal/Bridge/Cargo.lock",
                "Unreal/Bridge/Cargo.toml", "Unreal/Bridge/frame.contract", "Unreal/Bridge/upstream.lock")
UNAVAILABLE = (KeyError, TypeError, OSError, ValueError, RuntimeError, subprocess.SubprocessError, xml.ParseError)


class Recipe(NamedTuple):
    name: str
    key: str
    outputs: tuple
    inputs: dict

    @property
    def folders(self):
        return list(dict.fromkeys(path.parent for path in self.outputs))


def editor_sources(root):
    """Only the known single-module plugin has a reviewed set of editor products."""
    plugins = root / "Plugins"
    if plugins.is_symlink():
        raise ValueError("Linked plugin folder")
    if not plugins.exists():
        return EDITOR_SOURCES
    folder = root / METALFX
    if set(plugins.iterdir()) != {folder} or folder.is_symlink():
        raise ValueError("Unrecognized project plugins")
    names = {"Source", "Shaders", "QuestMetalFX.uplugin"}
    if {p.name for p in folder.iterdir()} - {"Binaries", "Intermediate"} != names:
        raise ValueError("Unrecognized MetalFX inputs")
    return (*EDITOR_SOURCES, *(METALFX / name for name in sorted(names)))


def editor_outputs(root):
    files = tuple(EDITOR_DIR / file for file in host.EDITOR_FILES)
    if (root / METALFX).exists():
        files += tuple(METALFX / EDITOR_DIR / file for file in host.METALFX_FILES)
    return files


def sources(root, paths):
    """Read checkout files, including untracked edits. Never follow a linked subtree."""
    def visit(path):
        if path.is_symlink():
            raise ValueError(f"Linked input {path}")
        if path.is_dir():
            for child in sorted(path.iterdir()):
                yield from visit(child)
        else:
            art_cache.stamp(path)
            yield str(path.relative_to(root)), art_cache.digest(path)

    files = {}
    for relative in paths:
        path = root / relative
        if path.resolve() != path:
            raise ValueError(f"Linked input {path}")
        files.update(visit(path))
    return files


def recipe(root, name):
    inputs = {"target": name, "machine": platform.machine(), "tools": host.mac_toolchain(),
              "driver": sources(root, ["Tools/host.py", "Tools/play.py", "Tools/bridge.py", "Tools/binary_cache.py"])}
    if name == "QuestEditor":
        engine = host.ENGINE
        modules = engine / "Binaries" / host.PLATFORM / host.EDITOR_FILES[1]
        # The installed engine and the module's loader-relative search paths must both match.
        inputs.update(engine=str(engine), relative=os.path.relpath(engine, root / "Binaries" / host.PLATFORM),
                      build=json.loads(modules.read_text())["BuildId"],
                      version=art_cache.digest(engine / "Build/Build.version"),
                      ubt=art_cache.digest(engine / "Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll"),
                      source=sources(root, editor_sources(root)))
        outputs = editor_outputs(root)
    else:
        inputs.update(rust=subprocess.check_output(["rustc", "-vV"], cwd=root, text=True, timeout=10),
                      cargo=subprocess.check_output(["cargo", "-V"], cwd=root, text=True, timeout=10),
                      commit=os.getenv("BUILD_COMMIT"), date=os.getenv("BUILD_DATE"),
                      source=sources(root.parent, RUST_SOURCES))
        outputs = (Path(host.LIBRARY),)
    return Recipe(name, sha256(json.dumps(inputs, sort_keys=True).encode()).hexdigest(), outputs, inputs)


def cargo_configs(root):
    for folder in (root, *root.parents, Path.home()):
        for config in ("config", "config.toml"):
            yield folder / ".cargo" / config


def eligible(root, name):
    if any(key in os.environ for key in ("DEVELOPER_DIR", "MACOSX_DEPLOYMENT_TARGET", "CC", "CXX", "CFLAGS",
                                         "CXXFLAGS", "LDFLAGS", "ARCHFLAGS")):
        return False
    if name == "QuestEditor":
        return (os.getenv("QUEST_UBA_CACHE") != "0" and (host.ENGINE / "Build/InstalledBuild.txt").is_file()
                and not any(key.startswith(("UBT_", "UE_BUILD_", "UnrealBuildTool_")) for key in os.environ)
                and all(not cfg.exists() or len(xml.parse(cfg).getroot()) == 0 for cfg in host.mac_build_configs(root)))
    if os.getenv("QUEST_RUST_CACHE") == "0" or any(
            k != "RUST_LOG" and k.startswith(("CARGO_", "RUST", "SCCACHE_")) for k in os.environ):
        return False
    return not any(config.exists() for config in cargo_configs(root))


def destination(root, name):
    if name == "QuestEditor":
        return root / EDITOR_DIR
    return root / "Bridge/target" / ("playtest" if name == "Playtest" else "") / "release"


def validate(step, folder):
    if step.name != "QuestEditor":
        symbols = subprocess.check_output(["nm", "-gU", folder / host.LIBRARY], text=True, timeout=10)
        return "_quest_contract" in symbols and ("_" + bridge.PLAYTEST_MARK in symbols) == (step.name == "Playtest")
    target = EDITOR_DIR / host.EDITOR_FILES[-1]
    product = json.loads((folder / target).read_text())
    for directory in step.folders:
        key = "Quest" if directory == EDITOR_DIR else METALFX.name
        library, modules, classes = (host.EDITOR_FILES[:3] if key == "Quest" else host.METALFX_FILES)
        manifest, types = (json.loads((folder / directory / path).read_text()) for path in (modules, classes))
        if (manifest["BuildId"] != step.inputs["build"] or types["BuildId"] != step.inputs["build"]
                or manifest["Modules"] != {key: str(library)} or set(types["Modules"]) != {key}):
            return False
    products = {item["Path"] for item in product["BuildProducts"] if str(item["Path"]).startswith("$(ProjectDir)/")}
    return (products == {"$(ProjectDir)/" + p.as_posix() for p in step.outputs if p != target}
            and product["Version"]["BuildId"] == step.inputs["build"]
            and product["TargetName"] == step.name and product["Platform"] == host.PLATFORM
            and product["Configuration"] == "Development" and product["Architecture"] == step.inputs["machine"]
            and product["Project"] == "../../Quest.uproject")


def checksums(step, folder):
    for path in step.outputs:
        if not art_cache.stamp(folder / path):
            raise ValueError(f"Missing {path}")
    return {str(path): art_cache.digest(folder / path) for path in step.outputs}


def install(step, stage, base):
    """Move complete directories into place, publishing the main receipt last."""
    moved = []
    try:
        for directory in reversed(step.folders):
            src, dest = stage / directory, base / directory
            dest.parent.mkdir(parents=True, exist_ok=True)
            if dest.resolve() != dest:
                raise ValueError(f"Linked output {dest}")
            identity = src.stat()
            src.rename(dest)
            moved.append((dest, src, identity))
    except (OSError, ValueError):
        for dest, src, identity in reversed(moved):
            # Do not move a competing writer's replacement or added files.
            if os.path.samestat(identity, dest.lstat()) and identity.st_mtime_ns == dest.lstat().st_mtime_ns:
                dest.rename(src)
        raise


def restore(step, base, home):
    entry = home / step.name / step.key
    if not entry.is_dir():
        return False
    for path in (*step.outputs, Path("files.json"), Path("inputs.json")):
        if (entry / path).resolve() != entry / path:
            raise ValueError("Linked cache entry")
        art_cache.stamp(entry / path)
    if json.loads((entry / "inputs.json").read_text()) != step.inputs:
        raise ValueError("Mismatched binary inputs")
    parent = (base / step.folders[0]).parent
    parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=parent) as temp:
        stage = Path(temp) / "outputs"
        checked = art_cache.restore(step, lambda path: stage / path, home=home)
        if not checked or not validate(step, stage):
            return False
        files = {str(path): checksum for path, (_, checksum) in checked.items()}
        (stage / step.folders[0] / RECEIPT).write_text(json.dumps({"key": step.key, "files": files}))
        install(step, stage, base)
        return True


def empty(folder):
    return not folder.exists() or not any(folder.iterdir())


def prepare(root, name, folder, home, locks):
    """Return a hit or, for an empty destination only, the recipe a successful build may publish."""
    # Playing creates Intermediate/Build/XmlConfigCache.bin even without compiling.
    if name == "QuestEditor" and any((p / "Intermediate/Build" / host.PLATFORM).exists()
                                     for p in (root, root / METALFX)):
        return False, None
    receipt = folder / RECEIPT
    fresh = empty(folder)
    if not fresh and not receipt.is_file():
        return False, None
    if folder.resolve() != folder or not eligible(root, name):
        return False, None

    step = recipe(root, name)
    base = root if name == "QuestEditor" else folder
    folders = [base / directory for directory in step.folders]
    if any(path.resolve() != path for path in folders):
        return False, None
    if not fresh:
        art_cache.stamp(receipt)
        if json.loads(receipt.read_text()) == {"key": step.key, "files": checksums(step, base)}:
            print(f"Verified local {name}", flush=True)
            return True, None
        receipt.unlink()
        return False, None

    home.mkdir(mode=0o700, parents=True, exist_ok=True)
    if home.is_symlink() or home.stat().st_uid != os.getuid() or home.stat().st_mode & 0o022:
        raise ValueError(f"Expected a private cache at {home}")
    if (home / name).is_symlink() or (home / name / step.key).is_symlink():
        raise ValueError("Linked cache entry")
    art_cache.claim(step, locks, home=home)
    # A different worktree may have built this while we waited for the lock.
    if not all(map(empty, folders)) or recipe(root, name).key != step.key:
        return False, None
    if restore(step, base, home):
        print(f"Restored {name} from this computer", flush=True)
        return True, None
    return False, step


def build(root, name, compile_local):
    """Run the compiler exactly once on a miss. Cache failures must never mask compiler errors."""
    if not host.MAC or os.getenv("QUEST_BINARY_CACHE") == "0":
        return compile_local()[0]
    folder = destination(root, name)
    home = host.compiler_cache() / "Binaries"
    with ExitStack() as locks:
        try:
            hit, step = prepare(root, name, folder, home, locks)
            if hit:
                return 0
        except UNAVAILABLE as error:
            print(f"Building {name} locally · {error}", flush=True)
            step = None

        status, shareable = compile_local()
        if step and status == 0 and shareable:
            try:
                base = root if name == "QuestEditor" else folder
                if eligible(root, name) and recipe(root, name).key == step.key and validate(step, base):
                    files = {path: {"sha256": value} for path, value in checksums(step, base).items()}
                    art_cache.store(step, base, files, home=home)
            except UNAVAILABLE as error:
                print(f"Could not share {name} · {error}", flush=True)
        return status
