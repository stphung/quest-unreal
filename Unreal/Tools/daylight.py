"""Rebuild Quest's patterned sun from Art/Surfaces/Sunbreak.tga in Unreal."""
from pathlib import Path
import unreal as ue

tools = Path(__file__).resolve().parent
edit = ue.MaterialEditingLibrary
catalog = ue.EditorAssetLibrary
browser = ue.AssetToolsHelpers.get_asset_tools()
task = ue.AssetImportTask()
for key, value in dict(filename=str(tools.parent / "Art/Surfaces/Sunbreak.tga"),
                       destination_path="/Game", destination_name="T_Sunbreak",
                       replace_existing=True, automated=True, save=False).items():
    task.set_editor_property(key, value)
browser.import_asset_tasks([task])
if "/Game/T_Sunbreak.T_Sunbreak" not in task.imported_object_paths:
    raise RuntimeError(f"Failed to import T_Sunbreak, got {task.imported_object_paths}")
tile = ue.load_asset("/Game/T_Sunbreak")
assert isinstance(tile, ue.Texture2D), task.imported_object_paths
tile.set_editor_property("srgb", False)
tile.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
assert catalog.save_loaded_asset(tile, False)

mat = (ue.load_asset("/Game/M_Boughs") if catalog.does_asset_exist("/Game/M_Boughs")
       else browser.create_asset("M_Boughs", "/Game", ue.Material, ue.MaterialFactoryNew()))
edit.delete_all_material_expressions(mat)
mat.set_editor_property("material_domain", ue.MaterialDomain.MD_LIGHT_FUNCTION)


def node(kind, x, y):
    return edit.create_material_expression(mat, kind, x, y)


def parameter(kind, y, name):
    source = node(kind, -900, y)
    source.set_editor_property("parameter_name", name)
    return source


texture = node(ue.MaterialExpressionTextureObject, -900, -210)
texture.set_editor_property("texture", tile)
texture.set_editor_property("sampler_type", ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
inputs = {
    "Masks": texture, "WorldPoint": node(ue.MaterialExpressionWorldPosition, -900, 23),
    "Seconds": parameter(ue.MaterialExpressionScalarParameter, 199, "BreezeSeconds"),
    "Strength": parameter(ue.MaterialExpressionVectorParameter, 360, "BranchCloudWater"),
    "Carrier": parameter(ue.MaterialExpressionVectorParameter, 594, "AlongSun"),
}
shade = node(ue.MaterialExpressionCustom, -417, -130)
shade.set_editor_property("description", "Woodland light, cloud breaks and caustics")
shade.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT1)
pins = []
for key in inputs:
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", key)
    pins.append(pin)
shade.set_editor_property("inputs", pins)
shade.set_editor_property("code", (tools / "light.ush").read_text())
for key, source in inputs.items():
    assert edit.connect_material_expressions(source, "", shade, key)
assert edit.connect_material_property(shade, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
assert catalog.save_loaded_asset(mat, False)
ue.log("Quest surfaces M_Boughs from T_Sunbreak")
