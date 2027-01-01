"""Which model builders and shared helpers can affect each Blender export."""
from __future__ import annotations

import ast
from contextlib import contextmanager
from contextvars import ContextVar
from functools import lru_cache
from hashlib import sha256
import json
from pathlib import Path
import re
import runpy
import sys
import tempfile

import build_figures


def key(values):
    return sha256(json.dumps(values, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


@lru_cache(maxsize=512)
def imports(path, checksum):
    """Local imports, including imports inside builders and their relative packages."""
    tree = ast.parse(path.read_bytes(), filename=str(path))
    names = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.ImportFrom):
            if node.level > len(path.parents):
                return None
            package = path.parents[node.level - 1] if node.level else None
            base = Path(*(node.module or "").split("."))
            for part in [base, *(base / a.name for a in node.names)]:
                names.add((package / part if package else part).with_suffix(".py") if part.name else part)
        elif isinstance(node, ast.Import):
            names.update(Path(*a.name.split(".")).with_suffix(".py") for a in node.names)
        elif isinstance(node, ast.Call) and getattr(node.func, "id", "") == "spec_from_file_location":
            # The Captain borrows Rowan's head via a module loaded by filename.
            target = node.args[1] if len(node.args) > 1 else None
            if (not isinstance(target, ast.Call) or getattr(target.func, "attr", "") != "with_name"
                    or len(target.args) != 1 or not isinstance(target.args[0], ast.Constant)):
                return None
            names.add(path.with_name(target.args[0].value))
        elif isinstance(node, ast.Call) and (getattr(node.func, "id", "") in ("__import__", "exec", "eval")
                                             or getattr(node.func, "attr", "") in ("import_module", "run_path")):
            return None
    return names


def dependencies(tools, sources, roots):
    """Follow the selected builder modules. Unknown dynamic imports require the full library."""
    wanted = set()
    pending = list(roots)
    while pending:
        path = pending.pop()
        if path in wanted:
            continue
        if path not in sources:
            return set(sources)
        wanted.add(path)
        edges = imports(path, sources[path])
        if edges is None:
            return set(sources)
        pending.extend(tools / p for p in edges if tools / p in sources)
    return wanted


@lru_cache(maxsize=8)
def monsters(script, checksum, finales, final_checksum):
    """Keep registry order (the gallery layout) shared, but a builder call belongs to its model."""
    tree = ast.parse(script.read_bytes())
    table = next(node.value for node in tree.body if isinstance(node, ast.Assign)
                 and getattr(node.targets[0], "id", "") == "models")
    makers = dict(zip(map(ast.literal_eval, table.keys), table.values))
    table.values = [ast.Constant(None) for _ in makers]
    original = {name: name for name in makers}
    extra = next(node.value for node in ast.parse(finales.read_bytes()).body if isinstance(node, ast.Assign)
                 and getattr(node.targets[0], "id", "") == "FIGURES")
    outfits = {ast.literal_eval(k): ast.literal_eval(v.elts[0]) for k, v in zip(extra.keys, extra.values)}
    original.update(outfits)
    choices = {}
    for name, base in original.items():
        call = makers[base]
        owners = {node.id for node in ast.walk(call) if isinstance(node, ast.Name) and node.id != "partial"}
        if name in outfits:
            owners.add("finales")
        choices[name] = (ast.dump(call), owners)
    return key(ast.dump(tree)), choices


_analysis = ContextVar("model_analysis", default=None)


@contextmanager
def reuse_analysis(path):
    """Cache just the dependency analysis for the latest set of model builders.

    The caller still discovers the model names, walks sources and hashes their
    contents every time. Only a normal build uses this optional local file.
    """
    if path is None or path.is_symlink():
        yield
        return
    try:
        saved = json.loads(path.read_text()) if path.is_file() else {}
    except (OSError, ValueError):
        saved = {}
    version = key([sys.version, *(sha256(Path(m).read_bytes()).hexdigest()
                                  for m in (__file__, build_figures.__file__))])
    fresh = {}
    token = _analysis.set((version, saved if isinstance(saved, dict) else {}, fresh))
    try:
        yield
    finally:
        _analysis.reset(token)
    if fresh and fresh != saved:
        try:
            path.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=path.parent) as folder:
                draft = Path(folder) / path.name
                draft.write_text(json.dumps(fresh, sort_keys=True))
                draft.replace(path)
        except OSError:
            pass  # An unwritable cache only costs another scan next time.


