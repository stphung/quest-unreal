"""Rebuild all Quest materials and textures from generated surfaces in one commandlet."""
import os
from pathlib import Path
import runpy
import sys

import unreal as ue

# Unreal runs this by path, which leaves its folder out of the search.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import finish_graph


def rebuild():
    tools = Path(__file__).resolve().parent
    # Each material script wires and saves expressions inside assertions.
    if not __debug__:
        raise RuntimeError("Run the Unreal import with Python assertions enabled")
    # The DDS contains every pair of slices. Import it as one array, so
    # the project never needs editor-only references to separate pictures.
    task = ue.AssetImportTask()
    for key, value in dict(filename=str(tools.parent / "Art/Surfaces/Grain.dds"),
                           destination_path="/Game", destination_name="T_Grain",
                           automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    grain = ue.load_asset("/Game/T_Grain")
    assert isinstance(grain, ue.Texture2DArray), task.imported_object_paths
    grain.set_editor_property("srgb", False)
    grain.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_BC7)
    grain.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    assert ue.EditorAssetLibrary.save_loaded_asset(grain, False)
    # Every surface below calls these functions, so they come first.
    finish_graph.rebuild()
    flags = ("QUEST_BUILD_SCENERY", "QUEST_BUILD_DEFEAT", "QUEST_BUILD_COMPANY", "QUEST_BUILD_FLURRY")
    saved = {flag: os.environ.get(flag) for flag in flags}
    try:
        for mode in (None, *flags):
            for flag in flags:
                os.environ[flag] = "1" if mode == flag else "0"
            runpy.run_path(str(tools / "material.py"))
    finally:
        for flag, value in saved.items():
            if value is None:
                os.environ.pop(flag, None)
            else:
                os.environ[flag] = value
    runpy.run_path(str(tools / "daylight.py"))
    runpy.run_path(str(tools / "vision.py"))
    runpy.run_path(str(tools / "import_armory.py"))
    runpy.run_path(str(tools / "deep_surface.py"))
    for name in ("T_Fieldwork", "T_Sunbreak", "T_Armory", "M_Meadow", "M_Verge", "M_Flurry",
                 "M_Defeat", "M_Company", "M_Silk", "M_Contact", "M_Haze", "M_Boughs", "M_Vision", "M_Trail", "M_Smoke", "M_Flame",
                 "M_Sea", "M_Hide", "M_Squall", "M_Spume", "M_Whitecaps", "M_Tempest", "M_Deep", "M_DeepWorks", "M_DeepCard"):
        expected = ue.Texture2D if name.startswith("T_") else ue.Material
        if not isinstance(ue.load_asset("/Game/" + name), expected):
            raise RuntimeError(f"Missing or invalid /Game/{name}")
    for name in finish_graph.FUNCTIONS:
        if not isinstance(ue.load_asset(f"{finish_graph.FOLDER}/{name}"), ue.MaterialFunction):
            raise RuntimeError(f"Missing or invalid {finish_graph.FOLDER}/{name}")
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    ue.SystemLibrary.execute_console_command(world, "Quest.BuildImpacts")
    for system in ("NS_ForgeSparks", "NS_ForgeMotes", "NS_ForgeStars", "NS_LanternStars",
                   "NS_TrialMotes", "NS_VictoryStars", "NS_ReceiptStars",
                   "NS_FusionTrail", "NS_FusionSpawn", "NS_FusionMerge",
                   "NS_Impact", "NS_Embers", "NS_Cinder", "NS_Plumes", "NS_Prism", "NS_Wind", "NS_Lightning",
                   "NS_Origin", "NS_Strands", "NS_Pollen", "NS_Drift", "NS_Crystals", "NS_Flock", "NS_Shore", "NS_GaleRain", "NS_Whitecaps", "NS_Vents",
                   "NS_DeepAir", "NS_DeepEvents", "NS_DeepBreak", "NS_DeepRise", "NS_DeepGateway", "NS_Spray", "NS_Earth"):
        if not isinstance(ue.load_asset("/Game/Impacts/" + system), ue.NiagaraSystem):
            raise RuntimeError(f"Missing Niagara system {system}")


rebuild()
