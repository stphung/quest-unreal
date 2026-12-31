"""Build the game's generated art locally, after compiling QuestEditor.

Blender and Unreal work in an isolated staging project. Only a validated
result replaces an existing cache. Never load a save or write in Art/Sculpt.
"""
from __future__ import annotations

import argparse
import ast
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
from dataclasses import dataclass, field
from functools import lru_cache
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

import art_cache
from art_cache import digest
import build_armory
import build_figures as figures
import build_motion
from build_motion import MOTION
import figure_fbx
import host

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
CACHE = ROOT / "Saved/SourceBuild"
ART = Path("Saved/SourceBuild/Art")
MANIFEST = CACHE / "manifest.json"
SURFACES = ("M_Meadow", "M_Verge", "M_Defeat", "M_Company", "M_Silk", "M_Contact", "M_Haze", "M_Boughs", "M_Vision", "M_Trail", "M_Smoke",
            "M_Flame", "M_Sea", "M_Hide", "M_Squall", "M_Spume", "M_Whitecaps", "M_Tempest", "M_Deep", "M_DeepWorks", "M_DeepCard", "Functions/MF_VertexRole", "Functions/MF_PackedRole",
            "Functions/MF_Finish", "T_Grain", "T_Fieldwork", "T_Sunbreak", "T_Armory",
            "Impacts/NS_Impact", "Impacts/SM_Chip0", "Impacts/SM_Chip1", "Impacts/SM_Chip2",
            "Impacts/SM_Chip3", "Impacts/SM_Chip4", "Impacts/SM_Chip5",
            "Impacts/NS_Embers", "Impacts/SM_Ember0", "Impacts/SM_Ember1",
            "Impacts/NS_Cinder", "Impacts/SM_Cinder0", "Impacts/SM_Cinder1", "Impacts/SM_Cinder2",
            "Impacts/NS_Plumes", "Impacts/SM_Plume0", "Impacts/SM_Plume1",
            "Impacts/NS_Prism", "Impacts/SM_Prism0", "Impacts/SM_Prism1", "Impacts/SM_Prism2", "Impacts/SM_Prism3",
            "Impacts/NS_Wind", "Impacts/SM_Wind0", "Impacts/SM_Wind1", "Impacts/SM_Wind2",
            "Impacts/SM_Wind3", "Impacts/SM_Wind4", "Impacts/SM_Wind5",
            "Impacts/NS_Lightning", "Impacts/SM_Lightning0", "Impacts/SM_Lightning1",
            "Impacts/SM_Lightning2", "Impacts/SM_Lightning3",
            "Impacts/NS_Origin", "Impacts/SM_Origin0", "Impacts/SM_Origin1", "Impacts/SM_Origin2",
            "Impacts/SM_Origin3", "Impacts/SM_Origin4", "Impacts/SM_Origin5",
            "Impacts/NS_Strands", "Impacts/SM_Strands0", "Impacts/SM_Strands1", "Impacts/SM_Strands2",
            "Impacts/SM_Strands3", "Impacts/SM_Strands4",
            "Impacts/NS_Pollen", "Impacts/SM_Pollen0",
            "Impacts/NS_Drift", "Impacts/SM_Drift0", "Impacts/SM_Drift1", "Impacts/SM_Drift2", "Impacts/SM_Drift3",
            "Impacts/SM_Drift4", "Impacts/SM_Drift5", "Impacts/SM_Drift6", "Impacts/SM_Drift7", "Impacts/SM_Drift8",
            "M_Flurry",
            "Impacts/NS_Crystals", "Impacts/SM_Crystal0", "Impacts/SM_Crystal1", "Impacts/SM_Crystal2",
            "Impacts/SM_Crystal3", "Impacts/SM_Crystal4", "Impacts/SM_Crystal5", "Impacts/SM_Crystal6",
            "Impacts/NS_Flock", "Impacts/SM_Flock0", "Impacts/SM_Flock1", "Impacts/SM_Flock2", "Impacts/SM_Flock3",
            "Impacts/SM_Flock4", "Impacts/SM_Flock5", "Impacts/SM_Flock6", "Impacts/SM_Flock7",
            "Impacts/NS_GaleRain", "Impacts/SM_GaleRain0", "Impacts/NS_Whitecaps", "Impacts/SM_Whitecaps0",
            "Impacts/NS_Shore", "Impacts/SM_Shore0", "Impacts/SM_Shore1",
            "Impacts/NS_Vents", "Impacts/SM_Vent0", "Impacts/SM_Vent1", "Impacts/NS_DeepAir",
            "Impacts/NS_DeepEvents", "Impacts/NS_DeepBreak", "Impacts/NS_DeepRise", "Impacts/NS_DeepGateway",
            "Impacts/NS_Spray",
            "Impacts/SM_Spray0", "Impacts/SM_Spray1", "Impacts/SM_Spray2", "Impacts/SM_Spray3",
            "Impacts/SM_Spray4", "Impacts/SM_Spray5", "Impacts/SM_Spray6", "Impacts/SM_Spray7",
            "Impacts/SM_Spray8", "Impacts/SM_Spray9", "Impacts/SM_Spray10", "Impacts/SM_Spray11",
            "Impacts/NS_Earth", "Impacts/SM_Clod0", "Impacts/SM_Clod1", "Impacts/SM_Dust")
