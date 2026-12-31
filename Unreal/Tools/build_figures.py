"""Build the playable model libraries from Python in a clean Blender workspace."""
import argparse
import ast
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager, nullcontext
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import time

import host

# Queue the long casts first. Leave the short, independently claimed
# Bestiary sculpts for workers that finish a library early.
_SCRIPTS = {"Warband": "warband.py", "Meadow": "sculpt.py", "StormLeviathan": "storm_leviathan.py",
            "Deep": "deep_set.py", "Bestiary": "bestiary.py"}
GROUPS = tuple(_SCRIPTS)
# Scenery for static meshes. It has no Blender project to open, only its code.
SCENERY = {"Deep"}


def _groups(group):
    if group is None:
        return GROUPS
    if group not in GROUPS:
        raise ValueError(f"Unknown model library {group!r}")
    return (group,)


def sources(tools: Path, group=None) -> list[Path]:
    """Inputs relative to the same Tools directory, suitable for cache keys."""
    groups = _groups(group)
    files = [tools / "fabrics.py", *(tools / _SCRIPTS[g] for g in groups)]
    if "Meadow" in groups:
        files += [tools / f"{part}.py" for part in ("figure", "rowan", "aspen", "captain", "meadow_beasts")]
        # The heroes wear the bodies of the mercenaries.
        files += [tools / f"company/{part}.py" for part in ("__init__", "anatomy", "figure", "forge", "road")]
        files.extend((tools / "company/physique").glob("*.py"))
    if "Warband" in groups:
        # The mercenaries are the two heroes in other gear.
        files += [tools / f"{part}.py" for part in ("figure", "rowan", "aspen")]
        files.extend((tools / "company").rglob("*.py"))
        files.append(tools / "bestiary/__init__.py")  # figure.py reads the material table.
    if "Deep" in groups:
        files.extend((tools / "deepset").glob("*.py"))
    library = tools / "bestiary"
    if "Bestiary" in groups:
        files.extend(library.glob("*.py"))
    elif set(groups) - SCENERY - {"Warband"}:
        shared = ["__init__", "skin", "varnish", "bloom", "gouache"]
        if "StormLeviathan" in groups:
            shared.append("field")
        files.extend(library / (module + ".py") for module in shared)
    return sorted(set(files))


def registry(path, variable):
    """Read literal model keys without importing bpy or evaluating builders."""
    tree = ast.parse(path.read_bytes(), filename=str(path))
    for stmt in tree.body:
        if (isinstance(stmt, ast.Assign) and isinstance(stmt.value, ast.Dict)
                and any(isinstance(t, ast.Name) and t.id == variable for t in stmt.targets)):
            entries = {}
            for key, value in zip(stmt.value.keys, stmt.value.values):
                name = ast.literal_eval(key)
                if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z][A-Za-z0-9]*", name):
                    raise ValueError(f"Invalid model name {name!r} in {path}")
                if name in entries:
                    raise ValueError(f"Duplicate model {name} in {path}")
                entries[name] = value
            return entries
    raise ValueError(f"Missing {variable} registry in {path}")


def names(tools: Path, group=None) -> set[str]:
    """Model stems, also available to source checks without Blender installed."""
    groups = _groups(group)
    result = set()
    if "Meadow" in groups:
        result.update(("Rowan", "Aspen", "Captain", "FieldBoar", "GrassHare"))
    if "StormLeviathan" in groups:
        result.add("StormLeviathan")
    if "Warband" in groups:
        mercs, grades, faces = (registry(tools / "warband.py", table) for table in ("WARBAND", "GRADES", "FACES"))
        result.update(f"Merc{who}{grade}{face}" for who in mercs for grade in grades for face in faces)
    if "Deep" in groups:
        result.update(runpy.run_path(str(tools / "deep_set.py"))["names"]())
    if "Bestiary" in groups:
        base = registry(tools / "bestiary.py", "models")
        special = registry(tools / "bestiary/finales.py", "FIGURES")
        # register() resolves the original makers first, then replaces some
        # entries in place and adds others under new names.
        for name, value in special.items():
            if (not isinstance(value, ast.Tuple) or len(value.elts) != 2
                    or ast.literal_eval(value.elts[0]) not in base):
                raise ValueError(f"Missing base model for {name}")
        monsters = base.keys() | special.keys()
        if len(monsters) != 280 or monsters & {"Rowan", "Aspen", "Captain", "FieldBoar", "GrassHare", "StormLeviathan"}:
            raise ValueError("Expected 280 distinct Bestiary models separate from Meadow and StormLeviathan")
        result.update(monsters)
    if len({name.casefold() for name in result}) != len(result):
        raise ValueError("Case-insensitive collision between model names")
    return result


