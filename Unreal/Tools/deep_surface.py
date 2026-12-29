"""Build M_Deep in Unreal: the overworld's brushwork for the Deep's static scenery.

Every vertex carries paint and what glows in it. The light itself is live.
"""
from pathlib import Path
import unreal as ue

lib = ue.MaterialEditingLibrary
tools = Path(__file__).resolve().parent
paint = ue.load_asset("/Game/T_Fieldwork")
assert isinstance(paint, ue.Texture2D)


def build(name, works):
    path = "/Game/" + name
    mat = ue.load_asset(path) if ue.EditorAssetLibrary.does_asset_exist(path) else (
        ue.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game", ue.Material, ue.MaterialFactoryNew()))
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("tangent_space_normal", works)

    def node(kind, x, y, **props):
        made = lib.create_material_expression(mat, kind, x, y)
        for key, value in props.items():
            made.set_editor_property(key, value)
        return made

    def wire(src, dest, pin="", out=""):
        assert lib.connect_material_expressions(src, out, dest, pin), (name, pin)

    def mask(src, channels, x, y, out=""):
        comp = node(ue.MaterialExpressionComponentMask, x, y, **{c: c in channels for c in "rgba"})
        wire(src, comp, out=out)
        return comp

    def custom(code, inputs, kind, x, y, extras=()):
        made = node(ue.MaterialExpressionCustom, x, y, output_type=kind, code=code)
        pins = []
        for key in inputs:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", key)
            pins.append(pin)
        made.set_editor_property("inputs", pins)
        outs = []
        for key, wide in extras:
            pin = ue.CustomOutput()
            pin.set_editor_property("output_name", key)
            pin.set_editor_property("output_type", wide)
            outs.append(pin)
        if outs:
            made.set_editor_property("additional_outputs", outs)
        for key, src in inputs.items():
            src, out = src if isinstance(src, tuple) else (src, "")
            wire(src, made, key, out)
        return made

    F1, F2, F3, F4 = (getattr(ue.CustomMaterialOutputType, "CMOT_FLOAT" + str(i)) for i in (1, 2, 3, 4))
    uv = [node(ue.MaterialExpressionTextureCoordinate, -1500, i * 130, coordinate_index=i) for i in range(4)]
    world = node(ue.MaterialExpressionWorldPosition, -1700, 800)
    local = node(ue.MaterialExpressionTransformPosition, -1500, 800,
                 transform_source_type=ue.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                 transform_type=ue.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    wire(world, local)
    color = node(ue.MaterialExpressionVertexColor, -1500, -260)
    # Eight bits hold a dark tone better as its root.
    # What sleeps is stone. Its own color comes back when it wakes.
    sleep = node(ue.MaterialExpressionScalarParameter, -1500, -120, parameter_name="Sleep", default_value=0.)
    dye = custom("float3 d = C*C; return float4(lerp(d, float3(.92, .86, .84) * (.05 + .42 * sqrt(dot(d, float3(.3, .59, .11)))) * .5, Sleep), 1.);",
                 {"C": color, "Sleep": sleep}, F4, -1250, -260)
    height = custom("return float2(P.z, Light.y < 0. ? Turn.y : W.y);",
                    {"P": local, "Light": uv[1], "W": uv[2], "Turn": uv[3]}, F2, -1250, 760)
    texture = node(ue.MaterialExpressionTextureObject, -1250, 900, texture=paint, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
    grain = node(ue.MaterialExpressionTextureObject, -1250, 1030, texture=ue.load_asset("/Game/T_Grain"),
                 sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    program = "#define QUEST_SEPARATE_LAYER 1\n" + (tools / "coating.ush").read_text()
    inputs = {"GrainMap": grain, "LightUV": uv[1], "Dye": dye, "FinishUV": uv[0],
              "LocalXY": mask(local, "rg", -1250, 680), "LocalZ": height, "Paint": texture, "WorldPoint": world}
    if not works:
        # Halls.cpp opts in per component. Props and the tree share this material.
        inputs["Hot"] = uv[2]
        inputs["StoneRelief"] = node(ue.MaterialExpressionScalarParameter, -1250, 1780, parameter_name="StoneRelief",
                                     default_value=0., use_custom_primitive_data=True, primitive_data_index=0)
        program = "#define QUEST_DEEP_STONE 1\n" + program
    coat = custom(program, inputs,
                  F4, -800, -200, (("ReliefNormal", F3), ("MetalFraction", F1), ("Reflectance", F1), ("Cavity", F1)))

    def scalar(key, value, y):
        return node(ue.MaterialExpressionScalarParameter, -1250, y, parameter_name=key, default_value=value)
    ember = node(ue.MaterialExpressionVectorParameter, -1250, 1180, parameter_name="Ember", default_value=ue.LinearColor(1, .27, .05, 1))
    shine = custom("""
        float e = Hot.x;
        float3 fire = lerp(Ember, float3(1., .86, .62), .55 * smoothstep(.55, 1.15, e)) * e * (.35 + 1.5 * e);
        // The fire of a core runs up the root and leaves a tail.
        float d = P.z - Front;
        float run = Blaze * (d > 0. ? exp(-d / 45.) : exp(d / 420.));
        return Dye.rgb * Glow.x * (1. - Sleep) + fire * (Heat + run) + Ember * run * .16 * saturate(.2 + e);
        """, {"Dye": dye, "Hot": uv[2], "Glow": uv[1], "Sleep": sleep, "Ember": ember, "Heat": scalar("Heat", 1., 1090), "P": world, "Front": scalar("Front", 0., 1600), "Blaze": scalar("Blaze", 0., 1700)}, F3, -400, 300)
    stage = scalar("Stage", 2., 1300) if works else None
    if works:
        # The Gateway burns along the edge that is just opening.
        shine = custom("return Shine + Ember * Rim * saturate(1. - (Stage - Turn.x) / .07);",
                       {"Shine": shine, "Turn": uv[3], "Stage": stage, "Ember": ember, "Rim": scalar("Rim", 0., 1500)}, F3, -200, 300)
    for src, prop, out in ((mask(coat, "rgb", -400, -230), "BASE_COLOR", ""), (mask(coat, "a", -400, 60), "ROUGHNESS", ""), (coat, "METALLIC", "MetalFraction"),
                           (coat, "SPECULAR", "Reflectance"), (shine, "EMISSIVE_COLOR", ""), (coat, "NORMAL", "ReliefNormal"), (coat, "AMBIENT_OCCLUSION", "Cavity")):
        assert lib.connect_material_property(src, out, getattr(ue.MaterialProperty, "MP_" + prop)), (name, prop)
    if works:
        # A building shows its parts one after another. Each falls into place.
        mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
        seen = custom("return Stage >= Turn.x ? 1. : 0.;", {"Turn": uv[3], "Stage": stage}, F1, -400, 1200)
        assert lib.connect_material_property(seen, "", ue.MaterialProperty.MP_OPACITY_MASK)
        drop = custom("float t = saturate((Stage - Turn.x) / .055); float s = 1. - t; return float3(0., 0., Drop * s * s);",
                      {"Turn": uv[3], "Stage": stage, "Drop": scalar("Drop", 150., 1400)}, F3, -400, 1350)
        assert lib.connect_material_property(drop, "", ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    # The commandlet has no renderer. The game compiles the shaders when it first loads them.
    assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)


def card():
    """The hidden wall in front of a hall: plain paint, and a glow that nobody sees but the hall."""
    path = "/Game/M_DeepCard"
    mat = ue.load_asset(path) if ue.EditorAssetLibrary.does_asset_exist(path) else (
        ue.AssetToolsHelpers.get_asset_tools().create_asset("M_DeepCard", "/Game", ue.Material, ue.MaterialFactoryNew()))
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    paint = lib.create_material_expression(mat, ue.MaterialExpressionScalarParameter, -400, 0)
    glow = lib.create_material_expression(mat, ue.MaterialExpressionVectorParameter, -400, 200)
    flat = lib.create_material_expression(mat, ue.MaterialExpressionConstant, -400, 400)
    for made, key, value in ((paint, "Paint", .6), (glow, "Glow", ue.LinearColor(0, 0, 0, 1))):
        made.set_editor_property("parameter_name", key)
        made.set_editor_property("default_value", value)
    for made, out, prop in ((paint, "", "BASE_COLOR"), (glow, "", "EMISSIVE_COLOR"), (flat, "", "SPECULAR")):
        assert lib.connect_material_property(made, out, getattr(ue.MaterialProperty, "MP_" + prop)), prop
    assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)


build("M_Deep", False)
build("M_DeepWorks", True)
card()
