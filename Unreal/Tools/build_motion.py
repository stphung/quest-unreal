"""Bake motion against the staged skeletons after model import."""
from pathlib import Path
import shutil

import host

HEROES = ("Aspen", "Rowan")
QUADRUPEDS = ("FieldBoar", "GrassHare")
MOTION = tuple(Path("Content/Motion") / (hero + action + ".uasset")
               for hero in HEROES for action in ("Walk", "Guard", "Cut", "Thrust"))
MOTION += tuple(Path("Content/Motion") / (rig + "Strike.uasset") for rig in QUADRUPEDS)


def bake(stage, root, cache, tools, packages, editor, *, cut=None, sample=None):
    # Only the private comparison project supplies alternatives. The ordinary
    # art recipe always uses the installed template and the checked-in controls.
    if sample:
        source = sample / "Content/Characters/UEFN_Mannequin"
        if not (source / "Animations/Walk/M_Relaxed_Walk_Loop_F.uasset").is_file():
            raise RuntimeError("Missing the Game Animation Sample 5.9 relaxed walk")
    else:
        source = host.ENGINE.parent / "Templates/TemplateResources/High/Characters/Content/Mannequins"
        if not (source / "Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.uasset").is_file():
            raise RuntimeError("Install Unreal's Templates and Feature Packs for the Quinn walk")
    shutil.copytree(source, stage / "Content/Characters" / source.name)
    if cut:
        shutil.copy2(cut, stage / "Tools/Cleave.json")
    for hero in (*HEROES, *QUADRUPEDS):
        for package in packages(hero):
            if not (stage / package).exists():
                (stage / package).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(root / package, stage / package)
    script = stage / "Tools/bake_motion.py"
    shutil.copy2(tools / script.name, script)
    log = cache / "motion.log"
    plugins = "IKRig,Kimodo,AnimGenOffline" if cut else "IKRig"
    if sample:
        plugins += ",PoseSearch"
    # Retargeting only needs the source mesh. Skip the plugin's model
    # environment in a disposable bake, even on a machine set up for generation.
    editor(stage, log, "-run=pythonscript", "-script=" + script.as_posix(), "-EnablePlugins=" + plugins,
           "-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False",
           f"-ModelContextProtocolPort={host.free_port()}")
    if not (script.parent / "motion.complete").is_file():
        raise RuntimeError(f"Unreal did not finish hero motion. See {log}")
