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


def _registry(path, variable):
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
        mercs, grades, faces = (_registry(tools / "warband.py", table) for table in ("WARBAND", "GRADES", "FACES"))
        result.update(f"Merc{who}{grade}{face}" for who in mercs for grade in grades for face in faces)
    if "Deep" in groups:
        result.update(runpy.run_path(str(tools / "deep_set.py"))["names"]())
    if "Bestiary" in groups:
        base = _registry(tools / "bestiary.py", "models")
        special = _registry(tools / "bestiary/finales.py", "FIGURES")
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


def jobs() -> int:
    """Budget 3 GiB per process across the whole generation stage."""
    return host.process_limit("QUEST_BLENDER_JOBS", int(host.memory() // 3))


@contextmanager
def workspace(tools: Path, output: Path, blender: Path, group=None):
    """Publish a fresh Sculpt directory only after all requested exports succeed."""
    tools = tools.resolve()
    output = output.absolute()
    if output.exists() or output.is_symlink():
        raise FileExistsError(f"Preserving existing artwork in {output}. Choose a new directory.")
    groups = _groups(group)
    expected = {name + ".fbx" for name in names(tools, group)} | {g + ".blend" for g in groups if g not in SCENERY}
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
        # Never inherit an artist's incremental selection or open a source .blend.
        env = dict(os.environ, **host.home(root))
        env.pop("QUEST_FIGURE", None)
        env.pop("QUEST_SCULPT_MODE", None)
        env.pop("QUEST_SHARE", None)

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
        stage = root / "Art/Sculpt"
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


def submit(pool, limit, run, library, out):
    """Start the shares now. Wait and join outside the process pool."""
    count = limit if library == "Bestiary" else 1
    if library in ("Deep", "Warband"):
        count = max(1, min(limit, int(host.memory() // 4)))
    if library == "Warband":
        count = min(count, 10)  # Five classes on two heroes, one cast per claim.
    # Only numbered shares write partial libraries that require a join.
    shares = [str(i) for i in range(count)] if count > 1 else [""]
    pending = [pool.submit(run, library, share) for share in shares]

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
    limit = jobs()
    with workspace(tools, output, blender, group) as run, ThreadPoolExecutor(limit) as pool, \
            (log.open("w") if log else nullcontext(sys.stdout)) as out:
        for library in _groups(group):
            finish = submit(pool, limit, run, library, out)
            finish()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="New directory for Blender projects and FBX files")
    parser.add_argument("--group", choices=GROUPS)
    parser.add_argument("--blender", type=Path, default=host.BLENDER)
    args = parser.parse_args()
    build(Path(__file__).resolve().parent, args.output, args.blender, args.group)
