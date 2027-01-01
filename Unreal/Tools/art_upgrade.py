"""Read-only compatibility with art keys before Cleave and hero socket generation.

Recompute the complete old keys from today's sources and tool versions. Never use an
entry's diagnostic inputs.json to decide whether to trust it. Only the reviewed pairs
of old and new drivers below have equivalent full exports. A later change falls back
to the ordinary build. Retire this reader once the older caches have aged out.
"""
from hashlib import sha256
from pathlib import Path

from art_cache import digest
import model_inputs

# Shared driver fingerprints for d0eee67 and c7fc711. ast.dump omitted empty
# lists starting with 3.13, and 3.12 added type_params.
DRIVERS = (
    # Python 3.15 emits a different AST for the same two reviewed sources.
    "1483b9b2e74b024f45c1940574cec33d8ac76bf484bc539040988d6b9d5b4cd1",
    "d515098f056b9bcb66982df986b252c159c38280a24af688745d55dd379a1cef",
    "686a63145c059b2f7da34af51d4b4285b3182b116e3349abf676ecf9fc40fa0a",
    "3a8fc3ec46ff9994b363a1a9d7ab24b985410d3e0757ebe9b359f9433281b79a",
    "19e8ead10cb436b3afcb8e181f6b02fed49e1cd17e7db8db6190dffa95d6dce4",
    "e4520536baee54d8e102a24a26fe2d239b7c9aa3f0d43251315b906ac308fae1",
    "c0b7568580b6c8cc9dc30c0e9383702d54e43500693de97ee382cbf781ee9903",
    "f75c3a7ca52ad5366920b44237b6fd5170ddb06e53c11be71fca7a6270c26c1b",
)

# Full-library behavior is unchanged. Only these versions gained a subset path.
CURRENT = "740e0188bf051abb86331f586583e6b1eaf6a1a27c6349d59aaac64aae0efa74"
EXPORTERS = {
    "Tools/bestiary.py": ("ec3b005a28cb203181322765ad25553ebf8970c45c5851e16a36ceb87d7bba47",
                          "450f2a47f558c3bd0b7f58e81081d60807dbb57a33a905b9309e804780ae341f"),
    "Tools/build_figures.py": ("d8c75dc5f311b5e6ee7daaa449d8395fdb1b087716f9635abd7b326a0df798fe",
                               "b1c5fedb280b49f904e64b32338875226314c17a1841932f8bed24ba618daae1"),
    "Tools/sculpt.py": ("5da91f33633a526e25fc81d327c30e7c46c9dc8026f7a3e2d862f5a49bae1205",
                        "5bcd5ec7e7eafc10227bad390685b4964322f659bd9cd78131a399c8dd92f30e"),
    "Tools/warband.py": ("d9e1679a7da5224069aa3e760b73198c0b6298ad1b1dcf44d4f5e99c5cead447",
                         "fed1e8091b5d8092167076eb8ea3c357944114e9cbc7be189d23cd097a55746e"),
    "Tools/deep_set.py": ("b93e760b153992aada39d16154979263aa72a58ce3bee0bfe075b0993bc56d44",
                          "8d7e5594cefcbddac82c74724ea96a1ab0b978093fe120b388c3ad11addcb9e9"),
}


def fingerprint(driver, sources, *tools):
    h = sha256(driver.encode())
    for name in sorted(sources, key=Path):
        checksum = sources[name]
        h.update(name.encode() + b"\0" + checksum.encode())
    for version in tools:
        h.update(b"\0" + version.encode())
    return h.hexdigest()


# Only the two hero figures gained a skeleton socket. Other skeletal libraries can
# verify the previous importer result. Any edit to that importer disables this alias.
SOCKET_IMPORT = "2aa9ac82349924ae30db61bac1bce6196746c195d5a52baa8ddbfdc93337ee6a"
BEFORE_SOCKET = "7e388bbc248514fcbd9621f6543a0caa07ce4463dbac8f1529145c30fdfa415f"


def keys(steps, tools):
    result = {}
    # Rebuild the previous key from current, trusted sources and tool settings.
    # Include the full export key so the alias cannot hide a changed model.
    compatible = {s.name for s in steps if s.name in ("Import Bestiary", "Import Warband", "Import StormLeviathan")
                  and s.inputs.get("Tools/import_sculpts.py") == SOCKET_IMPORT
                  and not any(p.stem in ("Aspen", "Rowan") for p in s.outputs)}
    for step in steps:
        if step.name in compatible:
            inputs = dict(step.inputs)
            source = inputs.pop(step.name.removeprefix("Import "))
            inputs["Tools/import_sculpts.py"] = BEFORE_SOCKET
            key = sha256((source + "\0" + model_inputs.key(inputs)).encode()).hexdigest()
            result[step.name] = [key]
    if digest(tools / "build_art.py") != CURRENT:
        return result
    # Old builds fingerprinted the raw file, including the worker limits. The
    # new syntax fingerprint can differ between Python versions.
    figures = digest(tools / "build_figures.py")
    for driver in DRIVERS:
        old = {}
        for step in steps:
            name, inputs = step.name, step.inputs
            if not inputs or name in ("Motion", "Import Meadow"):
                continue
            files = {p: value for p, value in inputs.items() if "/" in p or p == "Quest.uproject"}
            if step.name in compatible:
                files["Tools/import_sculpts.py"] = BEFORE_SOCKET
            if "Tools/build_figures.py" in files:
                files["Tools/build_figures.py"] = figures
            for path, (current, previous) in EXPORTERS.items():
                if files.get(path) == current:
                    files[path] = previous
            if step.models:
                old[name] = fingerprint(driver, files, inputs["Blender"])
            elif step.importer:
                group = name.removeprefix("Import ")
                if group not in old:
                    continue
                if group in ("Meadow", "Warband"):
                    files["Tools/build_figures.py"] = EXPORTERS["Tools/build_figures.py"][1]
                    importer = fingerprint(driver, files, inputs["Blender"], inputs["Unreal"])
                    old[name] = sha256((old[group] + "\0" + importer).encode()).hexdigest()
                else:
                    files.pop("Tools/figure_fbx.py")
                    old[name] = fingerprint(driver, files, old[group], inputs["Unreal"])
            elif name == "Paint":
                old[name] = fingerprint(driver, files, inputs["Compiler"])
            elif name == "Armory":
                old[name] = fingerprint(driver, files, inputs["MeadowExport"], inputs["Unreal"], inputs["Blender"])
            elif name == "Motion" and "Import Meadow" in old:
                old[name] = fingerprint(driver, files, old["Import Meadow"], inputs["Unreal"])
        for name, k in old.items():
            result.setdefault(name, []).append(k)
    return result