PAINT = {"grain.cpp": "Grain.dds", "paint_tile.cpp": "Fieldwork.tga", "sunbreak.cpp": "Sunbreak.tga"}
SHADERS = ("impact.ush", "embers.ush", "cinder.ush", "plumes.ush", "prism.ush", "spray.ush", "earth.ush", "named.ush", "painted.ush",
           "wind.ush", "lightning.ush", "origin.ush", "strands.ush", "trail_axis.ush", "vault.ush", "breeze.ush", "light.ush",
           "vision.ush", "trail.ush", "stir.ush", "smoke.ush", "flame.ush",
           "sea.ush", "wet.ush", "squall.ush", "swell.ush", "spume.ush", "whitecaps.ush", "gale_rain.ush", "tempest.ush",
           "silk.ush", "brocade.ush", "pollen.ush", "drift.ush", "crystals.ush", "flock.ush", "shore.ush", "vents.ush",
           "deep_air.ush", "deep_events.ush", "deep_break.ush", "deep_rise.ush", "deep_gateway.ush",
           "drift_wind.ush", "draw_four.ush")
MATERIAL_SOURCES = ("BuildImpacts.cpp", "QuestLandscapeBrush.h", "QuestTerrainArt.h")
MATERIALS = ("finish_graph.py", "material.py", "import_surfaces.py", "daylight.py", "vision.py", "import_armory.py", "deep_surface.py",
             *SHADERS)
IMPORTERS = ("import_sculpts.py", "import_scenery.py", "import_generated.py")
BLENDER, ENGINE, EDITOR, COMPILER = host.BLENDER, host.ENGINE, host.EDITOR, host.COMPILER
FORMAT = 1


def packages(name):
    # Scenery never bends, so it has no skeleton. The Deep Siren is a monster.
    if name.startswith("Deep") and name != "DeepSiren":
        return (Path("Content/Deep") / (name + ".uasset"),)
    folder = Path("Content/Legends" if name == "StormLeviathan" else "Content/Figures")
    return (folder / (name + ".uasset"), folder / (name + "_Skeleton.uasset"))


@dataclass(frozen=True)
class Recipe:
    name: str
    key: str
    outputs: tuple[Path, ...]
    importer: str = ""
    inputs: dict[str, str] = field(default_factory=dict)


def import_key(generator, importer):
    return sha256((generator + "\0" + importer).encode()).hexdigest()


