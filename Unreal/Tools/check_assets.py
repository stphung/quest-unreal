"""Validate every generated asset in Unreal and prove that each rule ran.

  python3 -B Unreal/Tools/check_assets.py                    this checkout
  python3 -B Unreal/Tools/check_assets.py --project FOLDER   another copy, such as a test fixture

Unreal can exit cleanly without running a rule, so the exit status alone proves
nothing. This compares its report with the assets that the build should make.
"""
import json
from pathlib import Path

REPORT = "Saved/AssetReport.json"
# The stock check that finds references to missing packages covers every asset.
REFERENCES = "AssetValidator_AssetReferenceRestrictions"
RULES = {"Deep": "QuestSceneryValidator", "Impacts": "QuestEffectValidator", "Figures": "QuestFigureValidator",
         "Legends": "QuestFigureValidator", "Motion": "QuestMotionValidator"}
SURFACES = {name: "QuestSceneryValidator" for name in
            ("T_", "M_Deep", "M_Defeat", "M_Company", "M_Meadow", "M_Verge", "M_Flurry", "M_Vision", "M_Hide", "M_Squall")}
SURFACES["M_Flame"] = "QuestEffectValidator"
SURFACES["M_Whitecaps"] = "QuestEffectValidator"


def expected():
    """Each package that the art build installs and the validators that must have checked it."""
    import build_art
    import landmarks
    outputs = [path for group in build_art.figures.GROUPS for name in build_art.figures.names(build_art.TOOLS, group)
               for path in build_art.packages(name)]
    outputs += [*build_art.MOTION, *(Path("Content") / (name + ".uasset") for name in build_art.SURFACES)]
    result = {}
    for path in outputs:
        name = path.relative_to("Content").with_suffix("")
        package = "/Game/" + name.as_posix()
        rule = RULES.get(name.parts[0])
        if package in landmarks.HEADS:
            rule = "QuestFigureValidator"
        # Quest surface parents and textures live at /Game. Template subfolders
        # use the same T_ naming convention but have their own material graphs.
        if len(name.parts) == 1:
            rule = next((r for start, r in SURFACES.items() if name.name.startswith(start)), None)
        if name.name.endswith("_Skeleton"):
            rule = None
        result[package] = {REFERENCES, rule} - {None}
    return result


def problems(wanted, report):
    """What the run failed to prove, then what it found wrong."""
    if not report:
        return ["Unreal validated no assets"]
    lost = sorted(set(wanted) - set(report))
    found = [f"{len(lost)} assets are missing, such as {lost[0]}. Run ./Unreal/play.sh --build"] if lost else []
    skipped = {}
    for name, entry in sorted(report.items()):
        # A stock failure ends the validation of that asset before Quest's own rules.
        if not entry["valid"]:
            found += entry["errors"] or [f"{name} returned no result"]
            continue
        for rule in wanted.get(name, set()) - set(entry["validators"]):
            skipped.setdefault(rule, []).append(name)
    found += [f"{rule} did not check {len(names)} assets, such as {names[0]}" for rule, names in sorted(skipped.items())]
    return found


def check(project):
    import build_art
    report = project / REPORT
    # An old report must never be read as the result of this run.
    report.unlink(missing_ok=True)
    report.parent.mkdir(exist_ok=True)
    log = project / "Saved/AssetReport.log"
    failure = None
    try:
        batch = build_art.validation_batch(build_art.host.capacity(), 1)
        # The concurrent editor test can refresh the shared registry. Two
        # writers would race to rename the same CachedAssetRegistry .bin.tmp.
        build_art.editor(project, log, "-run=pythonscript", "-script=" + Path(__file__).resolve().as_posix(),
                         "-NoAssetRegistryCacheWrite", f"-QuestAuditBatch={batch}")
    except RuntimeError as error:
        failure = str(error)
    entries = json.loads(report.read_text(encoding="utf-8")) if report.is_file() else None
    if entries is None:
        return None, [failure or f"Unreal wrote no report. See {log}"]
    # Unreal also exits with an error after it reports a broken asset. Name the asset first.
    return entries, problems(expected(), entries) or ([failure] if failure else [])


def main():
    import argparse
    from collections import Counter

    import host
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--project", type=Path, default=Path(__file__).resolve().parents[1])
    entries, faults = check(parser.parse_args().project.resolve())
    for entry in (entries or {}).values():
        for warning in entry["warnings"]:
            print("REVIEW  " + warning)
    counts = Counter(rule for entry in (entries or {}).values() for rule in entry["validators"])
    for rule, count in sorted(counts.items()):
        print(f"{count:>5}  {rule}")
    if faults:
        raise SystemExit("\n".join(["Asset validation failed", *faults]))
    print(f"Unreal validated {len(entries)} assets")


def report():
    """Inside Unreal. init_unreal.py has already loaded and registered the rules."""
    import validate_scenery
    file = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / REPORT
    system = unreal.SystemLibrary
    _, _, options = system.parse_command_line(system.get_command_line())
    batch = int(options.get("QuestAuditBatch", "1"))
    entries = validate_scenery.validate(validate_scenery.packages("/Game"), batch=batch)
    file.write_text(json.dumps(entries, indent=1), encoding="utf-8")


if __name__ == "__main__":
    try:
        import unreal
    except ModuleNotFoundError:
        main()
    else:
        report()
