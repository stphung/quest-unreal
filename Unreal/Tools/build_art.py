"""Build the game's generated art locally, after compiling QuestEditor.

Blender and Unreal work in an isolated staging project. Only a validated
result replaces an existing cache. Never load a save or write in Art/Sculpt.
"""
from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
from dataclasses import dataclass, field, replace
from functools import lru_cache
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

import art_cache
from art_cache import digest as file_digest
import art_upgrade
import build_armory
import build_figures as figures
import build_motion
from build_motion import MOTION
import figure_fbx
import host
import model_inputs

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
CACHE = ROOT / "Saved/SourceBuild"
ART = Path("Saved/SourceBuild/Art")
MANIFEST = CACHE / "manifest.json"
SURFACES = ("M_Meadow", "M_Verge", "M_Defeat", "M_Company", "M_Silk", "M_Contact", "M_Haze", "M_Boughs", "M_Vision", "M_Trail", "M_Smoke",
            "M_Flame", "M_Sea", "M_Hide", "M_Squall", "M_Spume", "M_Whitecaps", "M_Tempest", "M_Deep", "M_DeepWorks", "M_DeepCard", "Functions/MF_VertexRole", "Functions/MF_PackedRole",
            "Functions/MF_Finish", "T_Grain", "T_Fieldwork", "T_Sunbreak", "T_Armory",
            "Impacts/NS_ForgeSparks", "Impacts/NS_ForgeMotes", "Impacts/NS_ForgeStars", "Impacts/NS_LanternStars",
            "Impacts/NS_TrialMotes", "Impacts/NS_VictoryStars", "Impacts/NS_ReceiptStars",
            "Impacts/NS_FusionTrail", "Impacts/NS_FusionSpawn", "Impacts/NS_FusionMerge",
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
SHADERS = ("board_sine.ush", "forge_sparks.ush", "forge_motes.ush", "forge_stars.ush", "lantern_stars.ush",
           "trial_motes.ush", "victory_stars.ush", "receipt_stars.ush",
           "fusion_trail.ush", "fusion_spawn.ush", "fusion_merge.ush",
           "impact.ush", "embers.ush", "cinder.ush", "plumes.ush", "prism.ush", "spray.ush", "earth.ush", "named.ush", "painted.ush",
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
    models: dict[str, str] = field(default_factory=dict)


def import_key(generator, importer):
    return sha256((generator + "\0" + importer).encode()).hexdigest()


def motion_sources():
    # Reject an incomplete pair before consulting either cache. A change to
    # the record alone cannot change the animation or require a new bake.
    for action, (name, _) in build_motion.STRIKES.items():
        build_motion.read_take(ROOT / "Motion" / name, action)
    return [TOOLS / "build_motion.py", TOOLS / "bake_motion.py", *(ROOT / path for path in build_motion.SOURCES),
            TOOLS / "import_heads.py", TOOLS / "measure_mannequins.py", TOOLS / "sculpt_heads.py"]


def digest(path):
    if path == TOOLS / "build_figures.py":
        return model_inputs.figure_driver_key(path.read_bytes())
    return file_digest(path)


def driver_keys():
    """Hash transformations separately. Others share unfamiliar code conservatively."""
    return model_inputs.driver_keys((TOOLS / "build_art.py").read_bytes())


def recipes(blender, engine, compiler):
    """Dependencies flow from the export through the imported rig to motion."""
    drivers = driver_keys()
    source_hash = lru_cache(maxsize=None)(digest)
    inputs = {}

    def fingerprint(paths, *, stage="Armory", **dependencies):
        sources = {"build_art.py": drivers[stage]}
        for path in sorted(paths):
            sources[path.relative_to(ROOT).as_posix()] = source_hash(path)
        values = {**sources, **dependencies}
        key = model_inputs.key(values)
        inputs[key] = values
        return key

    def recipe(name, key, outputs, importer="", models=None):
        if models:
            inputs[key]["Models"] = model_inputs.key(models)
            key, old = model_inputs.key(inputs[key]), key
            inputs[key] = inputs.pop(old)
        return Recipe(name, key, outputs, importer, inputs[key], models or {})

    for group in figures.GROUPS:
        source = [ROOT / "Source/Quest/Grain.h", TOOLS / "build_figures.py", *figures.sources(TOOLS, group)]
        key = fingerprint(source, stage="Export", Blender=blender)
        models = sorted(figures.names(TOOLS, group))
        files = (*(() if group in figures.SCENERY else (group + ".blend",)), *(name + ".fbx" for name in models))
        parts = model_inputs.model_keys(group, models, TOOLS, inputs[key])
        export = recipe(group, key, tuple(ART / "Sculpt" / p for p in files), models=parts)
        yield export
        script = "import_scenery.py" if group in figures.SCENERY else "import_sculpts.py"
        settings = [TOOLS / script, TOOLS / "import_generated.py", TOOLS / "figure_fbx.py",
                    ROOT / "Quest.uproject", ROOT / "Config/DefaultEngine.ini"]
        importer = fingerprint(settings, stage="Import", Blender=blender, Unreal=engine)
        package_key = import_key(export.key, importer)
        inputs[package_key] = {**inputs[importer], group: export.key}
        yield recipe("Import " + group, package_key,
                     tuple(path for model in models for path in packages(model)), importer)
        if group == "Meadow":
            # The Captain has no retargeted tracks.
            rigs = {name: parts[name] for name in (*build_motion.HEROES, *build_motion.QUADRUPEDS) if name in parts}
            yield recipe("Motion", fingerprint(motion_sources(), stage="Motion",
                                               MeadowImport=import_key(model_inputs.key(rigs), importer), Unreal=engine), MOTION)
    paint = fingerprint([ROOT / "Source/Quest/Grain.h", *(TOOLS / p for p in PAINT)], stage="Paint", Compiler=compiler)
    yield recipe("Paint", paint, tuple(ART / "Surfaces" / p for p in PAINT.values()))
    gear = build_armory.key(ROOT, TOOLS, fingerprint, engine, blender)
    yield recipe("Armory", gear, (ART / "Surfaces/Armory.png",))
    mat = fingerprint([*(TOOLS / p for p in MATERIALS), TOOLS / "import_generated.py",
                       *(ROOT / "Source/Quest" / p for p in MATERIAL_SOURCES),
                       ROOT / "Quest.uproject", ROOT / "Config/DefaultEngine.ini"],
                      stage="Materials", Paint=paint, Armory=gear, Unreal=engine)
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


def plan(steps, previous, *, force=False, full=False, baseline=None, damaged=None):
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
            if state != "current" and damaged is not None:
                damaged.setdefault(step.name, set()).add(path)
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
    for name in (*MATERIALS, *IMPORTERS, "validate_scenery.py", "landmarks.py"):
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
            selected = None
            if isinstance(dirty, dict):
                names = {p.stem for p in dirty[group] if p.suffix == ".fbx"}
                if names and names != figures.names(TOOLS, group):
                    selected = names
                    # A gallery has a single writer. Deep pieces are independent.
                    counts[group] = min(counts[group], len(names)) if group in figures.SCENERY else 1
                    print(f"{group} · exporting {len(names)} · {', '.join(sorted(names))}", flush=True)
            print(f"Generating {group} in Blender · worker limit {counts[group]}", flush=True)
            output = stage / "Figures" / group
            run = exports.enter_context(figures.workspace(TOOLS, output, BLENDER, group, selected=selected,
                                                         prior=sculpts / (group + ".blend")))
            log = exports.enter_context((CACHE / (group + ".log")).open("w"))
            work.append(figures.submit(pool, counts[group], run, group, log))
        together(work + [pool.submit(make).result for make in others])
    for group in groups:
        for path in (stage / "Figures" / group).iterdir():
            path.replace(sculpts / path.name)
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
    print(f"Importing {len(models)} model{'s' if len(models) != 1 else ''}" + (" and rebuilding materials" if surfaces else "") +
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
    """A partial export leaves its siblings installed. Meshes and skeletons travel in pairs."""
    paths = dirty[step.name]
    if step.models or not paths:
        return paths
    if step.name.startswith("Import ") and len(paths) < len(step.outputs):
        return {part for path in paths for part in packages(path.stem.removesuffix("_Skeleton"))}
    return step.outputs


def reuse_figures(stage, steps, dirty, previous, baseline, checked, forced):
    """After a library change, keep verified pairs that would import the same FBX."""
    keys = {s.name: s.key for s in steps}
    for step in steps:
        if not step.importer or step.name not in dirty or step.name in checked:
            continue
        group = step.name.removeprefix("Import ")
        source, prior = previous.get(group), previous.get(step.name)
        if not source or not prior or group not in dirty:
            continue
        # Reconstruct the old import key with today's importer, tools and settings.
        if prior["key"] != import_key(source["key"], step.importer):
            continue
        for mesh in step.outputs:
            if (mesh.stem.endswith("_Skeleton") or mesh in forced.get(step.name, ())
                    or mesh not in dirty[step.name]):
                continue
            fbx = ART / "Sculpt" / (mesh.stem + ".fbx")
            old = source["files"].get(str(fbx))
            made = staged(stage, fbx)
            stamp = art_cache.stamp(made)
            if not old or not stamp or old["size"] != stamp.size:
                continue
            exported = made.read_bytes()
            checksum = sha256(exported).hexdigest()
            # A missing export restored byte for byte still describes the installed mesh.
            if source["key"] != keys[group] or checksum != old["sha256"]:
                if not baseline[fbx]:
                    continue
                installed = (ROOT / fbx).read_bytes()
                if (sha256(installed).hexdigest() != old["sha256"]
                        or installed != exported and not figure_fbx.equivalent(installed, exported)):
                    continue
            pair = packages(mesh.stem)
            if all(inspect(ROOT / p, baseline[p], prior["files"].get(str(p)), full=True) == "current"
                   for p in pair):
                # publish() checks the staged file against this stamp before installation.
                if fbx not in checked.get(group, {}):
                    checked.setdefault(group, {})[fbx] = (stamp, checksum)
                dirty[step.name].difference_update(pair)


def update_dependents(stage, steps, previous, baseline, dirty, missing, forced):
    """A forced pass can change bytes without changing the recipe key."""
    by_name = {s.name: s for s in steps}
    motion = by_name.get("Motion")
    if motion and "Meadow" in dirty and "Import Meadow" in missing:
        rigs = (*build_motion.HEROES, *build_motion.QUADRUPEDS)
        changed = any(packages(rig)[0] in dirty["Import Meadow"] for rig in rigs)
        old = previous.get("Motion", {})
        inputs = old.get("inputs", {})
        if changed and "Motion" not in dirty:
            dirty["Motion"] = missing["Motion"] = set(motion.outputs)
        elif (not changed and "Motion" in missing and "Motion" not in forced
              and isinstance(inputs, dict) and model_inputs.key(inputs) == old.get("key")
              and {**inputs, "MeadowImport": motion.inputs["MeadowImport"]} == motion.inputs
              and all(inspect(ROOT / p, baseline[p], old["files"].get(str(p)), full=True) == "current"
                      for p in motion.outputs)):
            print("Motion · all source rigs and tracks unchanged", flush=True)
            dirty["Motion"].clear()
            del missing["Motion"]
    if "Materials" in by_name and "Materials" not in dirty:
        for name in ("Paint", "Armory"):
            if name in forced and any(digest(staged(stage, p)) != previous[name]["files"][str(p)]["sha256"]
                                      for p in by_name[name].outputs):
                dirty["Materials"] = missing["Materials"] = set(by_name["Materials"].outputs)
                break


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
        if step.models:
            state[step.name]["models"] = step.models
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
    # Preserve old per-hero bakes outside Content on upgrade. Keep this
    # allowlist narrow, and roll the moves back with the installation.
    if "Motion" in dirty and Path("Content/Motion/HeroWalk.uasset") in dirty["Motion"]:
        for body in ("Rowan", "Aspen"):
            for action in ("Walk", "Idle", "Guard", "Cut", "Rise", "Cross", "Thrust"):
                old = Path("Content/Motion") / (body + action + ".uasset")
                dest = ROOT / old
                if dest.is_file() and dest.resolve() == dest:
                    preserve.add(old)
                    changes.append((None, old))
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
            if src is not None:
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


def requests(steps, force):
    """Resolve explicit rebuilds before touching the cache. A mesh always brings its skeleton."""
    if not force:
        return {}
    if force is True:
        force = ["all"]
    requested = {}
    for target in force:
        if target == "all":
            requested.update({step.name: set(step.outputs) for step in steps})
            continue
        for step in steps:
            if target == step.name:
                requested[step.name] = set(step.outputs)
                break
            if step.models and target.removeprefix("Import ") in step.models:
                if target.startswith("Import "):
                    name = target.removeprefix("Import ")
                    requested.setdefault("Import " + step.name, set()).update(packages(name))
                else:
                    requested.setdefault(step.name, set()).add(ART / "Sculpt" / (target + ".fbx"))
                break
        else:
            raise ValueError(f"Unknown art recipe or model {target!r}")
    return requested


def selection(step, previous, damaged, forced):
    """Use a model list only when it belongs to the exact previously built recipe."""
    old = previous.get("models", {})
    inputs = previous.get("inputs", {})
    if (not isinstance(old, dict) or not isinstance(inputs, dict) or set(old) != set(step.models)
            or inputs.get("Models") != model_inputs.key(old) or previous["key"] != model_inputs.key(inputs)):
        return set(step.outputs)
    if any(p.suffix == ".blend" for p in damaged):
        return set(step.outputs)
    changed = {name for name, value in step.models.items() if old[name] != value}
    changed.update(p.stem for p in damaged | forced if p.suffix == ".fbx")
    if not changed:
        return set(step.outputs)
    return {p for p in step.outputs if p.suffix == ".blend" or p.stem in changed}


def scope(steps, previous, dirty, damaged, forced):
    """Map an export to the corresponding import candidates, including any independent repairs."""
    for name, paths in forced.items():
        dirty.setdefault(name, set()).update(paths)
    for step in steps:
        group = step.name
        if not step.models or group not in dirty:
            continue
        source = previous.get(group, {})
        name = "Import " + group
        if group not in forced and name not in dirty and step.key == source.get("key"):
            # First try restoring just the missing files, leaving the gallery and packages alone.
            continue
        paths = selection(step, source, damaged.get(group, set()), forced.get(group, set()))
        dirty[group] = paths
        imported = next((s for s in steps if s.name == name), None)
        if not imported or not source:
            continue
        prior = previous.get(name, {})
        if prior.get("key") != import_key(source["key"], imported.importer):
            continue
        # An unchanged sibling can stay installed even if another revision is shared.
        candidates = {part for p in paths if p.suffix == ".fbx" for part in packages(p.stem)}
        dirty[name] = candidates | damaged.get(name, set()) | forced.get(name, set())


def seed_gallery(stage, step, previous, paths):
    """Copy and verify the old gallery and unchanged exports before a partial Blender pass."""
    if len(paths) == len(step.outputs):
        return

    def copy(path):
        target = staged(stage, path)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / path, target)
        return digest(target) == previous["files"][str(path)]["sha256"]

    keep = [p for p in step.outputs if p.suffix == ".blend" or p not in paths]
    try:
        if all(list(file_checks(keep, copy))):
            return
    except (KeyError, FileNotFoundError):
        pass
    # Never pass a modified gallery to Blender. The install still preserves hand edits.
    print(f"{step.name} · previous exports unavailable or edited · rebuilding the whole library", flush=True)
    paths.update(step.outputs)


def shared_bases(step, forced):
    """Prefer a verified library with the fewest affected models in a fresh checkout."""
    bases = []
    for prior in art_cache.model_versions(step):
        paths = selection(step, prior, set(), forced.get(step.name, set()))
        if len(paths) < len(step.outputs):
            bases.append((prior["key"], paths))
    return sorted(bases, key=lambda item: len(item[1]))


def seed_checkout(stage, step, steps, missing, checked, forced):
    """Stage unchanged siblings for installation even when no local art exists yet."""
    for key, paths in shared_bases(step, forced):
        keep = [p for p in step.outputs if p.suffix == ".blend" or p not in paths]
        if not art_cache.restore(replace(step, key=key), lambda p: staged(stage, p), keep):
            continue
        missing[step.name] = paths
        name = "Import " + step.name
        if name in missing:
            imported = next(s for s in steps if s.name == name)
            old = replace(imported, key=import_key(key, imported.importer))
            pairs = {part for path in keep if path.suffix == ".fbx" for part in packages(path.stem)}
            pairs.difference_update(forced.get(name, ()))
            if pairs:
                stamps = art_cache.restore(old, lambda p: staged(stage, p), pairs)
                if stamps:
                    checked[name] = stamps
                    missing[name] = missing[name] - pairs
        return


def explain(steps, dirty, previous, forced, compatible):
    siblings = {}
    for step in steps:
        if step.name not in dirty:
            continue
        paths = dirty[step.name]
        why = reason(step, previous, paths, forced)
        action = "rebuild"
        if step.name not in forced and step.name.removeprefix("Import ") not in forced:
            if previous.get(step.name, {}).get("key") in compatible.get(step.name, ()):
                action = "verify previous build"
            elif any((art_cache.HOME / step.name / k).is_dir() for k in (step.key, *compatible.get(step.name, ()))):
                action = "verify shared copy"
            elif step.importer:
                action = "compare before import"
        if step.models and step.name not in previous and action == "rebuild":
            bases = shared_bases(step, forced)
            if bases:
                key, paths = siblings[step.name] = bases[0]
                action = "verify shared siblings and rebuild"
        group = step.name.removeprefix("Import ")
        if step.importer and group in siblings and step.name not in forced and action != "verify shared copy":
            key, exports = siblings[group]
            if (art_cache.HOME / step.name / import_key(key, step.importer)).is_dir():
                paths = {part for p in exports if p.suffix == ".fbx" for part in packages(p.stem)}
                action = "verify shared siblings and import"
        names = sorted({p.stem.removesuffix("_Skeleton") for p in paths if p.suffix == ".fbx" or step.importer})
        detail = f" · {len(names)} model{'s' if len(names) != 1 else ''}" if names else ""
        if names and (len(names) < 30 or len(paths) < len(step.outputs)):
            detail += " · " + ", ".join(names)
        print(f"{step.name} · {action}{detail} · {why}")


def reason(step, previous, paths, forced):
    if step.importer and step.name.removeprefix("Import ") in forced and step.name not in forced:
        return "compare regenerated FBX before import"
    return art_cache.reason(step, previous.get(step.name), paths, step.name in forced)


def build(*, verify=False, force=False, detected=None, preview=False):
    versions = detected.result() if detected is not None else tools()
    memo = None if preview or verify or force else art_cache.HOME / ".model-analysis.json"
    with model_inputs.reuse_analysis(memo):
        steps = list(recipes(*versions))
    previous = load_manifest()
    forced = requests(steps, force)
    baseline = snapshot(steps)
    damaged = {}
    dirty, preserve = plan(steps, previous, full=verify, baseline=baseline, damaged=damaged)
    scope(steps, previous, dirty, damaged, forced)
    if not dirty:
        meshes = sum(path.suffix == ".fbx" for step in steps for path in step.outputs)
        print(f"Art {'verified' if verify else 'up to date'} · {meshes} meshes, "
              f"{len(SURFACES)} surface and impact assets.")
        if not preview:
            for step in steps:
                art_cache.store(step, ROOT, previous[step.name]["files"])
        return
    compatible = art_upgrade.keys(steps, TOOLS)
    print("Art to check · " + ", ".join(dirty), flush=True)
    if preview or verify:
        explain(steps, dirty, previous, forced, compatible)
        if preview:
            return
        raise RuntimeError("Use ./Unreal/play.sh --build to update missing or stale files")
    start = time.monotonic()
    with ExitStack() as claims:
        build_dirty(steps, previous, baseline, dirty, preserve, forced, claims, compatible)
    print(f"Built local art in {time.monotonic() - start:.1f}s.")


def build_dirty(steps, previous, baseline, dirty, preserve, forced, claims, compatible):
    with tempfile.TemporaryDirectory(prefix="Build-", dir=CACHE) as tmp:
        stage = Path(tmp)
        wanted = [step for step in steps if step.name in dirty]

        def restore(step):
            name = step.name
            if name in forced or name.removeprefix("Import ") in forced:
                return None
            prior = previous.get(name, {})
            aliases = compatible.get(name, ())
            if prior.get("key") in aliases and set(prior["files"]) == {str(p) for p in step.outputs}:
                if all(baseline[p] and digest(ROOT / p) == prior["files"][str(p)]["sha256"] for p in step.outputs):
                    dirty[name].clear()
                    return {}
            for key in (step.key, *aliases):
                found = art_cache.restore(replace(step, key=key), lambda p: staged(stage, p), replacements(step, dirty))
                if found:
                    return found
            return None

        with ThreadPoolExecutor(min(len(wanted), readers(host.logical_cpus()))) as pool:
            shared = {step.name: files for step, files in zip(wanted, pool.map(restore, wanted)) if files is not None}
        # Acquire misses in a common order. Another builder may have just published them.
        claimed = set()
        for step in sorted(wanted, key=lambda item: item.name):
            if step.name in shared:
                continue
            if art_cache.claim(step, claims):
                claimed.add(step.name)
            if (art_cache.HOME / step.name / step.key).is_dir():
                files = restore(step)
                if files is not None:
                    shared[step.name] = files
        for step in wanted:
            why = reason(step, previous, dirty[step.name], forced)
            action = "restore" if step.name in shared else "rebuild"
            if step.importer and step.name not in shared and step.name not in forced and step.name.removeprefix("Import ") in dirty:
                action = "compare before import"
            print(f"{step.name} · {action} · {why}", flush=True)
        if shared:
            print("Already built on this computer · " + ", ".join(shared), flush=True)
        missing = {name: paths for name, paths in dirty.items() if name not in shared}
        if missing:
            if "Armory" in missing:
                staging_project(stage)
            for step in wanted:
                if step.models and step.name in missing:
                    if step.name in previous:
                        group = step.name
                        prior = previous[group]
                        name = "Import " + group
                        if prior["key"] == step.key and group not in forced and name not in dirty:
                            # The exact repair missed. Regenerate just these exports and compare them.
                            dirty[group] = missing[group] = selection(step, prior, dirty[group], set())
                            dirty[name] = missing[name] = set()
                        seed_gallery(stage, step, prior, missing[group])
                        if name in missing:
                            missing[name].update(part for p in missing[group] if p.suffix == ".fbx"
                                                 for part in packages(p.stem))
                    else:
                        seed_checkout(stage, step, steps, missing, shared, forced)
            generate(stage, missing)
            share_exports(stage, steps, missing, shared)
            reuse_figures(stage, steps, dirty, previous, baseline, shared, forced)
            update_dependents(stage, steps, previous, baseline, dirty, missing, forced)
            # Even an entirely reused library needs its new recipe key published.
            imports = {name: paths for name, paths in missing.items() if paths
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
        refresh = (step.name in claimed and dirty[step.name]
                   and (step.name in forced or step.name.removeprefix("Import ") in forced))
        art_cache.store(step, ROOT, published[step.name]["files"], refresh=bool(refresh))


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
    group.add_argument("--force", nargs="?", action="append", const="all", metavar="STAGE_OR_MODEL",
                       help="rebuild a named recipe or model, e.g. --force Rowan or --force 'Import Rowan'. Bare --force rebuilds all")
    parser.add_argument("--plan", action="store_true", help="explain the work without generating or installing art")
    group.add_argument("--workers", action="store_true", help="show the current process limits for a full build and exit")
    args = parser.parse_args()
    if args.workers:
        worker_plan()
        return
    if args.plan:
        try:
            build(preview=True, force=args.force)
        except (OSError, ValueError, RuntimeError) as exc:
            raise SystemExit(str(exc)) from exc
        return
    run(verify=args.verify, force=args.force)


if __name__ == "__main__":
    main()
