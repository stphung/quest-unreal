"""Bake a private comparison project without changing the installed game or its art cache."""
import argparse
import math
from pathlib import Path
import shutil
import tempfile

import build_art
import build_motion
import check_hero_motion
import check_strikes
import check_travel
import host


def edges(log, shots):
    """Use the same fitted-edge test as the armory on each moving opponent."""
    cuts = {name: {} for name in shots if not name.endswith(("Cancel", "Miss"))}
    for kind, fields, line in check_strikes.measurements(log.read_text(errors="replace").splitlines()):
        if kind not in ("gesture", "edge"):
            continue
        name, frame, *values = fields
        if name not in cuts:
            continue
        if kind == "edge" and frame == "23":
            values = values[:6]
        elif kind == "gesture" and frame in ("22", "24"):
            values = values[11:14]
        else:
            continue
        data = tuple(map(float, values))
        if frame in cuts[name] or len(data) != (6 if kind == "edge" else 3) or not all(map(math.isfinite, data)):
            raise ValueError(f"Invalid edge sample in {line}")
        cuts[name][frame] = data
    errors = {}
    for name, samples in cuts.items():
        if set(samples) != {"22", "23", "24"}:
            raise ValueError(f"Missing edge or tip travel for {name} in {log}")
        edge = samples["23"]
        errors[name] = check_strikes.cutting_angle(samples["22"], samples["24"], edge[:3], edge[3:], False)
    return errors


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
    parser.add_argument("--cut", type=Path, help="local SOMA cleave bone tracks, 70 keys at 30 Hz")
    parser.add_argument("--sample", type=Path, help="local Game Animation Sample 5.9 project directory")
    args = parser.parse_args()
    root = build_art.ROOT
    studies = root / "Saved/MotionStudies"
    studies.mkdir(parents=True, exist_ok=True)
    # Keep the game copy for matched playtests. Staged source packages and
    # the experimental plugin never enter the project used for playback.
    review = Path(tempfile.mkdtemp(prefix="Review-", dir=studies))
    print(f"Private motion study in {review}", flush=True)
    build_art.staging_project(review)
    shutil.copytree(root / "Content", review / "Content", dirs_exist_ok=True,
                    ignore=lambda path, names: {"Motion"} if Path(path) == root / "Content" else set())
    with tempfile.TemporaryDirectory(prefix="Bake-", dir=studies) as folder:
        stage = Path(folder)
        build_art.staging_project(stage)
        build_motion.bake(stage, root, review, build_art.TOOLS, build_art.packages, build_art.editor,
                          cut=args.cut, sample=args.sample)
        for package in build_motion.MOTION:
            (review / package).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(stage / package, review / package)
    if (check_travel.TAKES / "Trail.json").exists():
        failures = walk(review)
    else:
        failures = ["Walk untested. Record the shared route with record.py --journey."]
    shots = check_hero_motion.outfits()
    check_hero_motion.rehearse(review, shots)
    errors = edges(review / "Saved/ArtReview/MotionCut.log", shots)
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
