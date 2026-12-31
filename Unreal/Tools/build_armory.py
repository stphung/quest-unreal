"""Inputs and export for the equipment portraits, independent of model generation."""
from hashlib import sha256
import subprocess

import host

ARMORY = ("Grain.h", "Forging.h", "Traveler.cpp", "Gloves.cpp", "Gloves.h", "Hand.h", "Tailor.cpp",
          "MeadowMesh.h", "Physique.h", "Armory.h", "Bestiary.h")


def armory_entry(path):
    """Only ignore gameplay after the known unconditional exit from -QuestArmory."""
    source = path.read_bytes()
    dispatch = b'''    const bool Parts = FParse::Param(FCommandLine::Get(), TEXT("QuestDepartureParts"));
    if (Parts || FParse::Param(FCommandLine::Get(), TEXT("QuestArmory")))
    {
        const bool Saved = Parts ? Meadow::Armory::ExportDepartureParts() : Meadow::Armory::Export();
        FPlatformMisc::RequestExitWithStatus(false, Saved ? 0 : 1);
        return;
    }
#endif
'''
    # Include all setup before the return. Any unfamiliar or duplicate route
    # falls back to the complete translation unit under a separate key.
    before, match, _ = source.partition(dispatch)
    if (match and source.count(b"QuestArmory") == source.count(b"Armory::Export(") == 1
            and b"void AMeadowHUD::BeginPlay()" in before and source.count(b"AMeadowHUD::BeginPlay") == 1):
        return "dispatch:" + sha256(before + match).hexdigest()
    return "full:" + sha256(source).hexdigest()


def key(root, tools, fingerprint, engine, blender):
    # The equipment harness can live in Traveler or in its own translation unit.
    source = root / "Source/Quest"
    harness = (source / "Harness.cpp", source / "Harness.h")
    return fingerprint([tools / "build_armory.py", tools / "equipment_atlas.py",
                        *(source / p for p in ARMORY),
                        *(p for p in harness if p.is_file())],
                       MeadowExport=armory_entry(source / "Meadow.cpp"), Unreal=engine, Blender=blender)


def export(stage, cache, tools, editor):
    surfaces = stage / "Art/Surfaces"
    print("Exporting equipped items and rendering inventory portraits…", flush=True)
    editor(stage, cache / "armory.log", "-game", "-QuestArmory")
    with (cache / "portraits.log").open("w") as log:
        subprocess.run([host.BLENDER, "--background", "--factory-startup", "--disable-autoexec",
                        "--python-exit-code", "1", "--python", tools / "equipment_atlas.py",
                        "--", stage / "Saved/Armory", surfaces / "Armory.png"],
                       check=True, stdout=log, stderr=subprocess.STDOUT)
