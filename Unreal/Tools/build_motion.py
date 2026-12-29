"""Bake motion against the staged hero skeletons after model import."""
from pathlib import Path
import shutil

import host

HEROES = ("Aspen", "Rowan")
MOTION = tuple(Path("Content/Motion") / (hero + action + ".uasset")
               for hero in HEROES for action in ("Walk", "Guard", "Cut", "Thrust"))


def bake(stage, root, cache, tools, packages, editor):
    # Use the installed template in staging only. No mannequin or editor rig ships.
    source = host.ENGINE.parent / "Templates/TemplateResources/High/Characters/Content/Mannequins"
    if not (source / "Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.uasset").is_file():
        raise RuntimeError("Install Unreal's Templates and Feature Packs for the Quinn walk")
    shutil.copytree(source, stage / "Content/Characters/Mannequins")
    for hero in HEROES:
        for package in packages(hero):
            if not (stage / package).exists():
                (stage / package).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(root / package, stage / package)
    script = stage / "Tools/bake_motion.py"
    shutil.copy2(tools / script.name, script)
    log = cache / "motion.log"
    editor(stage, log, "-run=pythonscript", "-script=" + script.as_posix(),
           "-EnablePlugins=IKRig", "-NoPythonPipInstall")
    if not (script.parent / "motion.complete").is_file():
        raise RuntimeError(f"Unreal did not finish hero motion. See {log}")