def model_keys(group, names, tools, inputs):
    memo = _analysis.get()
    if memo is None:
        return analyze(group, names, tools, inputs)
    version, saved, fresh = memo
    entry = saved.get(group)
    models = entry.get("models") if isinstance(entry, dict) else None
    if (isinstance(models, dict) and set(models) == set(names)
            and entry.get("digest") == key((version, group, names, inputs, models))):
        fresh[group] = entry
        return models
    models = analyze(group, names, tools, inputs)
    fresh[group] = {"digest": key((version, group, names, inputs, models)), "models": models}
    return models


def analyze(group, names, tools, inputs):
    """Split only known independent inputs. Every unclassified source remains shared."""
    common = inputs.copy()
    sources = {tools.parent / name: value for name, value in inputs.items() if name.startswith("Tools/")}
    local = set()
    selected = {}
    calls = {}
    if group in ("Deep", "Bestiary"):
        folder = tools / ("deepset" if group == "Deep" else "bestiary")
        local = {p for p in sources if p.parent == folder and p.name != "__init__.py"}
        if group == "Deep":
            registry = runpy.run_path(str(tools / "deep_set.py"))
            for module, layers in registry["TIERS"].items():
                for layer in layers:
                    for suffix in (*registry["ROOMS"], None):
                        name = f"DeepHall{layer:02}{suffix}" if suffix else f"DeepFar{layer:02}"
                        selected[name] = {module, "root"}
            for name, (module, *_) in registry["PIECES"].items():
                selected[name] = {module}
            shared = {"studio", "sdf"}
        else:
            script, finales = tools / "bestiary.py", folder / "finales.py"
            common["Tools/bestiary.py"], choices = monsters(script, sources[script], finales, sources[finales])
            for name, (call, owners) in choices.items():
                calls[name], selected[name] = call, owners
            shared = {"skin"}
        by_builder = {}
        for name, modules in selected.items():
            roots = frozenset(folder / (module + ".py") for module in modules | shared)
            if roots not in by_builder:
                by_builder[roots] = dependencies(tools, sources, roots)
            selected[name] = by_builder[roots]
    elif group == "Meadow":
        local = {tools / f"{s}.py" for s in ("captain", "aspen", "rowan", "meadow_beasts")}
        for name in names:
            script = name.lower() if name in ("Aspen", "Rowan", "Captain") else "meadow_beasts"
            selected[name] = dependencies(tools, sources, [tools / (script + ".py")])
    elif group == "Warband":
        registry = tools / "warband.py"
        classes = build_figures.registry(registry, "WARBAND")
        casts = build_figures.registry(registry, "CASTS")
        grades = build_figures.registry(registry, "GRADES")
        for cls in classes:
            outfit = tools / "company" / (cls.lower() + ".py")
            for hero, faces in casts.items():
                # company/wearer.py imports the cast's head by name.
                head = tools / (hero.lower() + ".py")
                local.update((outfit, head))
                for face in ast.literal_eval(faces):
                    for grade in grades:
                        selected[f"Merc{cls}{grade}{face}"] = {outfit, head}
    # A new model or an unexpected registry layout cannot inherit an unrelated key.
    if not local or not local <= sources.keys() or set(selected) != set(names):
        return dict.fromkeys(names, key(inputs))
    local.intersection_update(set().union(*selected.values()))
    for path in local:
        common.pop(path.relative_to(tools.parent).as_posix())
    shared_key = key(common)
    return {name: key((shared_key, calls.get(name), [(p.relative_to(tools).as_posix(), sources[p])
                                                     for p in sorted(local & selected[name])]))
            for name in names}