def jobs(machine) -> int:
    """Allow 3 GiB installed and at least 2 GiB currently available per worker."""
    return machine.limit("QUEST_BLENDER_JOBS", min(machine.total // 3, machine.available // 2))


def shares(tools, library, limit, machine):
    """Cap the heavier libraries within the common pool."""
    if library == "Bestiary":
        return limit
    if library not in ("Warband", "Deep"):
        return 1
    count = min(limit, machine.total // 4, machine.available // 3)
    if library == "Warband":
        script = tools / _SCRIPTS[library]
        casts = len(registry(script, "WARBAND")) * len(registry(script, "CASTS"))
        count = min(count, casts)
    else:
        # Every scenery process owns its own Cycles scene and GPU context.
        free = host.free_gpu_memory()
        if free is not None:
            print(f"Deep · {free:.1f} GiB of NVIDIA memory available", flush=True)
            count = min(count, free // 2)
    return max(1, int(count))


@contextmanager
def workspace(tools: Path, output: Path, blender: Path, group=None, *, selected=None, prior=None):
    """Publish a fresh Sculpt directory only after all requested exports succeed."""
    tools = tools.resolve()
    output = output.absolute()
    if output.exists() or output.is_symlink():
        raise FileExistsError(f"Preserving existing artwork in {output}. Choose a new directory.")
    groups = _groups(group)
    models = names(tools, group)
    if selected is not None:
        if not group or not selected or not selected <= models:
            raise ValueError("Invalid incremental model selection")
        models = selected
    expected = {name + ".fbx" for name in models} | {g + ".blend" for g in groups if g not in SCENERY}
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix=".figures-", dir=output.parent) as scratch:
        root = Path(scratch)
        scripts = root / "Tools"
        for source in sources(tools, group):
            target = scripts / source.relative_to(tools)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
        header = Path("Source/Quest/Grain.h")
        (root / header.parent).mkdir(parents=True)
        shutil.copyfile(tools.parent / header, root / header)
        # Only a verified, staged gallery may supply the other models.
        env = dict(os.environ, **host.home(root))
        for name in ("QUEST_FIGURE", "QUEST_SCULPT_MODE", "QUEST_SHARE", "QUEST_FINE", "QUEST_SAMPLES", "QUEST_COARSE"):
            env.pop(name, None)
        stage = root / "Art/Sculpt"
        if selected is not None:
            env["QUEST_FIGURE"] = ",".join(sorted(selected))
            if group not in SCENERY:
                stage.mkdir(parents=True)
                shutil.copyfile(prior, stage / (group + ".blend"))
                env["QUEST_SCULPT_MODE"] = "update"

        def run(library, share=""):
            home = root / f"Home-{library}-{share}"
            home.mkdir()
            command, options = host.politely([
                blender, "--background", "--factory-startup", "--disable-autoexec",
                "--python-exit-code", "1", "--python", scripts / _SCRIPTS[library]])
            start = time.monotonic()
            made = subprocess.run(command, env=dict(env, **host.home(home), QUEST_SHARE=share), text=True,
                                  errors="replace", stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **options)
            took = time.monotonic() - start
            return made, f"Building {library} {share} took {took:.1f} s\n{made.stdout}"

        yield run
        if selected is not None and group not in SCENERY:
            # Blender may back up the private input when saving the refreshed gallery.
            (stage / (group + ".blend1")).unlink(missing_ok=True)
        actual = {p.name for p in stage.iterdir()}
        if actual != expected:
            raise RuntimeError(f"Missing or unexpected model exports {sorted(expected ^ actual)}")
        for path in stage.iterdir():
            if path.stat().st_size < 1024:
                raise RuntimeError(f"Empty or truncated model export {path.name}")
            if path.suffix == ".fbx":
                with path.open("rb") as stream:
                    if stream.read(18) != b"Kaydara FBX Binary":
                        raise RuntimeError(f"Invalid FBX export {path.name}")
        stage.rename(output)


def submit(pool, count, run, library, out):
    """Start the shares now. Wait and join outside the process pool."""
    # Only numbered shares write partial libraries that require a join.
    parts = [str(i) for i in range(count)] if count > 1 else [""]
    pending = [pool.submit(run, library, share) for share in parts]

    def finish():
        results = [job.result() for job in pending]
        if count > 1 and library not in SCENERY and not any(made.returncode for made, _ in results):
            results.append(pool.submit(run, library, "join").result())
        for _, text in results:
            print(text, file=out, flush=True)
        for made, _ in results:
            made.check_returncode()

    return finish


def build(tools: Path, output: Path, blender: Path, group=None, *, log=None) -> None:
    machine = host.capacity()
    limit = jobs(machine)
    with workspace(tools, output, blender, group) as run, ThreadPoolExecutor(limit) as pool, \
            (log.open("w") if log else nullcontext(sys.stdout)) as out:
        for library in _groups(group):
            finish = submit(pool, shares(tools, library, limit, machine), run, library, out)
            finish()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="New directory for Blender projects and FBX files")
    parser.add_argument("--group", choices=GROUPS)
    parser.add_argument("--blender", type=Path, default=host.BLENDER)
    args = parser.parse_args()
    build(Path(__file__).resolve().parent, args.output, args.blender, args.group)
