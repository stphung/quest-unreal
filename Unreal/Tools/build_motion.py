"""Bake motion against the staged skeletons after model import."""
from functools import lru_cache
import json
import math
from pathlib import Path
import shutil

import host
import kimodo_take

# Both equipped heroes play the same sequences. The sync points belong to the source takes.
STRIKES = {"Cut": ("Cleave.json", 34), "Rise": ("Rise.json", 34),
           "Cross": ("Cross.json", 34), "Thrust": ("Thrust.json", 36)}
SOURCES = tuple(Path("Motion") / name for name, _ in STRIKES.values())
HEROES = ("Aspen", "Rowan")  # The Meadow gallery still supplies both heads.
QUADRUPEDS = ("FieldBoar", "GrassHare")
TRACKS = tuple(Path("Content/Motion") / ("Hero" + action + ".uasset")
               for action in ("Walk", "Idle", "Guard", *STRIKES))
TRACKS += tuple(Path("Content/Motion") / (rig + "Strike.uasset") for rig in QUADRUPEDS)


# Publish just the template dependencies used in play. Keep animation examples in staging.
MANNEQUIN = Path("Content/Characters/Mannequins")
PARTS = (
    "Meshes/SK_Mannequin", "Meshes/SKM_Quinn_Simple", "Meshes/SKM_Manny_Simple",
    "Rigs/PA_Mannequin", "Rigs/CR_Mannequin_Body", "Materials/M_Mannequin",
    "Textures/Shared/T_UE_Logo_M", "Textures/Manny/T_Manny_02_BN",
    *(f"Materials/Quinn/MI_Quinn_0{i}" for i in (1, 2)),
    *(f"Materials/Manny/MI_Manny_0{i}_New" for i in (1, 2)),
    *(f"Textures/{body}/T_{body}_0{i}_{channel}" for body in ("Manny", "Quinn")
      for i in (1, 2) for channel in ("D", "MRA", "BN" if body == "Manny" and i == 1 else "N")),
)
PORTRAITS = (
    "Aspen/Heads/SK_AspenMainHead", "Rowan/Heads/SK_RowanHead",
    "Aspen/Heads/M_Portrait", "Aspen/Heads/MI_AspenGold", "Aspen/Heads/MI_Quinn_Collar02",
    *(f"{hero}/Heads/MI_{hero}{part}" for hero in HEROES for part in ("Portrait", "Iris", "Locks")),
    *(f"{hero}/Heads/{part}" for hero, body in (("Aspen", "Quinn"), ("Rowan", "Manny"))
      for part in (f"M_{body}_OpenCollar", f"MI_{body}_Collar01")),
)
MOTION = (TRACKS + tuple(MANNEQUIN / (path + ".uasset") for path in PARTS)
          + tuple(Path("Content") / (path + ".uasset") for path in PORTRAITS))


def bind_heads(stage, gallery, cache, tools, editor):
    measure = stage / "Tools/measure_mannequins.py"
    shutil.copy2(tools / measure.name, measure)
    editor(stage, cache / "mannequins.log", "-run=pythonscript", "-script=" + measure.as_posix(),
           "-EnablePlugins=GeometryScripting", f"-ModelContextProtocolPort={host.free_port()}")
    if not measure.with_name("mannequins.json").is_file():
        raise RuntimeError(f"Missing mannequin poses. See {cache / 'mannequins.log'}")
    if host.blender(tools / "sculpt_heads.py", gallery, measure.parent):
        raise RuntimeError("Blender failed to fit the heads to the mannequin skeletons")

    script = stage / "Tools/import_heads.py"
    shutil.copy2(tools / script.name, script)
    log = cache / "heads.log"
    editor(stage, log, "-run=pythonscript", "-script=" + script.as_posix(),
           "-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0",
           f"-ModelContextProtocolPort={host.free_port()}")
    if not (script.parent / "heads.complete").is_file():
        raise RuntimeError(f"Unreal did not finish the mannequin heads. See {log}")