@lru_cache(maxsize=8)
def figure_driver_key(source):
    """The worker budget and command-line wrapper do not shape any model."""
    return key([ast.dump(n) for n in ast.parse(source).body
                if not isinstance(n, ast.FunctionDef) or n.name not in ("jobs", "shares", "main")])


@lru_cache(maxsize=16)
def driver_keys(source):
    """Keep the code that creates each output. Job limits and diagnostic text are independent."""
    tree = ast.parse(source)
    stages = {name: [] for name in ("Export", "Import", "Motion", "Armory", "Paint", "Materials")}
    common = []
    editor = ("Import", "Motion", "Materials", "Armory")
    functions = {"motion_sources": ("Motion",), "packages": ("Import", "Motion"),
                 "import_assets": ("Import", "Materials"), "editor": editor, "staging_project": editor,
                 "import_key": ("Import", "Motion")}
    # These functions choose when to run a transformation or where to store its result.
    # Unknown functions stay shared so a new transformation cannot silently escape the key.
    operations = {"worker_plan", "importers", "readers", "validation_batch", "main", "explain", "requests",
                  "reason", "inventory", "inspect", "snapshot", "file_checks", "plan", "scope", "selection",
                  "load_manifest", "seed_gallery", "seed_checkout", "shared_bases", "publish", "share_exports",
                  "run", "build", "update_dependents", "replacements"}
    patterns = {"MATERIAL_SOURCES": r"[A-Za-z0-9_]+\.(?:h|cpp)", "SHADERS": r"[A-Za-z0-9_]+\.ush",
                "SURFACES": r"[A-Za-z0-9_]+(?:/[A-Za-z0-9_]+)*"}
    for node in ast.walk(tree):
        # A change in the wording of a message cannot affect an export.
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id == "print":
            for arg in node.args:
                if isinstance(arg, ast.Constant) and isinstance(arg.value, str):
                    arg.value = ""
                elif isinstance(arg, ast.JoinedStr):
                    for part in arg.values:
                        if isinstance(part, ast.Constant):
                            part.value = ""
    for node in tree.body:
        targets = None
        if isinstance(node, ast.FunctionDef):
            if node.name in operations:
                continue
            targets = functions.get(node.name)
            if node.name == "staging_project":
                # Reference landmarks are read only by Data Validation. Staging them beside the
                # validator doesn't change the assets. Keep every other staged input in the key.
                copy = ast.parse("""for name in (*MATERIALS, *IMPORTERS, "validate_scenery.py", "landmarks.py"):
    shutil.copy2(TOOLS / name, stage / "Tools")""").body[0]
                for loop in node.body:
                    if isinstance(loop, ast.For) and ast.dump(loop) == ast.dump(copy):
                        loop.iter.elts.pop()
        elif isinstance(node, ast.Assign) and len(node.targets) == 1:
            name = getattr(node.targets[0], "id", "")
            if (name in patterns and isinstance(node.value, ast.Tuple)
                    and all(isinstance(item, ast.Constant) and isinstance(item.value, str)
                            and re.fullmatch(patterns[name], item.value) for item in node.value.elts)):
                targets = ("Materials",)
            elif name == "PAINT":
                targets = ("Paint", "Materials")
            elif name in ("MATERIALS", "IMPORTERS") and isinstance(node.value, ast.Tuple):
                targets = ("Materials",) if name == "MATERIALS" else ("Import", "Motion", "Materials")
        if targets is None:
            common.append(ast.dump(node))
        else:
            for name in targets:
                stages[name].append(ast.dump(node))
    base = key(common)
    return {name: key((base, name, body)) for name, body in stages.items()}
