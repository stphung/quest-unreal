"""Build the game's generated art locally, after compiling QuestEditor.

Blender and Unreal work in an isolated staging project. Only a validated
result replaces an existing cache. Never load a save or write in Art/Sculpt.
"""
from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

import art_cache
import build_figures as figures

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
CACHE = ROOT / "Saved/SourceBuild"
ART = Path("Saved/SourceBuild/Art")
MANIFEST = CACHE / "manifest.json"
SURFACES = ("M_Meadow", "M_Verge", "M_Defeat", "M_Contact", "M_Haze", "M_Boughs", "M_Vision", "M_Trail", "M_Smoke", "M_Flame",
            "T_Fieldwork", "T_Sunbreak", "T_Armory")
PAINT = {"paint_tile.cpp": "Fieldwork.tga", "sunbreak.cpp": "Sunbreak.tga"}
MATERIALS = ("material.py", "import_surfaces.py", "daylight.py", "vision.py", "import_armory.py",
             "coating.ush", "breeze.ush", "light.ush", "vision.ush", "trail.ush", "stir.ush", "smoke.ush", "flame.ush")
ARMORY = ("Traveler.cpp", "Tailor.cpp", "MeadowMesh.h", "Physique.h", "Armory.h", "Bestiary.h", "Meadow.cpp")
BLENDER = Path(os.environ.get("BLENDER", "/Applications/Blender.app/Contents/MacOS/Blender")).expanduser()
ENGINE = Path(os.environ.get("UE_ROOT", "/Users/Shared/Epic Games/UE_5.9")).expanduser() / "Engine"
EDITOR = ENGINE / "Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
COMPILER = os.environ.get("CXX", "c++")
FORMAT = 1


def digest(file):
    h = sha256()
    with file.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def fingerprint(paths, *dependencies):
    h = sha256()
    for path in sorted(paths):
        h.update(path.relative_to(ROOT).as_posix().encode() + b"\0")
        h.update(digest(path).encode())
    for token in dependencies:
        h.update(b"\0" + token.encode())
    return h.hexdigest()


def packages(name):
    folder = Path("Content/Legends" if name == "StormLeviathan" else "Content/Figures")
    return (folder / (name + ".uasset"), folder / (name + "_Skeleton.uasset"))


@dataclass(frozen=True)
class Recipe:
    name: str
    key: str
    outputs: tuple[Path, ...]


def recipes(blender, engine, compiler):
    """Keep source dependencies separate so an armor change cannot trigger 280 monsters."""
    common = [TOOLS / "build_art.py"]
    for group in figures.GROUPS:
        source = [*common, TOOLS / "build_figures.py", *figures.sources(TOOLS, group)]
        key = fingerprint(source, blender)
        models = sorted(figures.names(TOOLS, group))
        files = (group + ".blend", *(name + ".fbx" for name in models))
        yield Recipe(group, key, tuple(ART / "Sculpt" / p for p in files))
        import_key = fingerprint([TOOLS / "import_sculpts.py", TOOLS / "import_generated.py",
                                  ROOT / "Quest.uproject", ROOT / "Config/DefaultEngine.ini"], key, engine)
        yield Recipe("Import " + group, import_key,
                     tuple(path for model in models for path in packages(model)))
    paint = fingerprint([*common, *(TOOLS / p for p in PAINT)], compiler)
    yield Recipe("Paint", paint, tuple(ART / "Surfaces" / p for p in PAINT.values()))
    gear = fingerprint([*common, TOOLS / "equipment_atlas.py",
                        *(ROOT / "Source/Quest" / p for p in ARMORY)], engine, blender)
    yield Recipe("Armory", gear, (ART / "Surfaces/Armory.png",))
    mat = fingerprint([*(TOOLS / p for p in MATERIALS), TOOLS / "import_generated.py",
                       ROOT / "Quest.uproject", ROOT / "Config/DefaultEngine.ini"], paint, gear, engine)
    yield Recipe("Materials", mat, tuple(Path("Content") / (p + ".uasset") for p in SURFACES))


def tools():
    # Use tool identities, never paths or absolute build timestamps, for cache validity.
    if not BLENDER.is_file() or not EDITOR.is_file():
        raise RuntimeError("Install Blender and Unreal Engine, or set BLENDER and UE_ROOT. "
                           "See Unreal/README.md for the supported versions.")
    def version(executable):
        return subprocess.check_output([executable, "--version"], text=True,
                                       stderr=subprocess.DEVNULL).splitlines()[0]
    return (version(BLENDER), digest(ENGINE / "Build/Build.version"), version(COMPILER))


