"""Import the Blender miniatures for occupied slots on the equipment page."""
from pathlib import Path

import unreal as ue

source = Path(__file__).resolve().parents[1] / "Art/Surfaces/Armory.png"
task = ue.AssetImportTask()
for key, value in dict(filename=str(source), destination_path="/Game", destination_name="T_Armory",
                       automated=True, replace_existing=True, save=False).items():
    task.set_editor_property(key, value)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
assert "/Game/T_Armory.T_Armory" in task.imported_object_paths, task.imported_object_paths
sheet = ue.load_asset("/Game/T_Armory")
assert isinstance(sheet, ue.Texture2D)
sheet.set_editor_property("srgb", True)
sheet.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_EDITOR_ICON)
sheet.set_editor_property("lod_group", ue.TextureGroup.TEXTUREGROUP_UI)
sheet.set_editor_property("never_stream", True)
sheet.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_SHARPEN2)
assert ue.EditorAssetLibrary.save_loaded_asset(sheet, False)
ue.log("Quest miniatures imported")