def driver_keys():
    """Keep all executable code shared. Only literal material data can vary independently."""
    path = TOOLS / "build_art.py"
    tree = ast.parse(path.read_bytes(), filename=str(path))
    full = sha256(ast.dump(tree).encode()).hexdigest()
    for node in tree.body:
        if not (isinstance(node, ast.Assign) and len(node.targets) == 1
                and isinstance(node.targets[0], ast.Name) and isinstance(node.value, ast.Tuple)):
            continue
        name = node.targets[0].id
        # Python scripts share staging with model importers. Accept only
        # simple source filenames and package names, never computed values.
        pattern = {"MATERIAL_SOURCES": r"[A-Za-z0-9_]+\.(?:h|cpp)",
                   "SHADERS": r"[A-Za-z0-9_]+\.ush",
                   "SURFACES": r"[A-Za-z0-9_]+(?:/[A-Za-z0-9_]+)*"}.get(name)
        if pattern and all(isinstance(item, ast.Constant) and isinstance(item.value, str)
                           and re.fullmatch(pattern, item.value) for item in node.value.elts):
            node.value.elts.clear()
    return sha256(ast.dump(tree).encode()).hexdigest(), full


def recipes(blender, engine, compiler):
    """Keep source dependencies separate so an armor change cannot trigger 280 monsters."""
    # Share reads across recipes, never across the scans before and after a build.
    driver, material_driver = driver_keys()
    source_hash = lru_cache(maxsize=None)(digest)

    inputs = {}

    def fingerprint(paths, **dependencies):
        h = sha256(driver.encode())
        sources = {"build_art.py": driver}
        for path in sorted(paths):
            name = path.relative_to(ROOT).as_posix()
            sources[name] = source_hash(path)
            h.update(name.encode() + b"\0")
            h.update(sources[name].encode())
        for token in dependencies.values():
            h.update(b"\0" + token.encode())
        key = h.hexdigest()
        inputs[key] = {**sources, **dependencies}
        return key

    def recipe(name, key, outputs, importer=""):
        return Recipe(name, key, outputs, importer, inputs[key])

    for group in figures.GROUPS:
        source = [ROOT / "Source/Quest/Grain.h", TOOLS / "build_figures.py", *figures.sources(TOOLS, group)]
        key = fingerprint(source, Blender=blender)
        models = sorted(figures.names(TOOLS, group))
        files = (*(() if group in figures.SCENERY else (group + ".blend",)), *(name + ".fbx" for name in models))
        yield recipe(group, key, tuple(ART / "Sculpt" / p for p in files))
        # Scenery and figures arrive by different scripts, and one must not import the other again.
        script = "import_scenery.py" if group in figures.SCENERY else "import_sculpts.py"
        settings = [TOOLS / script, TOOLS / "import_generated.py",
                    ROOT / "Quest.uproject", ROOT / "Config/DefaultEngine.ini"]
        importer = ""
        if group in ("Meadow", "Warband"):
            importer = fingerprint([*settings, TOOLS / "build_figures.py", TOOLS / "figure_fbx.py"],
                                   Blender=blender, Unreal=engine)
        if importer:
            package_key = import_key(key, importer)
            inputs[package_key] = {**inputs[importer], group: key}
        else:
            package_key = fingerprint(settings, **{group: key}, Unreal=engine)
        yield recipe("Import " + group, package_key,
                     tuple(path for model in models for path in packages(model)), importer)
        if group == "Meadow":
            # The skeleton and every motion track share a single bind pose.
            yield recipe("Motion", fingerprint([TOOLS / "build_motion.py", TOOLS / "bake_motion.py",
                                                ROOT / build_motion.CLEAVE],
                                               MeadowImport=package_key, Unreal=engine), MOTION)
    paint = fingerprint([ROOT / "Source/Quest/Grain.h", *(TOOLS / p for p in PAINT)], Compiler=compiler)
    yield recipe("Paint", paint, tuple(ART / "Surfaces" / p for p in PAINT.values()))
    gear = build_armory.key(ROOT, TOOLS, fingerprint, engine, blender)
    yield recipe("Armory", gear, (ART / "Surfaces/Armory.png",))
    mat = fingerprint([*(TOOLS / p for p in MATERIALS), TOOLS / "import_generated.py",
                       *(ROOT / "Source/Quest" / p for p in MATERIAL_SOURCES),
                       ROOT / "Quest.uproject", ROOT / "Config/DefaultEngine.ini"],
                      MaterialDefinitions=material_driver, Paint=paint, Armory=gear, Unreal=engine)
    yield recipe("Materials", mat, tuple(Path("Content") / (p + ".uasset") for p in SURFACES))


