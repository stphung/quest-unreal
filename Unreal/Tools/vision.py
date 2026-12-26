"""Build the materials of the Haven and the cinematic scenes, after M_Meadow and its paint tile."""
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
wear = g.custom("Worn albedo and roughness", "#define QUEST_FOLIAGE 1\n" + (tools / "coating.ush").read_text(), 4,
                {"Dye": dye, "FinishUV": finish, "LocalXY": xy, "LocalZ": z, "Paint": tile, "WorldPoint": point},
                (("ReliefNormal", 3), ("Cavity", 1)))
seconds = g.scalar("BreezeSeconds", 0.)
vision = g.custom("Growing out of light", (tools / "vision.ush").read_text(), 3, {
    "Paint": wear, "Glow": g.mask(light, "r"), "Point": point,
    "Origin": g.node(ue.MaterialExpressionVectorParameter, parameter_name="Origin"),
    "Normal": g.node(ue.MaterialExpressionVertexNormalWS), "Eye": g.node(ue.MaterialExpressionCameraVectorWS),
    "Height": g.scalar("Height", 0.), "Dream": g.scalar("Dream", 1.),
    "Seconds": seconds, "Dye": dye, "LocalXY": xy, "LocalZ": z, "Lamps": g.scalar("Lamps", 0.),
    "Detail": g.scalar("Detail", 1.)},
    (("Base", 3), ("Mask", 1)))
stir = g.custom("Flags, fire and leaves", (tools / "stir.ush").read_text(), 3,
                {"LocalXY": xy, "LocalZ": z, "Seconds": seconds})
turn = g.node(ue.MaterialExpressionTransform, transform_source_type=ue.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
              transform_type=ue.MaterialVectorCoordTransform.TRANSFORM_WORLD)
assert edit.connect_material_expressions(stir, "", turn, "")
g.out(turn, "WORLD_POSITION_OFFSET")
g.out(vision, "EMISSIVE_COLOR", "return")
g.out(vision, "BASE_COLOR", "Base")
g.out(vision, "OPACITY_MASK", "Mask")
g.out(wear, "NORMAL", "ReliefNormal")
g.out(wear, "AMBIENT_OCCLUSION", "Cavity")
g.out(g.mask(wear, "a"), "ROUGHNESS")
g.out(g.mask(finish, "g"), "METALLIC")
g.out(g.mask(light, "g"), "SPECULAR")
assert catalog.save_loaded_asset(mat, False)

# The fabric has a fixed weave. Two vertex interpolators carry the slope,
# emission and grain of the moving surface into the usual paint shader.
mat = material("M_Silk", ue.BlendMode.BLEND_OPAQUE, False)
g = Graph(mat)
finish, light, stitch, binding = [g.uv(i) for i in range(4)]
dye = g.node(ue.MaterialExpressionVertexColor)
pins = {name: g.scalar(name, 1. if name in ("Columns", "Rows") else 0.)
        for name in ("Seconds", "Opened", "Woven", "Crossings", "Snag", "Torn", "Columns", "Rows")}
fold = g.custom("The two panels and their warp", (tools / "silk.ush").read_text(), 3, {
    "Stitch": stitch, "Binding": binding, "Light": light, "FinishUV": finish,
    "Rest": g.node(ue.MaterialExpressionLocalPosition), **pins}, (("Facing", 4), ("Thread", 4)))
g.out(fold, "WORLD_POSITION_OFFSET", "return")


def interpolated(pin):
    result = g.node(ue.MaterialExpressionVertexInterpolator)
    assert edit.connect_material_expressions(fold, pin, result, "")
    return result


