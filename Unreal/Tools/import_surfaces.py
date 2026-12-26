"""Rebuild all Quest materials and textures from generated surfaces in one commandlet."""
import os
from pathlib import Path
import runpy

import unreal as ue


def rebuild():
    tools = Path(__file__).resolve().parent
    # Each material script wires and saves expressions inside assertions.
    if not __debug__:
        raise RuntimeError("Run the Unreal import with Python assertions enabled")
    flags = ("QUEST_BUILD_DEFEAT", "QUEST_BUILD_SCENERY", "QUEST_BUILD_COMPANY", "QUEST_IMPORT_PAINT", "QUEST_SURFACES_ONLY")
    saved = {flag: os.environ.get(flag) for flag in flags}
    try:
        # Reimport a changed paint tile once, then share it across every variant.
        for mode in ("QUEST_IMPORT_PAINT", "QUEST_BUILD_SCENERY", "QUEST_BUILD_DEFEAT", "QUEST_BUILD_COMPANY"):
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
    for name in ("T_Fieldwork", "T_Sunbreak", "T_Armory", "M_Meadow", "M_Verge",
                 "M_Defeat", "M_Company", "M_Contact", "M_Haze", "M_Boughs", "M_Vision", "M_Trail", "M_Smoke", "M_Flame",
                 "M_Deep", "M_DeepWorks", "M_DeepCard"):
        expected = ue.Texture2D if name.startswith("T_") else ue.Material
        if not isinstance(ue.load_asset("/Game/" + name), expected):
            raise RuntimeError(f"Missing or invalid /Game/{name}")
    ue.log("Quest surfaces imported 14 materials and 3 textures")


rebuild()