def tools():
    # Use tool identities, never paths or absolute build timestamps, for cache validity.
    if not BLENDER.is_file() or not EDITOR.is_file():
        raise RuntimeError("Install Blender and Unreal Engine, or set BLENDER and UE_ROOT. "
                           "See Unreal/README.md for the supported versions.")
    def version(executable):
        return subprocess.check_output([executable, "--version"], text=True,
                                       stderr=subprocess.DEVNULL).splitlines()[0]
    return (version(BLENDER), digest(ENGINE / "Build/Build.version"), version(COMPILER))


def inspect(path, stamp, saved, *, full=False):
    """Return current, absent or edited. Hash on metadata changes, or always for --verify."""
    if stamp is None:
        return "absent"
    if saved and ((not full and stamp.size == saved["size"] and stamp.mtime == saved["mtime"])
                  or digest(path) == saved["sha256"]):
        return "current"
    return "edited"


def inventory(file, checked=None):
    stamp = art_cache.stamp(file)
    if stamp is None or stamp.size < 256:
        raise RuntimeError(f"Missing or truncated build output {file}")
    if checked and stamp != checked[0]:
        raise RuntimeError(f"Restored file changed while building: {file}")
    if file.suffix == ".uasset":
        with file.open("rb") as stream:
            if stream.read(4) != bytes.fromhex("c1832a9e"):
                raise RuntimeError(f"Unreal did not save a valid package at {file}")
    return dict(size=stamp.size, mtime=stamp.mtime, sha256=checked[1] if checked else digest(file))


def snapshot(steps):
    """Detect even a second edit to an already dirty file while the build runs."""
    result = {}
    folders = set()
    for step in steps:
        for path in step.outputs:
            target = ROOT / path
            folder = target.parent
            if folder not in folders:
                if folder.resolve() != folder:
                    raise RuntimeError(f"Refusing a redirected output at {target}")
                folders.add(folder)
            result[path] = art_cache.stamp(target)
    return result