facing, thread = interpolated("Facing"), interpolated("Thread")
tile = g.node(ue.MaterialExpressionTextureObject, texture=paint, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
wear = g.custom("Silk grain", (tools / "coating.ush").read_text(), 4,
                {"Dye": dye, "FinishUV": finish, "LocalXY": g.mask(thread, "rg"), "LocalZ": g.mask(thread, "ba"),
                 "Paint": tile, "WorldPoint": g.node(ue.MaterialExpressionWorldPosition)},
                (("ReliefNormal", 3), ("Cavity", 1)))
relief = g.node(ue.MaterialExpressionComponentMask, r=True, g=True)
assert edit.connect_material_expressions(wear, "ReliefNormal", relief, "")
brocade = g.custom("Interlaced yarn", (tools / "brocade.ush").read_text(), 4, {
    "Stitch": stitch, "Binding": binding, "Base": wear, "Facing": facing, "Relief": relief,
    "Dye": dye, "Patterns": g.scalar("Patterns", 0.), "Columns": pins["Columns"], "Rows": pins["Rows"]},
    (("StitchNormal", 3), ("StitchLight", 3)))
g.out(brocade, "EMISSIVE_COLOR", "StitchLight")
g.out(g.mask(brocade, "rgb"), "BASE_COLOR")
g.out(brocade, "NORMAL", "StitchNormal")
g.out(wear, "AMBIENT_OCCLUSION", "Cavity")
g.out(g.mask(brocade, "a"), "ROUGHNESS")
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

mat = material("M_Smoke", ue.BlendMode.BLEND_TRANSLUCENT, True)
g = Graph(mat)
smoke = g.custom("A billow", (tools / "smoke.ush").read_text(), 1, {
    "Pigment": g.node(ue.MaterialExpressionVertexColor), "Coord": g.uv(0), "Gain": g.uv(1),
    "Sun": g.node(ue.MaterialExpressionVectorParameter, parameter_name="Sun",
                  default_value=ue.LinearColor(-.75, .5, 0., 0.)),
    "Lit": g.node(ue.MaterialExpressionVectorParameter, parameter_name="Lit",
                  default_value=ue.LinearColor(1.25, 1.02, .78, 1.)),
    "Seconds": g.scalar("BreezeSeconds", 0.)}, (("Shade", 3),))
soft = g.node(ue.MaterialExpressionDepthFade, fade_distance_default=45.)
assert edit.connect_material_expressions(smoke, "return", soft, "Opacity")
g.out(smoke, "EMISSIVE_COLOR", "Shade")
g.out(soft, "OPACITY")
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Flame", ue.BlendMode.BLEND_TRANSLUCENT, True)
g = Graph(mat)
flame = g.custom("Fire on a card", (tools / "flame.ush").read_text(), 1, {
    "Pigment": g.node(ue.MaterialExpressionVertexColor), "Coord": g.uv(0), "Gain": g.uv(1),
    "Seconds": g.scalar("BreezeSeconds", 0.)}, (("Shade", 3),))
g.out(flame, "EMISSIVE_COLOR", "Shade")
g.out(flame, "OPACITY", "return")
assert catalog.save_loaded_asset(mat, False)
mat = material("M_Magma", ue.BlendMode.BLEND_OPAQUE, False)
g = Graph(mat)
flow = g.mask(g.node(ue.MaterialExpressionVectorParameter, parameter_name="Flow", default_value=ue.LinearColor(0., 0., 0., 0.)), "rgb")
tint = g.mask(g.node(ue.MaterialExpressionVectorParameter, parameter_name="Tint", default_value=ue.LinearColor(1., 1., 1., 1.)), "rgb")
light = g.uv(1)
magma = g.custom("Stone and lava", (tools / "magma.ush").read_text(), 3, {
    "Dye": g.node(ue.MaterialExpressionVertexColor), "Coord": g.uv(0), "Gain": light, "Place": g.node(ue.MaterialExpressionLocalPosition),
    "Reach": g.scalar("Reach", 1000.), "Heat": g.scalar("Heat", 1.), "Power": g.scalar("Power", 1.),
    "Seconds": g.scalar("BreezeSeconds", 0.), "Flow": flow, "Tint": tint, "Tinted": g.scalar("Tinted", 0.)},
    (("ReliefNormal", 3), ("Cavity", 1), ("Rough", 1), ("Emit", 3)))
g.out(magma, "BASE_COLOR", "return")
g.out(magma, "EMISSIVE_COLOR", "Emit")
g.out(magma, "NORMAL", "ReliefNormal")
g.out(magma, "AMBIENT_OCCLUSION", "Cavity")
g.out(magma, "ROUGHNESS", "Rough")
g.out(g.mask(light, "g"), "SPECULAR")
assert catalog.save_loaded_asset(mat, False)
ue.log("Quest surfaces M_Vision, M_Trail, M_Smoke, M_Flame and M_Magma")
