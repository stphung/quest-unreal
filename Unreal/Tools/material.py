"""Bake the vertex-driven surface used by the Meadow meshes in Unreal Editor."""
import unreal as ue

lib = ue.MaterialEditingLibrary
mat = ue.load_asset("/Game/M_Meadow") if ue.EditorAssetLibrary.does_asset_exist("/Game/M_Meadow") else ue.AssetToolsHelpers.get_asset_tools().create_asset(
    "M_Meadow", "/Game", ue.Material, ue.MaterialFactoryNew()
)
lib.delete_all_material_expressions(mat)
mat.set_editor_property("two_sided", True)


def node(kind, x, y):
    return lib.create_material_expression(mat, kind, x, y)


color = node(ue.MaterialExpressionVertexColor, -640, -240)
uv = node(ue.MaterialExpressionTextureCoordinate, -640, 20)
light = node(ue.MaterialExpressionTextureCoordinate, -640, 290)
light.set_editor_property("coordinate_index", 1)


def channel(src, green, y):
    mask = node(ue.MaterialExpressionComponentMask, -380, y)
    for c in "rgba":
        mask.set_editor_property(c, c == ("g" if green else "r"))
    assert lib.connect_material_expressions(src, "", mask, "")
    return mask


emit = node(ue.MaterialExpressionMultiply, -180, 250)
assert lib.connect_material_expressions(color, "", emit, "A")
assert lib.connect_material_expressions(channel(light, False, 300), "", emit, "B")
for source, prop in [
    (color, ue.MaterialProperty.MP_BASE_COLOR),
    (channel(uv, True, 15), ue.MaterialProperty.MP_METALLIC),
    (channel(uv, False, 140), ue.MaterialProperty.MP_ROUGHNESS),
    (emit, ue.MaterialProperty.MP_EMISSIVE_COLOR),
]:
    assert lib.connect_material_property(source, "", prop)
assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)
