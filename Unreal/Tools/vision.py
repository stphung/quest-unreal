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
            source, end = source if isinstance(source, tuple) else (source, "")
            assert edit.connect_material_expressions(source, end, made, name), name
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
    "Seconds": g.scalar("BreezeSeconds", 0.), "Detail": g.scalar("Detail", 0.)}, (("Shade", 3),))
soft = g.node(ue.MaterialExpressionDepthFade, fade_distance_default=45.)
assert edit.connect_material_expressions(g.scalar("Soft", 45.), "", soft, "FadeDistance")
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
# The open sea, thrown water, wet hide and the sky over them.
def vector(g, name, value):
    return g.node(ue.MaterialExpressionVectorParameter, parameter_name=name, default_value=ue.LinearColor(*value))


mat = material("M_Sea", ue.BlendMode.BLEND_OPAQUE, False)
mat.set_editor_property("tangent_space_normal", False)
g = Graph(mat)
stain = g.node(ue.MaterialExpressionVertexColor)
sea = g.custom("Water", (tools / "sea.ush").read_text(), 3, {
    "Dye": stain, "Thin": (stain, "A"), "Shift": g.uv(0), "Point": g.node(ue.MaterialExpressionWorldPosition),
    "Origin": vector(g, "Origin", (0., 0., 0., 0.)), "Flat": g.node(ue.MaterialExpressionVertexNormalWS),
    "Eye": g.node(ue.MaterialExpressionCameraVectorWS), "Seconds": g.scalar("BreezeSeconds", 0.),
    "Sun": vector(g, "Sun", (0., -1., .3, 0.)), "Light": vector(g, "Light", (.4, .5, .6, 1.)),
    "Deep": vector(g, "Deep", (.004, .017, .024, 1.)), "Glass": vector(g, "Glass", (.05, .42, .40, 1.)),
    "Below": vector(g, "Below", (.18, .75, 1., 1.)), "Rain": g.scalar("Rain", 0.), "Chop": g.scalar("Chop", 1.)},
    (("Base", 3), ("Rough", 1), ("Normal", 3), ("Gloss", 1)))