def inspect(path, saved, *, full=False):
    """Return current, absent or edited. Hash on metadata changes, or always for --verify."""
    if path.is_symlink():
        raise RuntimeError(f"Unexpected symlink at {path}. Preserve it outside the generated tree.")
    if not path.exists():
        return "absent"
    if not path.is_file():
        raise RuntimeError(f"Expected a file at {path}")
    stat = path.stat()
    if saved and ((not full and stat.st_size == saved["size"] and stat.st_mtime_ns == saved["mtime"])
                  or digest(path) == saved["sha256"]):
        return "current"
    return "edited"


def inventory(file):
    if not file.is_file() or file.is_symlink() or file.stat().st_size < 256:
        raise RuntimeError(f"Missing or truncated build output {file}")
    if file.suffix == ".uasset":
        with file.open("rb") as stream:
            if stream.read(4) != bytes.fromhex("c1832a9e"):
                raise RuntimeError(f"Unreal did not save a valid package at {file}")
    stat = file.stat()
    return dict(size=stat.st_size, mtime=stat.st_mtime_ns, sha256=digest(file))


def snapshot(steps):
    """Detect even a second edit to an already dirty file while the build runs."""
    result = {}
    for step in steps:
        for path in step.outputs:
            try:
                info = (ROOT / path).lstat()
            except FileNotFoundError:
                continue
            result[path] = (info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns)
    return result


def plan(steps, previous, *, force=False, full=False):
    dirty, preserve = {}, set()
    for step in steps:
        prior = previous.get(step.name, {})
        rebuild = force or prior.get("key") != step.key
        for path in step.outputs:
            target = ROOT / path
            if target.resolve() != target:
                raise RuntimeError(f"Refusing a redirected output at {target}")
            state = inspect(target, prior.get("files", {}).get(str(path)), full=full)
            if state == "edited":
                preserve.add(path)
            if state != "current" or rebuild:
                dirty.setdefault(step.name, set()).add(path)
    return dirty, preserve


def editor(stage, log, *args):
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    command = [EDITOR, stage / "Quest.uproject", *args, "-nullrhi", "-unattended",
               "-NoSplash", "-NoSound", "-NoP4", "-stdout", "-FullStdOutLogOutput"]
    with log.open("w") as out:
        result = subprocess.run(command, cwd=stage, env=env, stdout=out, stderr=subprocess.STDOUT)
    if result.returncode:
        tail = log.read_text(errors="replace").splitlines()
        errors = [line for line in tail if "Error:" in line or "Fatal error" in line]
        raise RuntimeError(f"Unreal exited with {result.returncode}. See {log}\n" +
                           "\n".join((errors or tail)[-8:]))


