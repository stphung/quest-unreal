"""Build the two materials of the cinematic scenes, after M_Meadow and its paint tile."""
from pathlib import Path
import unreal as ue

tools = Path(__file__).resolve().parent
edit = ue.MaterialEditingLibrary
catalog = ue.EditorAssetLibrary
FLOAT = {1: ue.CustomMaterialOutputType.CMOT_FLOAT1, 3: ue.CustomMaterialOutputType.CMOT_FLOAT3,
         4: ue.CustomMaterialOutputType.CMOT_FLOAT4}


def material(name, blend, unlit):
    path = "/Game/" + name
    mat = (ue.load_asset(path) if catalog.does_asset_exist(path)
           else ue.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game", ue.Material, ue.MaterialFactoryNew()))
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("blend_mode", blend)
    if unlit:
        mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    return mat


class Graph:
    def __init__(self, mat):
        self.mat, self.row = mat, -600

    def node(self, kind, **settings):
        self.row += 130
        made = edit.create_material_expression(self.mat, kind, -900, self.row)
        for key, value in settings.items():
            made.set_editor_property(key, value)
        return made

    def uv(self, index):
        return self.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=index)

    def scalar(self, name, value):
        return self.node(ue.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def custom(self, title, code, size, inputs, extra=()):
        made = self.node(ue.MaterialExpressionCustom, description=title, output_type=FLOAT[size])
        pins = []
        for name in inputs:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        made.set_editor_property("inputs", pins)
        outputs = []
        for name, width in extra:
            pin = ue.CustomOutput()
            pin.set_editor_property("output_name", name)
            pin.set_editor_property("output_type", FLOAT[width])
            outputs.append(pin)
        made.set_editor_property("additional_outputs", outputs)
        made.set_editor_property("code", code)
        for name, source in inputs.items():
            assert edit.connect_material_expressions(source, "", made, name), name
        return made

    def mask(self, source, channels):
        made = self.node(ue.MaterialExpressionComponentMask, **{c: c in channels for c in "rgba"})
        assert edit.connect_material_expressions(source, "", made, "")
        return made

    def out(self, source, prop, pin=""):
        assert edit.connect_material_property(source, pin, getattr(ue.MaterialProperty, "MP_" + prop)), prop


paint = ue.load_asset("/Game/T_Fieldwork")
assert isinstance(paint, ue.Texture2D)
mat = material("M_Vision", ue.BlendMode.BLEND_MASKED, False)
g = Graph(mat)
finish, light, xy, z = [g.uv(i) for i in range(4)]
dye = g.node(ue.MaterialExpressionVertexColor)
point = g.node(ue.MaterialExpressionWorldPosition)
tile = g.node(ue.MaterialExpressionTextureObject, texture=paint,
              sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
wear = g.custom("Worn albedo and roughness", (tools / "coating.ush").read_text(), 4,
                {"Dye": dye, "FinishUV": finish, "LocalXY": xy, "LocalZ": z, "Paint": tile, "WorldPoint": point},
                (("ReliefNormal", 3), ("Cavity", 1)))
seconds = g.scalar("BreezeSeconds", 0.)
vision = g.custom("Growing out of light", (tools / "vision.ush").read_text(), 3, {
    "Paint": wear, "Glow": g.mask(light, "r"), "Point": point,
    "Origin": g.node(ue.MaterialExpressionVectorParameter, parameter_name="Origin"),
    "Normal": g.node(ue.MaterialExpressionVertexNormalWS), "Eye": g.node(ue.MaterialExpressionCameraVectorWS),
    "Height": g.scalar("Height", 0.), "Dream": g.scalar("Dream", 1.),
    "Seconds": seconds}, (("Base", 3), ("Mask", 1)))
g.out(vision, "EMISSIVE_COLOR", "return")
g.out(vision, "BASE_COLOR", "Base")
g.out(vision, "OPACITY_MASK", "Mask")
g.out(wear, "NORMAL", "ReliefNormal")
g.out(wear, "AMBIENT_OCCLUSION", "Cavity")
g.out(g.mask(wear, "a"), "ROUGHNESS")
g.out(g.mask(finish, "g"), "METALLIC")
g.out(g.mask(light, "g"), "SPECULAR")
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Trail", ue.BlendMode.BLEND_ADDITIVE, True)
g = Graph(mat)
trail = g.custom("Light along a line", (tools / "trail.ush").read_text(), 3, {
    "Pigment": g.node(ue.MaterialExpressionVertexColor), "Coord": g.uv(0), "Gain": g.uv(1),
    "Reach": g.scalar("Reach", 0.), "Power": g.scalar("Power", 1.), "Seconds": g.scalar("BreezeSeconds", 0.)})
g.out(trail, "EMISSIVE_COLOR")
assert catalog.save_loaded_asset(mat, False)
ue.log("Quest surfaces M_Vision and M_Trail")
