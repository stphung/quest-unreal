"""Bake motion against the staged skeletons after model import."""
import json
import math
from pathlib import Path
import shutil

import host

CLEAVE = Path("Motion/Cleave.json")
HEROES = ("Aspen", "Rowan")
QUADRUPEDS = ("FieldBoar", "GrassHare")
MOTION = tuple(Path("Content/Motion") / (hero + action + ".uasset")
               for hero in HEROES for action in ("Walk", "Guard", "Cut", "Thrust"))
MOTION += tuple(Path("Content/Motion") / (rig + "Strike.uasset") for rig in QUADRUPEDS)


def stage_cleave(path, output):
    """Validate the editable source before launching Unreal. The editor checks the actual skeleton."""
    data = path.read_bytes()
    tracks = json.loads(data)
    if not isinstance(tracks, dict) or "root" not in tracks:
        raise ValueError(f"Missing SOMA root in {path}")
    for bone, samples in tracks.items():
        if not isinstance(samples, list) or len(samples) != 70:
            raise ValueError(f"Expected 70 samples for {bone} in {path}")
        for frame, row in enumerate(samples):
            if (not isinstance(row, list) or len(row) != 10
                    or not all(type(x) in (float, int) and math.isfinite(x) for x in row)
                    or abs(math.hypot(*row[3:7]) - 1) > .001 or any(abs(x - 1) > .001 for x in row[7:])):
                raise ValueError(f"Invalid local transform for {bone} at frame {frame} in {path}")
    output.write_bytes(data)


def bake(stage, root, cache, tools, packages, editor, *, cut=None, sample=None):
    # Both rigs read the same take. Only the private comparison supplies an override.
    stage_cleave(cut if cut is not None else root / CLEAVE, stage / "Tools/Cleave.json")
    if sample:
        source = sample / "Content/Characters/UEFN_Mannequin"
        if not (source / "Animations/Walk/M_Relaxed_Walk_Loop_F.uasset").is_file():
            raise RuntimeError("Missing the Game Animation Sample 5.9 relaxed walk")
    else:
        source = host.ENGINE.parent / "Templates/TemplateResources/High/Characters/Content/Mannequins"
        if not (source / "Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.uasset").is_file():
            raise RuntimeError("Install Unreal's Templates and Feature Packs for the Quinn walk")
    shutil.copytree(source, stage / "Content/Characters" / source.name)
    for hero in (*HEROES, *QUADRUPEDS):
        for package in packages(hero):
            if not (stage / package).exists():
                (stage / package).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(root / package, stage / package)
    script = stage / "Tools/bake_motion.py"
    shutil.copy2(tools / script.name, script)
    log = cache / "motion.log"
    plugins = "IKRig,Kimodo,AnimGenOffline"
    if sample:
        plugins += ",PoseSearch"
    # Retargeting only needs the source mesh. Skip the plugin's model
    # environment in a disposable bake, even on a machine set up for generation.
    editor(stage, log, "-run=pythonscript", "-script=" + script.as_posix(), "-EnablePlugins=" + plugins,
           "-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False",
           f"-ModelContextProtocolPort={host.free_port()}")
    if not (script.parent / "motion.complete").is_file():
        raise RuntimeError(f"Unreal did not finish hero motion. See {log}")
