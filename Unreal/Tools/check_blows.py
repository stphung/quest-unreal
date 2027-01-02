#!/usr/bin/env python3
"""Prove that both hands get where a blow needs them, without Unreal.

Strikes every blow with every weapon at low and high targets, for both heroes and
with the wrist at three places. Runs the game's RowanMotion.cpp and Anatomy.h, and
the lines of Meadow.cpp that aim a blow. check_strikes.py can't see a hand that falls
short, because the game puts the weapon wherever that hand got to. Add --table to
read every blow.
"""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import host

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parent / "Source/Quest"
# Where each part of a blow begins in AMeadowHUD::Pose, and the line that it stops before.
PARTS = {
    "aim": ("    // Aim through the opponent's guard", "    const float Flinch = "),
    # The study already supplies the wrist for each grip. Stop before scene-only reaches.
    "body": ("    const double Shift = 6 * Share", "        if ((Fitted && FitArms) || SpearCross)",
             "        if (Fitted && FitArms)", "    FVector ScenePalm = "),
    "blade": ("    const double Blade = FMath::Lerp(", "    if (OnBack && Holster > 0)"),
    "ground": ("    if (HitTime < 1.08 && Holster == 0", "    const double RodAngle ="),
    "sword": ("    const double ReachLow = ", "    if (LedHands)",
              "    const bool Cross = Gesture.Move", "    const bool NativeGuard =",
              "    const double GripLoad = ", "    if (NativeGuard && Carrying < 1.)",
              "    const double FollowArm = ", "    const FVector Hand = FMath::Lerp(FittedHand"),
    "guide": ("    double GuardOut = Leaving", "    Free = FMath::Lerp(Free, Origin +"),
    "free": ("    const double Guard = 1 - FMath::SmoothStep", "    const bool AwayFromCombat =",
             "    FVector Free =\n", "    const double Support = !TwoHands",
             "    auto LeftWrist = FRotator", "    if (Acting && Staged->Reach > 0.)\n    {\n        const FVector Over"),
}


def between(text, first, last):
    if text.count(first) != 1 or last not in text.split(first)[1]:
        sys.exit(f"Meadow.cpp no longer has one {first.strip()!r} before {last.strip()!r}. Update PARTS in check_blows.py.")
    return first + text.split(first)[1].split(last)[0]


def main():
    text = (SOURCE / "Meadow.cpp").read_text(encoding="utf-8")
    with TemporaryDirectory(prefix="quest-blows-") as folder:
        folder = Path(folder)
        (folder / "CoreMinimal.h").write_text("#pragma once\n")
        tailor = (SOURCE / "Tailor.cpp").read_text(encoding="utf-8")
        (folder / "blow_hand.inc").write_text(between(tailor, "FVector Physique::Hand(", "\nnamespace"), encoding="utf-8")
        for name, marks in PARTS.items():
            parts = [between(text, *marks[i:i + 2]) for i in range(0, len(marks), 2)]
            (folder / f"blow_{name}.inc").write_text("".join(parts), encoding="utf-8")
        study = host.compile_cpp(HERE / "blow_study.cpp", folder / "blow_study", "-std=c++20", f"-I{folder}", f"-I{SOURCE}")
        return subprocess.run([str(study), *sys.argv[1:]]).returncode


if __name__ == "__main__":
    sys.exit(main())