def readers(cpus):
    """Leave time for other work. Four readers on eight logical CPUs nearly matched eight."""
    return min(8, (cpus + 1) // 2)


def file_checks(paths, check, *, parallel=True):
    """Check independent files concurrently and return results in input order."""
    count = min(len(paths), readers(host.logical_cpus())) if parallel and len(paths) > 1 else 1
    if count == 1:
        yield from map(check, paths)
        return
    with ThreadPoolExecutor(count) as pool:
        yield from pool.map(check, paths)


def plan(steps, previous, *, force=False, full=False, baseline=None):
    if baseline is None:
        steps = tuple(steps)
        baseline = snapshot(steps)
    dirty, preserve = {}, set()
    for step in steps:
        prior = previous.get(step.name, {})
        rebuild = force or prior.get("key") != step.key

        def status(path):
            return path, inspect(ROOT / path, baseline[path], prior.get("files", {}).get(str(path)), full=full)

        for path, state in file_checks(step.outputs, status, parallel=full):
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


def importers(models, machine):
    """Allow for editor startup, multithreaded mesh builds and large skeletal meshes."""
    batches = models // 30
    if batches < 2:
        return 1
    budget = min(machine.total - 3, machine.available)
    return machine.limit("QUEST_IMPORTERS", min(6, budget // 4, batches), threads=3)


def validation_batch(machine, editors):
    """Leave room for the editor itself when even a single importer is short on memory."""
    available = machine.available / editors
    return 24 if available >= 4 else 12 if available >= 3 else 1


def worker_plan():
    """Show what a full rebuild would use right now without starting an editor."""
    machine = host.capacity()
    limit = figures.jobs(machine)
    count = importers(len(figures.names(TOOLS)), machine)
    print(f"{machine.cpus} logical CPUs · {machine.available:.1f} GiB available of {machine.total:.1f} GiB")
    print(f"Generation · shared process limit {limit}")
    for group in ("Warband", "Deep", "Bestiary"):
        print(f"  {group} · up to {figures.shares(TOOLS, group, limit, machine)}")
    print(f"Import · editor limit {count}, validation batch limit {validation_batch(machine, count)}")
    print(f"File checks · reader limit {readers(machine.cpus)}", flush=True)
    if BLENDER.is_file():
        if host.blender(TOOLS / "deepset/studio.py"):
            raise SystemExit("Could not check the Blender lighting device")
    else:
        print("Install Blender or set BLENDER to check the lighting device.")


def staging_project(stage):
    # Only the freshly compiled module and config are needed to run the editor tools.
    shutil.copy2(ROOT / "Quest.uproject", stage)
    shutil.copytree(ROOT / "Binaries" / host.PLATFORM, stage / "Binaries" / host.PLATFORM)
    shutil.copytree(ROOT / "Config", stage / "Config")
    shutil.copytree(ROOT / "Content/Slate", stage / "Content/Slate")
    (stage / "Content/Python").mkdir()
    shutil.copy2(ROOT / "Content/Python/init_unreal.py", stage / "Content/Python")
    (stage / "Tools").mkdir()
    for name in (*MATERIALS, *IMPORTERS, "validate_scenery.py"):
        shutil.copy2(TOOLS / name, stage / "Tools")


def generate(stage, dirty):
    art = stage / "Art"
    surfaces = art / "Surfaces"
    surfaces.mkdir(parents=True, exist_ok=True)
    sculpts = art / "Sculpt"
    sculpts.mkdir(exist_ok=True)

    def paint():
        print("Painting the terrain and sunlight maps…", flush=True)
        for cpp, image in PAINT.items():
            exe = host.compile_cpp(TOOLS / cpp, stage / Path(cpp).stem, "-ffp-contract=off")
            subprocess.run([exe, surfaces / image], check=True)

    def armory():
        build_armory.export(stage, CACHE, TOOLS, editor)

    groups = [group for group in figures.GROUPS if group in dirty]
    others = [make for name, make in (("Paint", paint), ("Armory", armory)) if name in dirty]
    if not (groups or others):
        return
    start = time.monotonic()
    machine = host.capacity()
    limit = figures.jobs(machine)
    counts = {group: figures.shares(TOOLS, group, limit, machine) for group in groups}
    print(f"Generating art with up to {limit} process{'es' if limit != 1 else ''} · {machine.cpus} logical CPUs, "
          f"{machine.available:.1f} GiB available.", flush=True)
    # Stop all processes before discarding any workspace, even after a failure.
    with ExitStack() as exports, ThreadPoolExecutor(limit) as pool:
        work = []
        for group in groups:
            print(f"Generating {group} in Blender · worker limit {counts[group]}", flush=True)
            output = stage / "Figures" / group
            run = exports.enter_context(figures.workspace(TOOLS, output, BLENDER, group))
            log = exports.enter_context((CACHE / (group + ".log")).open("w"))
            work.append(figures.submit(pool, counts[group], run, group, log))
        together(work + [pool.submit(make).result for make in others])
    for group in groups:
        for path in (stage / "Figures" / group).iterdir():
            path.rename(sculpts / path.name)
    print(f"Generated art in {time.monotonic() - start:.1f}s.", flush=True)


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
    start = time.monotonic()
    machine = host.capacity()
    models, count = sorted(selected), importers(len(selected), machine)
    batch = validation_batch(machine, count)
    print(f"Importing {len(models)} models" + (" and rebuilding materials" if surfaces else "") +
          f" with {count} Unreal editor{'s' if count != 1 else ''} · {machine.available:.1f} GiB available, "
          f"checking up to {batch} assets at a time…", flush=True)

    # The largest mesh can take minutes to reduce to its lower detail levels.
    # Start it early, but keep the others in name order so all the largest
    # meshes and their temporary data aren't in memory at the same time.
    folder = stage / "Art/Sculpt"
    folder.mkdir(parents=True, exist_ok=True)
    for name in models:
        target = folder / (name + ".fbx")
        if not target.exists():
            shutil.copyfile(ROOT / ART / "Sculpt" / target.name, target)
    if models:
        largest = max(models, key=lambda name: (folder / (name + ".fbx")).stat().st_size)
        models.remove(largest)
        models.insert(0, largest)

    def run(part):
        # Two editors cannot share a project. The first one uses the stage.
        project = stage / f"Import-{part}" if part else stage
        if part:
            project.mkdir()
            staging_project(project)
        (project / "Tools/request.json").write_text(json.dumps(
            {"models": models, "stage": str(stage), "surfaces": surfaces and not part, "batch": batch}))
        log = CACHE / (f"import-{part}.log" if part else "import.log")
        # The Mac launcher quotes arguments containing spaces. Passing literal
        # quote characters too makes Unreal parse an empty -script value. It
        # would also read \t in a Windows path as a tab.
        editor(project, log, "-run=pythonscript", "-script=" + (project / "Tools/import_generated.py").as_posix())
        if not (project / "Tools/complete").is_file():
            raise RuntimeError(f"Unreal did not finish the import. See {log}")
        return project, json.loads((project / "Tools/complete").read_text())

    with ThreadPoolExecutor(count) as pool:
        first = pool.submit(run, 0)
        # With a custom data path, two editors can choose different ports
        # and keep restarting each other's Zen server. The first commandlet
        # opens the queue after startup. The default cache has a fixed port.
        if count > 1 and host.custom_zen_path():
            while not (stage / "Claims").is_dir():
                if first.done():
                    first.result()
                    break
                time.sleep(.1)
        others = [pool.submit(run, part) for part in range(1, count)]
        results = [first.result(), *(job.result() for job in others)]
    if sorted(name for _, chosen in results for name in chosen) != sorted(selected):
        raise RuntimeError("The editors did not import each requested model exactly once")
    for project, chosen in results[1:]:
        for path in (path for name in chosen for path in packages(name)):
            target = staged(stage, path)
            target.parent.mkdir(parents=True, exist_ok=True)
            staged(project, path).replace(target)
    print(f"Imported and validated art in {time.monotonic() - start:.1f}s.", flush=True)


def staged(stage, path):
    if path.is_relative_to(ART):
        return stage / "Art" / path.relative_to(ART)
    return stage / path


def replacements(step, dirty):
    """Generators produce a whole library. Imported meshes and skeletons travel in pairs."""
    paths = dirty[step.name]
    if step.name.startswith("Import ") and len(paths) < len(step.outputs):
        return {part for path in paths for part in packages(path.stem.removesuffix("_Skeleton"))}
    return step.outputs


def reuse_figures(stage, steps, dirty, previous, baseline, checked):
    """After a library change, keep verified pairs that would import the same FBX."""
    for step in steps:
        if not step.importer or step.name not in dirty or step.name in checked:
            continue
        group = step.name.removeprefix("Import ")
        source, prior = previous.get(group), previous.get(step.name)
        if not source or not prior or prior["key"] == step.key:
            continue
        # Reconstruct the old import key with today's importer, tools and settings.
        if prior["key"] != import_key(source["key"], step.importer):
            continue
        for mesh in step.outputs:
            if mesh.stem.endswith("_Skeleton"):
                continue
            fbx = ART / "Sculpt" / (mesh.stem + ".fbx")
            old = source["files"].get(str(fbx))
            made = staged(stage, fbx)
            stamp = art_cache.stamp(made)
            if not old or not baseline[fbx] or not stamp or old["size"] != stamp.size:
                continue
            installed = (ROOT / fbx).read_bytes()
            if sha256(installed).hexdigest() != old["sha256"]:
                continue
            exported = made.read_bytes()
            if not figure_fbx.equivalent(installed, exported):
                continue
            pair = packages(mesh.stem)
            if all(inspect(ROOT / p, baseline[p], prior["files"].get(str(p)), full=True) == "current"
                   for p in pair):
                # publish() checks the staged file against this stamp before installation.
                if fbx not in checked.get(group, {}):
                    checked.setdefault(group, {})[fbx] = (stamp, sha256(exported).hexdigest())
                dirty[step.name].difference_update(pair)


def share_exports(stage, steps, missing, checked):
    """Save complete Blender libraries so a failed import can retry without regenerating them."""
    exports = [step for step in steps if step.name in missing and step.name in figures.GROUPS]
    if not exports:
        return
    if list(recipes(*tools())) != steps:
        raise RuntimeError("Art inputs changed while building. Please retry.")

    def exported(path):
        file = staged(stage, path)
        return path, art_cache.stamp(file), inventory(file)

    for step in exports:
        files, stamps = {}, {}
        for path, stamp, info in file_checks(step.outputs, exported):
            stamps[path] = stamp
            files[str(path)] = info
        art_cache.store(step, stage / "Art", files, relative_to=ART)
        # Reuse the checksums at installation only if the staged files stayed intact.
        checked[step.name] = {p: (stamp, files[str(p)]["sha256"]) for p, stamp in stamps.items()}


def publish(stage, steps, dirty, previous, preserve, restored=None):
    """Validate first. Keep unknown artwork and roll back a failed installation."""
    state = {}
    changes = []
    for step in steps:
        if step.name not in dirty:
            state[step.name] = previous[step.name]
            continue
        checked = (restored or {}).get(step.name, {})
        paths = replacements(step, dirty)
        files = {} if len(paths) == len(step.outputs) else previous[step.name]["files"].copy()

        def record(path):
            src = staged(stage, path)
            return path, src, inventory(src, checked.get(path))

        for path, src, info in file_checks(paths, record, parallel=len(checked) != len(paths)):
            files[str(path)] = info
            changes.append((src, path))
        state[step.name] = {"key": step.key, "inputs": step.inputs, "files": files}
    # A changed recipe can rewrite a file that appeared current on the warm
    # path. Check its bytes before letting any prior copy become disposable.
    known = {name: info for step in previous.values() for name, info in step["files"].items()}
    preserve = set(preserve)

    def existing(change):
        _, path = change
        dest = ROOT / path
        return path, inspect(dest, art_cache.stamp(dest), known.get(str(path)), full=True)

    for path, status in file_checks(changes, existing):
        if status == "edited":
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

    @lru_cache(maxsize=None)
    def prepare(folder):
        folder.mkdir(parents=True, exist_ok=True)

    try:
        for src, path in changes:
            dest = ROOT / path
            prepare(dest.parent)
            if dest.exists():
                old = (kept if path in preserve else stage / "previous") / path
                prepare(old.parent)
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
    return state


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


def build(*, verify=False, force=False, detected=None):
    versions = detected.result() if detected is not None else tools()
    steps = list(recipes(*versions))
    previous = load_manifest()
    baseline = snapshot(steps)
    dirty, preserve = plan(steps, previous, force=force, full=verify or force, baseline=baseline)
    if not dirty:
        meshes = sum(path.suffix == ".fbx" for step in steps for path in step.outputs)
        print(f"Art {'verified' if verify else 'up to date'} · {meshes} meshes, "
              f"{len(SURFACES)} surface and impact assets.")
        for step in steps:
            art_cache.store(step, ROOT, previous[step.name]["files"])
        return
    print("Art to build · " + ", ".join(dirty), flush=True)
    if verify:
        for step in steps:
            if step.name in dirty:
                print(f"{step.name} · {art_cache.reason(step, previous.get(step.name), dirty[step.name], force)}")
        raise RuntimeError("Use ./Unreal/play.sh --build to update missing or stale files")
    start = time.monotonic()
    with ExitStack() as claims:
        build_dirty(steps, previous, baseline, dirty, preserve, force, claims)
    print(f"Built local art in {time.monotonic() - start:.1f}s.")


def build_dirty(steps, previous, baseline, dirty, preserve, force, claims):
    with tempfile.TemporaryDirectory(prefix="Build-", dir=CACHE) as tmp:
        stage = Path(tmp)
        wanted = [step for step in steps if step.name in dirty]

        def restore(step):
            return art_cache.restore(step, lambda path: staged(stage, path), replacements(step, dirty))

        shared = {}
        if not force:
            with ThreadPoolExecutor(min(len(wanted), readers(host.logical_cpus()))) as pool:
                shared = {step.name: files for step, files in zip(wanted, pool.map(restore, wanted)) if files}
            # Acquire misses in a common order, and hold through publication.
            # A competing builder may have finished since our first lookup.
            for step in sorted(wanted, key=lambda item: item.name):
                if step.name in shared:
                    continue
                art_cache.claim(step, claims)
                if (art_cache.HOME / step.name / step.key).is_dir():
                    files = restore(step)
                    if files:
                        shared[step.name] = files
        for step in wanted:
            reason = art_cache.reason(step, previous.get(step.name), dirty[step.name], force)
            action = "restore" if step.name in shared else "rebuild"
            print(f"{step.name} · {action} · {reason}", flush=True)
        if shared:
            print("Already built on this computer · " + ", ".join(shared), flush=True)
        missing = {name: paths for name, paths in dirty.items() if name not in shared}
        if missing:
            if "Armory" in missing:
                staging_project(stage)
            generate(stage, missing)
            share_exports(stage, steps, missing, shared)
            if not force:
                reuse_figures(stage, steps, dirty, previous, baseline, shared)
            # Even an entirely reused library needs its new recipe key published.
            imports = {name: dirty[name] for name in missing if dirty[name]
                       and (name == "Materials" or name.startswith("Import "))}
            if imports:
                if "Armory" not in missing:
                    staging_project(stage)
                import_assets(stage, imports)
            if "Motion" in missing:
                if not imports and "Armory" not in missing:
                    staging_project(stage)
                build_motion.bake(stage, ROOT, CACHE, TOOLS, packages, editor)
        # A file changed while Blender was running must never be silently lost.
        if (list(recipes(*tools())) != steps or snapshot(steps) != baseline
                or load_manifest() != previous):
            raise RuntimeError("Art or inputs changed while building. Please retry.")
        published = publish(stage, steps, dirty, previous, preserve, shared)
    for step in steps:
        art_cache.store(step, ROOT, published[step.name]["files"])


def run(*, verify=False, force=False, detected=None):
    if CACHE.resolve() != CACHE or (CACHE / "build.lock").is_symlink() or MANIFEST.is_symlink():
        raise SystemExit(f"Refusing a redirected build cache at {CACHE}")
    CACHE.mkdir(parents=True, exist_ok=True)
    with (CACHE / "build.lock").open("a") as guard:
        host.lock(guard)
        try:
            build(verify=verify, force=force, detected=detected)
        except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as exc:
            raise SystemExit(f"Art build failed: {exc}\nLogs: {CACHE}") from exc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--verify", action="store_true", help="recheck all hashes without rebuilding")
    group.add_argument("--force", action="store_true", help="rebuild every generated art group")
    group.add_argument("--workers", action="store_true", help="show the current process limits for a full build and exit")
    args = parser.parse_args()
    if args.workers:
        worker_plan()
        return
    run(verify=args.verify, force=args.force)


if __name__ == "__main__":
    main()