g.out(sea, "EMISSIVE_COLOR", "return")
g.out(sea, "BASE_COLOR", "Base")
g.out(sea, "ROUGHNESS", "Rough")
g.out(sea, "NORMAL", "Normal")
g.out(sea, "SPECULAR", "Gloss")
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Hide", ue.BlendMode.BLEND_OPAQUE, False)
# Light comes through the fins. Everywhere else what comes through is black.
mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
edit.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
g = Graph(mat)
finish, light, xy, z = [g.uv(i) for i in range(4)]
dye, point = g.node(ue.MaterialExpressionVertexColor), g.node(ue.MaterialExpressionWorldPosition)
tile = g.node(ue.MaterialExpressionTextureObject, texture=paint, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
wear = g.custom("Worn albedo and roughness", (tools / "coating.ush").read_text(), 4,
                {"Dye": dye, "FinishUV": finish, "LocalXY": xy, "LocalZ": z, "Paint": tile, "WorldPoint": point},
                (("ReliefNormal", 3), ("Cavity", 1)))
wet = g.custom("Water on the hide", (tools / "wet.ush").read_text(), 3, {
    "Paint": wear, "Relief": (wear, "ReliefNormal"), "Soft": g.mask(finish, "g"), "Side": (dye, "A"), "Glow": g.mask(light, "r"),
    "Thin": g.mask(light, "g"), "Point": point, "Eye": g.node(ue.MaterialExpressionCameraVectorWS), "LocalXY": xy, "LocalZ": z,
    "Pupil": g.scalar("Pupil", .9), "Lid": g.scalar("Lid", .5), "Seconds": g.scalar("BreezeSeconds", 0.), "Wet": g.scalar("Wet", 1.), "Storm": g.scalar("Storm", 1.),
    "Scale": g.scalar("Scale", 1.)}, (("Base", 3), ("Rough", 1), ("Normal", 3), ("Through", 3)))
g.out(wet, "EMISSIVE_COLOR", "return")
g.out(wet, "BASE_COLOR", "Base")
g.out(wet, "ROUGHNESS", "Rough")
g.out(wet, "NORMAL", "Normal")
g.out(wet, "SUBSURFACE_COLOR", "Through")
g.out(wear, "AMBIENT_OCCLUSION", "Cavity")
g.out(g.node(ue.MaterialExpressionConstant, r=.42), "SPECULAR")
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Squall", ue.BlendMode.BLEND_MASKED, False)
edit.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
g = Graph(mat)
finish, light, xy, z = [g.uv(i) for i in range(4)]
dye, point = g.node(ue.MaterialExpressionVertexColor), g.node(ue.MaterialExpressionWorldPosition)
tile = g.node(ue.MaterialExpressionTextureObject, texture=paint, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
wear = g.custom("Worn albedo and roughness", (tools / "coating.ush").read_text(), 4,
                {"Dye": dye, "FinishUV": finish, "LocalXY": xy, "LocalZ": z, "Paint": tile, "WorldPoint": point},
                (("ReliefNormal", 3), ("Cavity", 1)))
storm = g.custom("A body of cloud", (tools / "squall.ush").read_text(), 3, {
    "Paint": wear, "Relief": (wear, "ReliefNormal"), "Dye": dye, "FinishUV": finish, "Glow": g.mask(light, "r"), "Point": point,
    "Eye": g.node(ue.MaterialExpressionCameraVectorWS), "LocalXY": xy, "LocalZ": z, "Seconds": g.scalar("BreezeSeconds", 0.),
    "Power": g.scalar("Power", 1.), "Fray": g.scalar("Fray", 1.), "Scale": g.scalar("Scale", 1.), "Height": g.scalar("Height", -100000.),
    "Fade": g.scalar("Fade", 0.), "Bare": g.scalar("Bare", 0.), "Grey": g.scalar("Grey", 0.), "Drawn": g.scalar("Drawn", 1000.), "Cleft": g.scalar("Cleft", 0.), "Gap": g.scalar("Gap", -100.)},
    (("Base", 3), ("Rough", 1), ("Normal", 3), ("Mask", 1)))
g.out(storm, "EMISSIVE_COLOR", "return")
g.out(storm, "BASE_COLOR", "Base")
g.out(storm, "ROUGHNESS", "Rough")
g.out(storm, "NORMAL", "Normal")
g.out(storm, "OPACITY_MASK", "Mask")
g.out(g.mask(finish, "g"), "METALLIC")
g.out(wear, "AMBIENT_OCCLUSION", "Cavity")
# The cloud swells and sinks, and the halves of a body that was cut lean away
# from each other.
apart = g.custom("Two halves", (tools / "swell.ush").read_text(), 3,
                 {"LocalXY": xy, "LocalZ": z, "FinishUV": finish, "Glow": g.mask(light, "r"), "Out": g.node(ue.MaterialExpressionVertexNormalWS),
                  "Seconds": g.scalar("BreezeSeconds", 0.), "Swell": g.scalar("Swell", 0.), "Apart": vector(g, "Apart", (0., 0., 0., 0.))})
g.out(apart, "WORLD_POSITION_OFFSET")
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Spray", ue.BlendMode.BLEND_TRANSLUCENT, True)
g = Graph(mat)
spray = g.custom("Thrown water", (tools / "spray.ush").read_text(), 1, {
    "Pigment": g.node(ue.MaterialExpressionVertexColor), "Coord": g.uv(0), "Gain": g.uv(1),
    "Point": g.node(ue.MaterialExpressionWorldPosition), "Eye": g.node(ue.MaterialExpressionCameraVectorWS),
    "Origin": vector(g, "Origin", (0., 0., -500., 0.)), "Sun": vector(g, "Sun", (.8, -.35, .45, 0.)), "Light": vector(g, "Light", (.2, .28, .36, 1.))}, (("Shade", 3),))
soft = g.node(ue.MaterialExpressionDepthFade, fade_distance_default=30.)
assert edit.connect_material_expressions(spray, "return", soft, "Opacity")
g.out(spray, "EMISSIVE_COLOR", "Shade")
g.out(soft, "OPACITY")
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Tempest", ue.BlendMode.BLEND_OPAQUE, True)
g = Graph(mat)
bolt = vector(g, "Bolt", (0., -1., .3, 0.))
sky = g.custom("Clouds", (tools / "tempest.ush").read_text(), 3, {
    "Point": g.node(ue.MaterialExpressionWorldPosition), "Origin": vector(g, "Origin", (0., 0., 0., 0.)),
    "Seconds": g.scalar("BreezeSeconds", 0.), "Storm": g.scalar("Storm", 1.), "Sun": vector(g, "Sun", (0., -1., .1, 0.)),
    "Light": vector(g, "Light", (1., .7, .4, 1.)), "Tint": vector(g, "Tint", (1., 1., 1., 1.)), "Bolt": bolt, "Power": (bolt, "A")})
g.out(sky, "EMISSIVE_COLOR")
assert catalog.save_loaded_asset(mat, False)
ue.log("Quest surfaces M_Vision, M_Trail, M_Smoke, M_Flame, M_Sea, M_Hide, M_Squall, M_Spray and M_Tempest")
