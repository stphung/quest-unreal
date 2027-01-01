"""Validate the inputs in a shallow clone. Use --built to verify every local output too."""
from __future__ import annotations

import argparse
from pathlib import Path
import json
import re
import subprocess
import sys

import build_armory
import build_art
import build_figures
import build_motion
import check_fittings
import contract
import progress
import release

ROOT = progress.ROOT
REPO = ROOT.parent
TOOLS = ROOT / "Tools"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=REPO, text=True).strip()


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def company(fields):
    """Descent.h joins a class, a grade and a face, so each pair that Rust can send needs its models."""
    words = {field.path: sorted(word.strip('"') for word in field.types) for field in fields}
    people = "panel.deep.world.mercs[]."
    header = (ROOT / "Source/Quest/Descent.h").read_text()
    faces = re.findall(r'TEXT\("(\w+)"\)', re.search(r"Faces\[\] = \{(.*?)\};", header).group(1))
    return {f"Merc{who}{grade}{face}" for who in words[people + "archetype"] for grade in words[people + "quality"]
            for face in faces}


def scenery():
    """Every model of the Deep that C++ asks for by name, and the names that it puts together."""
    made = build_figures.names(TOOLS, "Deep")
    code = "".join((ROOT / "Source/Quest" / name).read_text() for name in ("Descent.cpp", "Halls.cpp"))
    asked = set(re.findall(r'TEXT\("(?:/Game/Deep/)?(Deep[^"/. ]+)["./]', code))
    parts = {"%s": "[A-Za-z]+", "%c": "[A-Z]", "%d": r"\d+", "%02d": r"\d\d"}
    patterns = {name: "".join(parts.get(p, re.escape(p)) for p in re.split(r"(%02d|%[scd])", name)) for name in asked}
    for name, pattern in patterns.items():
        require(any(re.fullmatch(pattern, model) for model in made), f"No model answers to {name}")
    idle = {model for model in made if not any(re.fullmatch(p, model) for p in patterns.values())}
    require(not idle, f"The game never shows {sorted(idle)}")
    return made


def check_models():
    # Cover both the normal encounter tables and the named bosses.
    cpp = (ROOT / "Source/Quest/Bestiary.cpp").read_text()
    models = {name for s in re.findall(r'return\s*\{([^{}]+)\};', cpp)
              for name in re.findall(r'TEXT\("([A-Za-z0-9]+)"\)', s)}
    models.update(re.findall(r'\{\d+,\s*TEXT\("[^"]+"\),\s*TEXT\("([A-Za-z0-9]+)"\)\}', cpp))
    models.update(("Rowan", "Aspen", "Captain", "StormLeviathan"))
    models |= company(contract.parse(contract.CONTRACT.read_text()))
    models |= scenery()
    expected = build_figures.names(TOOLS)
    require(models == expected, f"Model registry and encounter tables disagree on {sorted(models ^ expected)}")
    steps = list(build_art.recipes("blender", "editor", "compiler"))
    paths = [p for step in steps for p in step.outputs]
    require(len(paths) == len(set(paths)), "Duplicate generated output")
    exports = {p.stem for p in paths if p.suffix == ".fbx"}
    require(exports == expected, f"Unexpected or missing FBX targets {sorted(exports ^ expected)}")
    packages = {p for p in paths if p.suffix == ".uasset"}
    wanted = {p for name in expected for p in build_art.packages(name)}
    wanted.update(Path("Content") / (name + ".uasset") for name in build_art.SURFACES)
    wanted.update(build_art.MOTION)
    require(wanted == packages, f"Incorrect Unreal package targets {sorted(wanted ^ packages)}")
    names = ["Unreal/" + p.as_posix() for p in paths]
    # NUL keeps Windows text mode from appending a carriage return to each filename.
    ignored = subprocess.check_output(["git", "check-ignore", "--no-index", "-z", "--stdin"],
                                      cwd=REPO, input="\0".join(names) + "\0", text=True)
    require(set(names) == set(ignored.rstrip("\0").split("\0")), "The build would leave unignored files")
    print(f"{len(models)} model definitions, {len(packages)} Unreal package targets, "
          f"{len(paths)} local outputs")
    return set(names)