def importers(models):
    """Editors to import with. Each needs about 3 GB, and half a minute to start and stop."""
    memory = os.sysconf("SC_PAGE_SIZE") * os.sysconf("SC_PHYS_PAGES") / 2 ** 30
    return max(1, min(6, int(memory // 4), figures.jobs(), models // 30))


def staging_project(stage):
    # Only the freshly compiled module and config are needed to run the editor tools.
    shutil.copy2(ROOT / "Quest.uproject", stage)
    shutil.copytree(ROOT / "Binaries/Mac", stage / "Binaries/Mac")
    shutil.copytree(ROOT / "Config", stage / "Config")
    shutil.copytree(ROOT / "Content/Slate", stage / "Content/Slate")
    (stage / "Tools").mkdir()
    for name in (*MATERIALS, "import_sculpts.py", "import_generated.py"):
        shutil.copy2(TOOLS / name, stage / "Tools")


def generate(stage, dirty):
    art = stage / "Art"
    surfaces = art / "Surfaces"
    surfaces.mkdir(parents=True, exist_ok=True)
    sculpts = art / "Sculpt"
    sculpts.mkdir(exist_ok=True)

    def sculpt(group):
        print(f"Generating {group} in Blender…", flush=True)
        output = stage / "Figures" / group
        figures.build(TOOLS, output, BLENDER, group, log=CACHE / (group + ".log"))
        for path in output.iterdir():
            path.rename(sculpts / path.name)

    def paint():
        print("Painting the terrain and sunlight maps…", flush=True)
        for cpp, image in PAINT.items():
            exe = stage / Path(cpp).stem
            subprocess.run([COMPILER, "-std=c++17", "-O2", "-ffp-contract=off",
                            TOOLS / cpp, "-o", exe], check=True)
            subprocess.run([exe, surfaces / image], check=True)

    def armory():
        print("Exporting equipped items and rendering inventory portraits…", flush=True)
        editor(stage, CACHE / "armory.log", "-game", "-QuestArmory")
        with (CACHE / "portraits.log").open("w") as log:
            subprocess.run([BLENDER, "--background", "--factory-startup", "--disable-autoexec",
                            "--python-exit-code", "1", "--python", TOOLS / "equipment_atlas.py",
                            "--", stage / "Saved/Armory", surfaces / "Armory.png"],
                           check=True, stdout=log, stderr=subprocess.STDOUT)

    # None of these reads what another one makes.
    work = [lambda group=group: sculpt(group) for group in figures.GROUPS if group in dirty]
    work += [make for name, make in (("Paint", paint), ("Armory", armory)) if name in dirty]
    together(work)


def together(work):
    """Run every job at once, then raise the first failure."""
    if work:
        with ThreadPoolExecutor(len(work)) as pool:
            for job in [pool.submit(make) for make in work]:
                job.result()


def import_assets(stage, dirty):
    """Populate clean import projects only with source inputs needed for this pass."""
    selected = set()
    for group in figures.GROUPS:
        for path in dirty.get("Import " + group, ()):
            selected.add(path.stem.removesuffix("_Skeleton"))
    surfaces = "Materials" in dirty
    if surfaces:
        for name in (*PAINT.values(), "Armory.png"):
            source = ART / "Surfaces" / name
            dest = staged(stage, source)
            if not dest.exists():
                shutil.copyfile(ROOT / source, dest)
    if not (selected or surfaces):
        return
    print(f"Importing {len(selected)} models" + (" and rebuilding materials" if surfaces else "") +
          " in a clean Unreal project…", flush=True)
    models, count = sorted(selected), importers(len(selected))

    def run(part):
        # Two editors cannot share a project. The first one uses the stage.
        project = stage / f"Import-{part}" if part else stage
        if part:
            project.mkdir()
            staging_project(project)
        chosen = models[part::count]
        for name in chosen:
            fbx = ART / "Sculpt" / (name + ".fbx")
            target = staged(project, fbx)
            if not target.exists():
                made = staged(stage, fbx)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(made if made.exists() else ROOT / fbx, target)
        (project / "Tools/request.json").write_text(json.dumps(
            {"models": chosen, "surfaces": surfaces and not part}))
        log = CACHE / (f"import-{part}.log" if part else "import.log")
        # The Mac launcher quotes arguments containing spaces. Passing literal
        # quote characters too makes Unreal parse an empty -script value.
        editor(project, log, "-run=pythonscript", "-script=" + str(project / "Tools/import_generated.py"))
        if not (project / "Tools/complete").is_file():
            raise RuntimeError(f"Unreal did not finish the import. See {log}")
        if part:
            for path in (path for name in chosen for path in packages(name)):
                target = staged(stage, path)
                target.parent.mkdir(parents=True, exist_ok=True)
                staged(project, path).replace(target)

    together([lambda part=part: run(part) for part in range(count)])


def staged(stage, path):
    if path.is_relative_to(ART):
        return stage / "Art" / path.relative_to(ART)
    return stage / path


def publish(stage, steps, dirty, previous, preserve):
    """Validate first. Keep unknown artwork and roll back a failed installation."""
    state = {}
    changes = []
    for step in steps:
        if step.name not in dirty:
            state[step.name] = previous[step.name]
            continue
        files = {}
        for path in step.outputs:
            # Imports save a skeleton and mesh as one unit. Both must be valid.
            src = staged(stage, path)
            if step.name.startswith("Import ") and not src.exists():
                name = path.stem.removesuffix("_Skeleton")
                if set(packages(name)).isdisjoint(dirty[step.name]):
                    files[str(path)] = previous[step.name]["files"][str(path)]
                    continue
            files[str(path)] = inventory(src)
            changes.append((src, path))
        state[step.name] = {"key": step.key, "files": files}
    # A changed recipe can rewrite a file that appeared current on the warm
    # path. Check its bytes before letting any prior copy become disposable.
    known = {name: info for step in previous.values() for name, info in step["files"].items()}
    preserve = set(preserve)
    for _, path in changes:
        if inspect(ROOT / path, known.get(str(path)), full=True) == "edited":
            preserve.add(path)
    new = stage / "manifest.json"
    new.write_text(json.dumps({"format": FORMAT, "steps": state}, indent=2, sort_keys=True) + "\n")
    kept = ROOT / "Art/Preserved" / stage.name
    # Staging is on the same volume as the target. Leaving files previously
    # edited by hand in Preserved also protects upgrades from older checkouts.
    if preserve and (kept.resolve() != kept or kept.exists()):
        raise RuntimeError(f"Choose a safe location for previous files at {kept}")
    backups = []
    installed = []
    try:
        for src, path in changes:
            dest = ROOT / path
            dest.parent.mkdir(parents=True, exist_ok=True)
            if dest.exists():
                old = (kept if path in preserve else stage / "previous") / path
                old.parent.mkdir(parents=True, exist_ok=True)
                dest.rename(old)
                backups.append((dest, old))
            src.replace(dest)
            installed.append(dest)
        new.replace(MANIFEST)
    except BaseException:
        for path in reversed(installed):
            path.unlink(missing_ok=True)
        for dest, old in reversed(backups):
            old.replace(dest)
        raise
    kept_count = sum(path in preserve for _, path in changes)
    if kept_count:
        print(f"Kept {kept_count} previous or edited files in {kept}", flush=True)


def load_manifest():
    if not MANIFEST.is_file():
        return {}
    try:
        data = json.loads(MANIFEST.read_text())
    except (ValueError, OSError) as exc:
        raise RuntimeError(f"Invalid cache metadata. Move {MANIFEST} aside to rebuild safely.") from exc
    if not isinstance(data, dict):
        raise RuntimeError(f"Invalid cache metadata. Move {MANIFEST} aside to rebuild safely.")
    if data.get("format") != FORMAT:
        return {}
    steps = data.get("steps")
    if not isinstance(steps, dict) or any(
            not isinstance(step, dict) or not isinstance(step.get("files"), dict)
            or not isinstance(step.get("key"), str) or any(
                not isinstance(meta, dict) or not {"sha256", "mtime", "size"} <= meta.keys()
                for meta in step["files"].values())
            for step in steps.values()):
        raise RuntimeError(f"Incomplete cache metadata. Move {MANIFEST} aside to rebuild safely.")
    return steps


def build(*, verify=False, force=False):
    steps = list(recipes(*tools()))
    previous = load_manifest()
    baseline = snapshot(steps)
    dirty, preserve = plan(steps, previous, force=force, full=verify or force)
    if not dirty:
        print(f"Art {'verified' if verify else 'up to date'} · {len(figures.names(TOOLS))} meshes, "
              f"{len(SURFACES)} materials and textures.")
        for step in steps:
            art_cache.store(step, ROOT, previous[step.name]["files"])
        return
    print("Art to build · " + ", ".join(dirty), flush=True)
    if verify:
        raise RuntimeError("Use ./Unreal/play.sh --build to update missing or stale files")
    start = time.monotonic()
    with tempfile.TemporaryDirectory(prefix="Build-", dir=CACHE) as tmp:
        stage = Path(tmp)
        staging_project(stage)
        wanted = [step for step in steps if step.name in dirty]
        with ThreadPoolExecutor(len(wanted)) as pool:
            found = list(pool.map(lambda step: not force and art_cache.restore(
                step, lambda path: staged(stage, path)), wanted))
        shared = {step.name for step, ready in zip(wanted, found) if ready}
        if shared:
            print("Already built on this computer · " + ", ".join(s.name for s in wanted if s.name in shared), flush=True)
        missing = {name: paths for name, paths in dirty.items() if name not in shared}
        generate(stage, missing)
        import_assets(stage, missing)
        # A file changed while Blender was running must never be silently lost.
        if (list(recipes(*tools())) != steps or snapshot(steps) != baseline
                or load_manifest() != previous):
            raise RuntimeError("Art or inputs changed while building. Please retry.")
        publish(stage, steps, dirty, previous, preserve)
    published = load_manifest()
    for step in steps:
        art_cache.store(step, ROOT, published[step.name]["files"])
    print(f"Built local art in {time.monotonic() - start:.1f}s.")


def main():
    import fcntl  # The developer launcher currently targets macOS.
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--verify", action="store_true", help="recheck all hashes without rebuilding")
    group.add_argument("--force", action="store_true", help="rebuild every generated art group")
    args = parser.parse_args()
    if CACHE.resolve() != CACHE or (CACHE / "build.lock").is_symlink() or MANIFEST.is_symlink():
        raise SystemExit(f"Refusing a redirected build cache at {CACHE}")
    CACHE.mkdir(parents=True, exist_ok=True)
    with (CACHE / "build.lock").open("a") as guard:
        fcntl.flock(guard, fcntl.LOCK_EX)
        try:
            build(verify=args.verify, force=args.force)
        except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as exc:
            raise SystemExit(f"Art build failed: {exc}\nLogs: {CACHE}") from exc


if __name__ == "__main__":
    main()