def read_take(path, action):
    """Only the original track bytes go to Unreal. Check the pair even on a cache hit."""
    data = path.read_bytes()
    check_take(path, action, data, path.with_suffix(".prompt.json").read_bytes())
    return data


# Recipe discovery, staging and the pre-publication check read the same pairs.
# Reuse validation only while both files are byte-identical.
@lru_cache(maxsize=len(STRIKES))
def check_take(path, action, data, settings):
    tracks = json.loads(data)
    record = json.loads(settings)
    kimodo_take.check(path, tracks, record)
    if (record["skeleton"], record["frames"], record["fps"]) != ("soma_neutral", 70, 30):
        raise ValueError(f"{path} requires soma_neutral with 70 keys at 30 Hz")
    name, cue = STRIKES[action]
    if record.get("action", action) not in (action, Path(name).stem):
        raise ValueError(f"Expected action {action} for {path}")
    # Older takes don't name a cue or guard. A guard digest describes the
    # original generation, even after an artist edits the shared cut.
    for field, expected in (("target_axes", "Unreal XYZ in cm, pitch/yaw/roll in degrees"),
                            ("contact_frame", cue), ("stance", "planted"),
                            ("guard_source", STRIKES["Cut"][0] + " frame 0")):
        if field in record and record[field] != expected:
            raise ValueError(f"Expected {field} {expected} for {path}")
    if "root" not in tracks:
        raise ValueError(f"Missing SOMA root in {path}")
    for bone, samples in tracks.items():
        for frame, row in enumerate(samples):
            if (not isinstance(row, list) or len(row) != 10
                    or not all(type(x) in (float, int) and math.isfinite(x) for x in row)
                    or abs(math.hypot(*row[3:7]) - 1) > .001 or any(abs(x - 1) > .001 for x in row[7:])):
                raise ValueError(f"Invalid local transform for {bone} at frame {frame} in {path}")


def bake(stage, root, cache, tools, packages, editor):
    bake_tracks(stage, root, cache, tools, packages, editor)
    gallery = Path("Art/Sculpt/Meadow.blend")
    bind_heads(stage, (stage if (stage / gallery).exists() else cache) / gallery, cache, tools, editor)


def bake_tracks(stage, root, cache, tools, packages, editor, *, cut=None, sample=None):
    # Only the private comparison supplies an override.
    for action, (name, _) in STRIKES.items():
        source = cut if action == "Cut" and cut is not None else root / "Motion" / name
        (stage / "Tools" / name).write_bytes(read_take(source, action))
    (stage / "Tools/strikes.json").write_text(json.dumps(STRIKES))
    # The installed Simple meshes and their common target skeleton are needed even
    # for a private comparison with the Game Animation Sample's UEFN mannequin.
    template = host.ENGINE.parent / "Templates/TemplateResources/High/Characters/Content/Mannequins"
    for asset in ("SK_Mannequin", "SKM_Quinn_Simple", "SKM_Manny_Simple"):
        if not (template / "Meshes" / (asset + ".uasset")).is_file():
            raise RuntimeError(f"Install Unreal's Templates and Feature Packs for {asset}")
    if sample:
        source = sample / "Content/Characters/UEFN_Mannequin"
        if not (source / "Animations/Walk/M_Relaxed_Walk_Loop_F.uasset").is_file():
            raise RuntimeError("Missing the Game Animation Sample 5.9 relaxed walk")
        if not (source / "Animations/Idle/M_Relaxed_Stand_Idle_Loop.uasset").is_file():
            raise RuntimeError("Missing the Game Animation Sample 5.9 relaxed idle")
        shutil.copytree(source, stage / "Content/Characters" / source.name)
    else:
        if not (template / "Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.uasset").is_file():
            raise RuntimeError("Install Unreal's Templates and Feature Packs for the Quinn walk")
        if not (template / "Anims/Unarmed/MM_Idle.uasset").is_file():
            raise RuntimeError("Install Unreal's Templates and Feature Packs for the Manny idle")
    shutil.copytree(template, stage / MANNEQUIN)
    for creature in QUADRUPEDS:
        for package in packages(creature):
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
