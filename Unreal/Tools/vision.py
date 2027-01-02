"""Build the materials of the Haven and the cinematic scenes, after M_Meadow and its paint tile."""
from pathlib import Path
import unreal as ue
import finish_graph as shared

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

    def vector(self, name, *value):
        return self.node(ue.MaterialExpressionVectorParameter, parameter_name=name, default_value=ue.LinearColor(*value))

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
graph = shared.Graph(mat)
role = graph.call("MF_VertexRole", {})
bend = graph.uv(3).part("y")
coat = graph.call("MF_Finish", {
    "Dye": shared.Pin(graph, dye), "Finish": graph.uv(0), "Light": graph.uv(1), "Rest": role("Rest"), "Role": role("Role"),
    # Flags, leaves and fire share this channel with the brushwork.
    "Amount": graph.below(bend, 0., .56, graph.below(2., bend, .26, bend))})
wear = graph.join(coat("BaseColor"), coat("Roughness")).node
seconds = g.scalar("BreezeSeconds", 0.)
vision = g.custom("Growing out of light", (tools / "vision.ush").read_text(), 3, {
    "Paint": wear, "Glow": g.mask(light, "r"), "Point": point,
    "Origin": g.node(ue.MaterialExpressionVectorParameter, parameter_name="Origin"),
    "Normal": g.node(ue.MaterialExpressionVertexNormalWS), "Eye": g.node(ue.MaterialExpressionCameraVectorWS),
    "Along": g.node(ue.MaterialExpressionVectorParameter, parameter_name="Along", default_value=ue.LinearColor(0., 0., 1., 0.)),
    "Height": g.scalar("Height", 0.), "Dream": g.scalar("Dream", 1.),
    "Seconds": seconds, "Dye": dye, "LocalXY": xy, "LocalZ": z, "Lamps": g.scalar("Lamps", 0.),
    "Detail": g.scalar("Detail", 1.), "Tint": g.vector("Tint", 1., .43, .075, 1.)},
    (("Base", 3), ("Mask", 1)))
stir = g.custom("Flags, fire and leaves", (tools / "stir.ush").read_text(), 3,
                {"LocalXY": xy, "LocalZ": z, "Seconds": graph.wind_time(seconds)})
turn = g.node(ue.MaterialExpressionTransform, transform_source_type=ue.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
              transform_type=ue.MaterialVectorCoordTransform.TRANSFORM_WORLD)
assert edit.connect_material_expressions(stir, "", turn, "")
g.out(turn, "WORLD_POSITION_OFFSET")
g.out(vision, "EMISSIVE_COLOR", "return")
g.out(vision, "BASE_COLOR", "Base")
g.out(vision, "OPACITY_MASK", "Mask")
for prop, output in (("NORMAL", "Normal"), ("AMBIENT_OCCLUSION", "AmbientOcclusion"), ("ROUGHNESS", "Roughness"),
                     ("METALLIC", "Metallic"), ("SPECULAR", "Specular")):
    graph.out(coat(output), prop)
assert catalog.save_loaded_asset(mat, False)

# The cloth of the Loom has a fixed weave. Two vertex interpolators carry the slope,
# emission and grain of the moving surface into the shared finish.
mat = material("M_Silk", ue.BlendMode.BLEND_OPAQUE, False)
g, graph = Graph(mat), shared.Graph(mat)
finish, light, stitch, binding = [g.uv(i) for i in range(4)]
dye = g.node(ue.MaterialExpressionVertexColor)
pins = {name: g.scalar(name, 1. if name in ("Columns", "Rows") else 0.)
        for name in ("Seconds", "Opened", "Woven", "Crossings", "Snag", "Torn", "Columns", "Rows")}
fold = g.custom("The two panels and their warp", (tools / "silk.ush").read_text(), 3, {
    "Stitch": stitch, "Binding": binding, "Light": light, "FinishUV": finish,
    "Rest": g.node(ue.MaterialExpressionLocalPosition), **pins}, (("Facing", 4), ("Thread", 4)))
g.out(fold, "WORLD_POSITION_OFFSET", "return")
carried = {}
for pin in ("Facing", "Thread"):
    carried[pin] = g.node(ue.MaterialExpressionVertexInterpolator)
    assert edit.connect_material_expressions(fold, pin, carried[pin], ""), pin
thread = shared.Pin(graph, carried["Thread"])
coat = graph.call("MF_Finish", {"Dye": shared.Pin(graph, dye), "Finish": graph.uv(0), "Light": graph.uv(1),
                                "Rest": thread.part("xyz"), "Role": 0., "Amount": thread.part("w")})
