"""Bake a private comparison project without changing the installed game or its art cache."""
import argparse
from pathlib import Path
import shutil
import tempfile

import build_art
import build_motion
import check_hero_motion
import check_strikes
import check_travel
import host
import kimodo_take


def walk(project):
    failures = []
    for figure in ("female", "male"):
        log = check_travel.run("Trail", host.free_port(), figure, project=project)
        try:
            check_travel.check("Trail", log)
        except AssertionError as exc:
            failures.append(f"{figure} walk failed {exc} in {log}")
    return failures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cut", type=Path, help="local neutral SOMA cleave with .prompt.json, 70 keys at 30 Hz")
    parser.add_argument("--sample", type=Path, help="local Game Animation Sample 5.9 project directory")
    args = parser.parse_args()
    if args.cut:
        try:
            record = kimodo_take.validate(args.cut)
        except (OSError, ValueError) as error:
            parser.error(str(error))
        if (record["skeleton"], record["frames"], record["fps"]) != ("soma_neutral", 70, 30):
            parser.error("--cut requires soma_neutral with 70 keys at 30 Hz")
    root = build_art.ROOT
    studies = root / "Saved/MotionStudies"
    studies.mkdir(parents=True, exist_ok=True)
    # Keep the installed heads, mannequin bodies and garment fitting assets.
    # Only movement packages are replaced during the private study.
    review = Path(tempfile.mkdtemp(prefix="Review-", dir=studies))
    print(f"Private motion study in {review}", flush=True)
    build_art.staging_project(review)
    excluded = {root / "Content/Motion"}
    shutil.copytree(root / "Content", review / "Content", dirs_exist_ok=True,
                    ignore=lambda path, names: {name for name in names if Path(path) / name in excluded})
    with tempfile.TemporaryDirectory(prefix="Bake-", dir=studies) as folder:
        stage = Path(folder)
        build_art.staging_project(stage)
        build_motion.bake_tracks(stage, root, review, build_art.TOOLS, build_art.packages, build_art.editor,
                                 cut=args.cut, sample=args.sample)
        for package in build_motion.TRACKS:
            (review / package).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(stage / package, review / package)
    if (check_travel.TAKES / "Trail.json").exists():
        failures = walk(review)
    else:
        failures = ["Walk untested. Record the shared route with record.py --journey."]
    shots = check_hero_motion.outfits()
    check_hero_motion.rehearse(review, shots)
    errors = check_hero_motion.edges(review / "Saved/ArtReview/MotionCut.log", shots)
    for name, error in errors.items():
        print(f"{name} cut edge error {error:.2f} degrees")
    print(f"Review both heroes in {review / 'Quest.uproject'}")
    failed = sum(angle > check_strikes.MAX_EDGE_DEGREES for angle in errors.values())
    if failed:
        failures.append(f"Hold this cut. {failed}/{len(errors)} contacts exceed the "
                        f"{check_strikes.MAX_EDGE_DEGREES} degree edge limit.")
    if failures:
        raise SystemExit("\n".join(failures))


if __name__ == "__main__":
    main()
