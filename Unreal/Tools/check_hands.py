#!/usr/bin/env python3
"""Prove that both heroes' hands bend like hands, without Unreal.

Builds the game's own Hand.h into hand_study.cpp and puts the skin under each
kind of glove through every pose, between poses, and around every shaft
that a hero holds. The forearms from Blender have to end where these hands
begin. Add --all to see every measure, or --dense to check every percentage
point between poses.
"""
import ast
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

import host
import landmarks

HERE = Path(__file__).resolve().parent


def bodies():
    """The measures of each hand in Tailor.cpp, and the wrists for which each body is made."""
    game = (HERE.parent / "Source/Quest/Tailor.cpp").read_text(encoding="utf-8")
    line = re.search(r"static const Hand::Build ([^;]+);", game)[1]
    builds = re.findall(r"(\w+)\s*\{([^}]+)\}", line)
    if not {"Rowan", "Aspen"} <= {name for name, _ in builds}:
        raise ValueError("Missing hand measurements in Tailor.cpp")
    for name, numbers in builds:
        body = (HERE / f"{name.lower()}.py").read_text(encoding="utf-8")
        heels = ast.literal_eval(re.search(r"\bheels=(\{.*?\})", body)[1])
        radii = ast.literal_eval(re.search(r"\bguard_radii=(\(.*?\))", body)[1])
        landmarks.wrists(name, heels)
        values = [*numbers.split(","), *heels[-1], *heels[1], *radii]
        if len(values) != 16:
            raise ValueError(f"Check the palm, wrists and guard radii for {name}")
        yield name
        yield from (str(float(x)) for x in values)


def fittings(folder, game=HERE.parent / "Source/Quest", *, reference=landmarks.HEROES):
    """Compile the actual rest measurements and stow calculation with identity transforms."""
    def fragment(file, pattern):
        match = re.search(pattern, (game / file).read_text(encoding="utf-8"), re.S)
        if not match:
            raise ValueError(f"Cannot find the fitting code in {file} ({pattern})")
        return match[0]

    # Both support headers are plain C++. Use their vectors in place of UE's.
    # Keep the member order from Physique.h and evaluate the fitted positions,
    # so a changed reach or sling also moves the measured hook.
    code = r"""
#include "Hand.h"
#include "Cloth.h"
#include <cstdio>
using TCHAR = char;
using FVector = Hand::Vec;
#define FVector(...) Hand::Vec{__VA_ARGS__}
#define TEXT(s) s
namespace FMath { double Abs(double x) { return std::abs(x); } }
enum class Figure { Rowan, Aspen };
struct Identity { FVector RotateVector(FVector p) const { return p; } };
struct Plate { bool worn; bool Worn() const { return worn; } };
struct Outfit { Plate Armor; };
"""
    code += fragment("Physique.h", r"struct Physique\s*\{.*?\n\};")
    code += fragment("Tailor.cpp", r"const Physique &Build\(Figure Body\).*?\n\}")
    code += fragment("Tailor.cpp", r"FVector Physique::Hand\(.*?\n\}")
    code += r"""
int main() {
    for (auto body : {Figure::Rowan, Figure::Aspen}) {
        const auto &Limbs = Build(body);
        auto emit = [&](const char *key, FVector p) {
            std::printf("%s %s %.8f %.8f %.8f\n", Limbs.Mesh, key, p.X, p.Y, p.Z);
        };
        emit("Chest", Limbs.Ribs);
        emit("Head", Limbs.Skull);
        emit("SwordArm", Limbs.SwordArm);
        emit("GuardArm", Limbs.GuardArm);
        emit("RearCalf", Limbs.Knee(false));
        emit("LeadCalf", Limbs.Knee(true));
        emit("RearFoot", Limbs.Ankle(false));
        emit("LeadFoot", Limbs.Ankle(true));
        const bool IsAspen = body == Figure::Aspen;
        for (bool OnBack : {false, true}) for (bool alternate : {false, true}) {
            const bool Great = OnBack && alternate, armored = !OnBack && alternate;
            const Outfit suit{{armored}};
            const Outfit *Appearance = &suit;
            const FVector Origin{}, Base{};
            const Identity Chest;
            const double Latched = 1.;
            const bool Spear = OnBack && !Great;
            const float ShaftLoad = Spear ? 1.f : 0.f;
"""
    for field in ("bool HipArmor ", "Cloth::Sling Strap", "FVector Hook ", "FVector Belt ", "FVector HookPoint"):
        line = fragment("Meadow.cpp", rf"const {field}[^;]+;")
        code += line.replace("FVector::ZeroVector", "FVector{}") + "\n"
    code += """
            emit(Great ? "GreatswordHook" : OnBack ? "BackHook" : armored ? "ArmoredHipHook" : "HipHook", HookPoint);
        }
    }
}
"""
    source = Path(folder) / "fittings.cpp"
    source.write_text(code, encoding="utf-8")
    study = host.compile_cpp(source, source.with_suffix(""), "-I", str(game))
    values = {name: {} for name in landmarks.HEROES}
    for line in subprocess.check_output([study], text=True).splitlines():
        body, key, *xyz = line.split()
        values[body][key] = tuple(map(float, xyz))
    for body, observed in values.items():
        landmarks.runtime(body, observed, reference)


def main():
    with TemporaryDirectory(prefix="quest-hands-") as folder:
        fittings(folder)
        study = host.compile_cpp(HERE / "hand_study.cpp", Path(folder) / "hand_study", "-Wall", "-Wextra", "-Werror")
        return subprocess.run([str(study), *bodies(), *sys.argv[1:]]).returncode


if __name__ == "__main__":
    sys.exit(main())