def check_index(assets, outputs):
    tracked = set(git("ls-files", "-z").rstrip("\0").split("\0"))
    for name in sorted(tracked):
        if name == "QuestCore":
            continue
        path = REPO / name
        require(name not in outputs and not name.startswith((
            "Cinematics/Departure-07/cache/", "Unreal/Content/Movies/",
            "Unreal/Art/Sculpt/", "Unreal/Art/Surfaces/", "Unreal/Art/Preserved/",
            "Unreal/Progress/Images/", "Unreal/Progress/Sources/", "Unreal/Saved/",
            "Unreal/Bridge/target/", "Unreal/Binaries/", "Unreal/Intermediate/",
            "Unreal/DerivedDataCache/")) and path.suffix.lower() not in (".mp4", ".zip", ".fbx", ".blend"),
            f"Generated or archival file in source revision: {name}")
        require(path.is_file() and not path.is_symlink(), f"Missing or redirected file {name}")
        with path.open("rb") as stream:
            require(not stream.read(64).startswith(b"version https://git-lfs.github.com/spec/"),
                    f"Unexpected Git LFS pointer in {name}")
        if path.suffix == ".py":
            compile(path.read_bytes(), name, "exec")
    for path in sorted(assets):
        name = path.relative_to(REPO).as_posix()
        require(name in tracked and path.is_file() and path.stat().st_size > 0,
                f"Missing, empty or untracked project file {name}")


def check_generated_names(outputs):
    """A renamed model must not leave a stale asset that still loads on one computer."""
    for directory, pattern in ((build_art.ART / "Sculpt", "*.fbx"), (Path("Content/Figures"), "*.uasset"), (Path("Content/Deep"), "*.uasset"),
                               (Path("Content/Legends"), "*.uasset"), (Path("Content/Motion"), "*.uasset")):
        found = {p.relative_to(REPO).as_posix() for p in (ROOT / directory).rglob(pattern)}
        require(not found - outputs,
                f"Preserve unexpected assets outside the generated directories: {sorted(found - outputs)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--built", action="store_true", help="also verify local Blender and Unreal outputs")
    args = parser.parse_args()
    # The staged pin, so that the commit moving it can be checked before it exists.
    pin = git("rev-parse", ":QuestCore")
    require(git("-C", "QuestCore", "rev-parse", "HEAD") == pin,
            "QuestCore is not at its pin. Run git submodule update --init QuestCore to load the "
            "pinned rules, or stage QuestCore to move the pin.")
    print(f"Quest revision {pin}")
    check_fittings.check_names()
    project = json.loads((ROOT / "Quest.uproject").read_text())
    require(any(m["Name"] == "Quest" and m["Type"] == "Runtime" for m in project["Modules"]),
            "Missing Quest runtime module")
    # Every scene plays in the engine with the player's own hero.
    players = [plugin["Name"] for plugin in project["Plugins"] if plugin.get("Enabled") and re.search("Media|Player", plugin["Name"])]
    players += re.findall(r'"(Media\w*)"', (ROOT / "Source/Quest/Quest.Build.cs").read_text())
    require(not players, f"Quest has no movie to play, so it needs no {players}")
    movies = [path for path in (ROOT / "Content").rglob("*") if path.suffix.lower() in release.MOVIES]
    require(not movies and not (ROOT / "Content/Movies").exists(),
            f"Move this out of the game. Scenes play in the engine: {movies or 'Unreal/Content/Movies'}")
    light = set((ROOT / "Config/DefaultEngine.ini").read_text().splitlines())
    needed = {"r.DynamicGlobalIlluminationMethod=1", "r.RayTracing=True", "r.SkinCache.CompileShaders=True",
              "r.Lumen.HardwareRayTracing=True", "r.Lumen.HardwareRayTracing.LightingMode=1"}
    require(needed <= light, f"Scenes would lose their bounced light without {sorted(needed - light)}")
    outputs = check_models()
    family = ROOT / "Content/Slate/Fonts/Spectral"
    assets = {family / "Spectral-Bold.ttf", family / "OFL.txt", ROOT / "play.sh", ROOT / "play.cmd", TOOLS / "play.py", TOOLS / "host.py",
              ROOT / "Quest.uproject", ROOT / "Bridge/Cargo.lock"}
    assets.update(build_figures.sources(TOOLS))
    assets.update(build_art.motion_sources())
    assets.update(ROOT / path.with_suffix(".prompt.json") for path in build_motion.SOURCES)
    assets.update(TOOLS / name for name in (*build_art.MATERIALS, *build_art.PAINT, "equipment_atlas.py",
                  "build_figures.py", "build_art.py", "art_cache.py", "art_upgrade.py", "model_inputs.py",
                  "build_armory.py", "kimodo_take.py", "figure_fbx.py", "import_generated.py", "import_sculpts.py",
                  "check_rigs.py", "check_bindings.py", "check_fittings.py", "check_ground.py"))
    assets.update(ROOT / "Source/Quest" / name for name in build_armory.ARMORY)
    # The reference film outside the game. Its render runs locally on request.
    departure = REPO / "Cinematics/Departure-07/verify.py"
    assets.add(departure)
    subprocess.run([sys.executable, "-B", departure, "--source"], check=True)
    status = progress.check(progress.load(), assets=assets)
    check_index(assets, outputs)
    print(status)
    if args.built:
        check_generated_names(outputs)
        build_art.build(verify=True)


if __name__ == "__main__":
    main()