brocade = g.custom("Interlaced yarn", (tools / "brocade.ush").read_text(), 4, {
    "Stitch": stitch, "Binding": binding, "Base": graph.join(coat("BaseColor"), coat("Roughness")).node,
    "Facing": carried["Facing"], "Relief": (coat("Normal").node, "Normal"), "Dye": dye,
    "Patterns": g.scalar("Patterns", 0.), "Columns": pins["Columns"], "Rows": pins["Rows"]},
    (("StitchNormal", 3), ("StitchLight", 3)))
g.out(brocade, "EMISSIVE_COLOR", "StitchLight")
g.out(g.mask(brocade, "rgb"), "BASE_COLOR")
g.out(brocade, "NORMAL", "StitchNormal")
g.out(g.mask(brocade, "a"), "ROUGHNESS")
for prop, output in (("AMBIENT_OCCLUSION", "AmbientOcclusion"), ("METALLIC", "Metallic"), ("SPECULAR", "Specular")):
    graph.out(coat(output), prop)
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Trail", ue.BlendMode.BLEND_ADDITIVE, True)
g = Graph(mat)
trail = g.custom("Light along a line", (tools / "trail.ush").read_text(), 3, {
    "Pigment": g.node(ue.MaterialExpressionVertexColor), "Coord": g.uv(0), "Gain": g.uv(1),
    "Reach": g.scalar("Reach", 0.), "Power": g.scalar("Power", 1.), "Seconds": g.scalar("BreezeSeconds", 0.)})
g.out(trail, "EMISSIVE_COLOR")
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Smoke", ue.BlendMode.BLEND_TRANSLUCENT, True)
edit.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_NIAGARA_MESH_PARTICLES)
g = Graph(mat)
# Each particle has a thickness and a color of its own. Everything else leaves them at one.
tone = g.node(ue.MaterialExpressionDynamicParameter)
smoke = g.custom("A billow", (tools / "smoke.ush").read_text(), 1, {
    "Pigment": g.node(ue.MaterialExpressionVertexColor), "Coord": g.uv(0), "Gain": g.uv(1),
    "Pattern": (g.node(ue.MaterialExpressionParticleColor), "R"),
    "Sun": g.node(ue.MaterialExpressionVectorParameter, parameter_name="Sun",
                  default_value=ue.LinearColor(-.75, .5, 0., 0.)),
    "Lit": g.node(ue.MaterialExpressionVectorParameter, parameter_name="Lit",
                  default_value=ue.LinearColor(1.25, 1.02, .78, 1.)),
    "Seconds": g.scalar("BreezeSeconds", 0.), "Detail": g.scalar("Detail", 0.),
    "Thick": (tone, "Param1"), "Red": (tone, "Param2"), "Green": (tone, "Param3"), "Blue": (tone, "Param4")}, (("Shade", 3),))
soft = g.node(ue.MaterialExpressionDepthFade)
assert edit.connect_material_expressions(smoke, "return", soft, "Opacity")
assert edit.connect_material_expressions(g.scalar("Soft", 45.), "", soft, "FadeDistance")
g.out(smoke, "EMISSIVE_COLOR", "Shade")
g.out(soft, "OPACITY")
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Flame", ue.BlendMode.BLEND_TRANSLUCENT, True)
edit.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_NIAGARA_MESH_PARTICLES)
g = Graph(mat)
flame = g.custom("Fire on a card", (tools / "flame.ush").read_text(), 1, {
    "Fuel": g.uv(2),
    "Pigment": g.node(ue.MaterialExpressionVertexColor), "Coord": g.uv(0), "Gain": g.uv(1),
    "Seconds": g.scalar("BreezeSeconds", 0.)}, (("Shade", 3),))
g.out(flame, "EMISSIVE_COLOR", "Shade")
g.out(flame, "OPACITY", "return")
assert catalog.save_loaded_asset(mat, False)

# The open sea, thrown water, wet hide and the sky over them.
mat = material("M_Sea", ue.BlendMode.BLEND_OPAQUE, False)
mat.set_editor_property("tangent_space_normal", False)
g = Graph(mat)
stain = g.node(ue.MaterialExpressionVertexColor)
sea = g.custom("Water", (tools / "sea.ush").read_text(), 3, {
    "Dye": stain, "Thin": (stain, "A"), "Shift": g.uv(0), "Point": g.node(ue.MaterialExpressionWorldPosition),
    "Origin": g.vector("Origin", 0., 0., 0., 0.), "Flat": g.node(ue.MaterialExpressionVertexNormalWS),
    "Eye": g.node(ue.MaterialExpressionCameraVectorWS), "Seconds": g.scalar("BreezeSeconds", 0.),
    "Sun": g.vector("Sun", 0., -1., .3, 0.), "Light": g.vector("Light", .4, .5, .6, 1.),
    "Deep": g.vector("Deep", .004, .017, .024, 1.), "Glass": g.vector("Glass", .05, .42, .40, 1.),
    "Below": g.vector("Below", .18, .75, 1., 1.), "Rain": g.scalar("Rain", 0.), "Chop": g.scalar("Chop", 1.),
    "RippleStrength": g.scalar("RippleStrength", 1.)},
    (("Base", 3), ("Rough", 1), ("Normal", 3), ("Gloss", 1)))
for prop, output in (("EMISSIVE_COLOR", "return"), ("BASE_COLOR", "Base"), ("ROUGHNESS", "Rough"),
                     ("NORMAL", "Normal"), ("SPECULAR", "Gloss")):
    g.out(sea, prop, output)
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Hide", ue.BlendMode.BLEND_OPAQUE, False)
# Light comes through the fins. Everywhere else what comes through is black.
mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
edit.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
g, graph = Graph(mat), shared.Graph(mat)
dye = graph.add("VertexColor")
# coat_hide() in varnish.py packs these. A web keeps its thinness beside the finish.
code, alpha = graph.uv(3).part("y"), graph.vertex_alpha()
thin = graph.saturate((code - graph.round(code)) / .48)
rest = graph.join(graph.uv(2), graph.uv(3).part("x"))
role = graph.call("MF_PackedRole", {"Rest": rest, "Code": code, "Repeat": graph.uv(1).part("y")})
coat = graph.call("MF_Finish", {"Dye": dye, "Finish": graph.uv(0), "Light": graph.uv(1),
                                "Rest": role("Rest"), "Role": role("Role"), "Amount": .31})
wet = g.custom("Water on the hide", (tools / "wet.ush").read_text(), 3, {
    "Paint": graph.join(coat("BaseColor"), coat("Roughness")).node, "Relief": (coat("Normal").node, "Normal"),
    "Soft": graph.below(.02, thin, .4, alpha).node, "Side": (alpha.node, "A"), "Glow": graph.uv(1).part("x").node,
    "Thin": thin.node, "Point": g.node(ue.MaterialExpressionWorldPosition), "Eye": g.node(ue.MaterialExpressionCameraVectorWS),
    "Rest": rest.node, "Pupil": g.scalar("Pupil", .9), "Lid": g.scalar("Lid", .5), "Seconds": g.scalar("BreezeSeconds", 0.),
    "Wet": g.scalar("Wet", 1.), "Storm": g.scalar("Storm", 1.), "Scale": g.scalar("Scale", 1.)},
    (("Base", 3), ("Rough", 1), ("Normal", 3), ("Through", 3)))
for prop, output in (("EMISSIVE_COLOR", "return"), ("BASE_COLOR", "Base"), ("ROUGHNESS", "Rough"),
                     ("NORMAL", "Normal"), ("SUBSURFACE_COLOR", "Through")):
    g.out(wet, prop, output)
for prop, output in (("AMBIENT_OCCLUSION", "AmbientOcclusion"), ("METALLIC", "Metallic"), ("SPECULAR", "Specular")):
    graph.out(coat(output), prop)
assert catalog.save_loaded_asset(mat, False)

mat = material("M_Squall", ue.BlendMode.BLEND_MASKED, False)
edit.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
g, graph = Graph(mat), shared.Graph(mat)
dye, xy, z, finish = graph.add("VertexColor").node, graph.uv(2).node, graph.uv(3).node, graph.uv(0).node
role = graph.call("MF_VertexRole", {})
coat = graph.call("MF_Finish", {"Dye": shared.Pin(graph, dye), "Finish": shared.Pin(graph, finish), "Light": graph.uv(1),
                                "Rest": role("Rest"), "Role": role("Role"), "Amount": .31})
glow, seconds = graph.uv(1).part("x").node, g.scalar("BreezeSeconds", 0.)
squall = g.custom("A body of cloud", (tools / "squall.ush").read_text(), 3, {
    "Paint": graph.join(coat("BaseColor"), coat("Roughness")).node, "Relief": (coat("Normal").node, "Normal"), "Dye": dye,
    "FinishUV": finish, "Glow": glow, "Point": g.node(ue.MaterialExpressionWorldPosition),
    "Eye": g.node(ue.MaterialExpressionCameraVectorWS), "LocalXY": xy, "LocalZ": z, "Seconds": seconds,
    "Power": g.scalar("Power", 1.), "Fray": g.scalar("Fray", 1.), "Scale": g.scalar("Scale", 1.),
    "Height": g.scalar("Height", -100000.), "Fade": g.scalar("Fade", 0.), "Bare": g.scalar("Bare", 0.),
    "Grey": g.scalar("Grey", 0.), "Drawn": g.scalar("Drawn", 1000.), "Cleft": g.scalar("Cleft", 0.),
    "Gap": g.scalar("Gap", -100.), "Aslant": g.scalar("Aslant", 0.)},
    (("Base", 3), ("Rough", 1), ("Normal", 3), ("Mask", 1)))
for prop, output in (("EMISSIVE_COLOR", "return"), ("BASE_COLOR", "Base"), ("ROUGHNESS", "Rough"),
                     ("NORMAL", "Normal"), ("OPACITY_MASK", "Mask")):
    g.out(squall, prop, output)
for prop, output in (("AMBIENT_OCCLUSION", "AmbientOcclusion"), ("METALLIC", "Metallic"), ("SPECULAR", "Specular")):
    graph.out(coat(output), prop)
# The cloud swells and sinks, and the halves of a body that was cut lean away
# from each other.
apart = g.custom("Two halves", (tools / "swell.ush").read_text(), 3, {
    "LocalXY": xy, "LocalZ": z, "FinishUV": finish, "Glow": glow, "Out": g.node(ue.MaterialExpressionVertexNormalWS),
    "Seconds": seconds, "Swell": g.scalar("Swell", 0.), "Apart": g.vector("Apart", 0., 0., 0., 0.)})
g.out(apart, "WORLD_POSITION_OFFSET")
assert catalog.save_loaded_asset(mat, False)

# The landing film keeps its vertex inputs. The encounter supplies
# the same light, thickness and pattern through Niagara's mesh renderer.
for name, particles in (("M_Spume", False), ("M_Whitecaps", True)):
    mat = material(name, ue.BlendMode.BLEND_TRANSLUCENT, True)
    g = Graph(mat)
    if particles:
        edit.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_NIAGARA_MESH_PARTICLES)
        tone = g.node(ue.MaterialExpressionDynamicParameter)
        gain = g.node(ue.MaterialExpressionAppendVector)
        assert edit.connect_material_expressions(tone, "Param1", gain, "A")
        assert edit.connect_material_expressions(tone, "Param2", gain, "B")
        pigment = (g.node(ue.MaterialExpressionParticleColor), "RGB")
    else:
        pigment, gain = g.node(ue.MaterialExpressionVertexColor), g.uv(1)
    spume = g.custom("Thrown water", (tools / "spume.ush").read_text(), 1, {
        "Pigment": pigment, "Coord": g.uv(0), "Gain": gain,
        "Point": g.node(ue.MaterialExpressionWorldPosition), "Eye": g.node(ue.MaterialExpressionCameraVectorWS),
        "Origin": g.vector("Origin", 0., 0., -500., 0.), "Sun": g.vector("Sun", .8, -.35, .45, 0.),
        "Light": g.vector("Light", .2, .28, .36, 1.)}, (("Shade", 3),))
    soft = g.node(ue.MaterialExpressionDepthFade, fade_distance_default=30.)
    assert edit.connect_material_expressions(spume, "return", soft, "Opacity")
    g.out(spume, "EMISSIVE_COLOR", "Shade")
    g.out(soft, "OPACITY")
    assert catalog.save_loaded_asset(mat, False)

mat = material("M_Tempest", ue.BlendMode.BLEND_OPAQUE, True)
g = Graph(mat)
bolt = g.vector("Bolt", 0., -1., .3, 0.)
sky = g.custom("Clouds", (tools / "tempest.ush").read_text(), 3, {
    "Point": g.node(ue.MaterialExpressionWorldPosition), "Origin": g.vector("Origin", 0., 0., 0., 0.),
    "Seconds": g.scalar("BreezeSeconds", 0.), "Storm": g.scalar("Storm", 1.), "Sun": g.vector("Sun", 0., -1., .1, 0.),
    "Light": g.vector("Light", 1., .7, .4, 1.), "Tint": g.vector("Tint", 1., 1., 1., 1.), "Bolt": bolt, "Power": (bolt, "A")})
g.out(sky, "EMISSIVE_COLOR")
assert catalog.save_loaded_asset(mat, False)
ue.log("Quest surfaces M_Vision, M_Silk, M_Trail, M_Smoke, M_Flame, M_Sea, M_Hide, M_Squall, M_Spume, M_Whitecaps and M_Tempest")
