"""Build M_Meadow in Unreal. Mesh-local coordinates keep the grain attached to moving armor."""
from pathlib import Path
import unreal as ue

lib = ue.MaterialEditingLibrary
import os
defeat = os.environ.get("QUEST_BUILD_DEFEAT") == "1"
scenery = os.environ.get("QUEST_BUILD_SCENERY") == "1"
# The people of the Deep share their models. Hair and cloth are gray there, and each of them brings their own.
company = os.environ.get("QUEST_BUILD_COMPANY") == "1"
if scenery + defeat + company > 1:
    raise ValueError("Build one of the landscape, dissolving and company materials per invocation")
name = "M_Defeat" if defeat else "M_Verge" if scenery else "M_Company" if company else "M_Meadow"
tools = Path(__file__).resolve().parent
tile = "/Game/T_Fieldwork"
# Import once per material rebuild. Updating this map in-place keeps both
# ordinary and dissolving meshes on exactly the same workbench finish.
if (not defeat and os.environ.get("QUEST_IMPORT_PAINT") == "1") or not ue.EditorAssetLibrary.does_asset_exist(tile):
    task = ue.AssetImportTask()
    for key, value in dict(filename=str(tools.parent / "Art/Surfaces/Fieldwork.tga"),
                           destination_path="/Game", destination_name="T_Fieldwork",
                           replace_existing=True, automated=True, save=False).items():
        task.set_editor_property(key, value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    if "/Game/T_Fieldwork.T_Fieldwork" not in task.imported_object_paths:
        raise RuntimeError(f"Failed to import T_Fieldwork, got {task.imported_object_paths}")
    paint = ue.load_asset(tile)
    assert isinstance(paint, ue.Texture2D), task.imported_object_paths
    paint.set_editor_property("srgb", False)
    paint.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
    assert ue.EditorAssetLibrary.save_loaded_asset(paint, False)
paint = ue.load_asset(tile)
assert isinstance(paint, ue.Texture2D)
assert not paint.get_editor_property("srgb")
mat = ue.load_asset("/Game/"+name) if ue.EditorAssetLibrary.does_asset_exist("/Game/"+name) else (
    ue.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game", ue.Material, ue.MaterialFactoryNew()))
lib.delete_all_material_expressions(mat)
mat.set_editor_property("two_sided", True)
if name == "M_Meadow":
    lib.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_NIAGARA_MESH_PARTICLES)
if not scenery:
    lib.set_material_usage(mat, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)


def node(kind, x, y):
    return lib.create_material_expression(mat, kind, x, y)


def uv(index):
    coord = node(ue.MaterialExpressionTextureCoordinate, -900, index * 150)
    coord.set_editor_property("coordinate_index", index)
    return coord


def wire(src, dest, name=""):
    assert lib.connect_material_expressions(src, "", dest, name)


def mask(src, channels, x, y):
    comp = node(ue.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        comp.set_editor_property(c, c in channels)
    wire(src, comp)
    return comp


color = node(ue.MaterialExpressionVertexColor, -900, -220)
if company:
    # Alpha names the zone: 1 is left alone, .66 is hair and .33 is cloth. Hair fades into
    # skin along a brow, so its weight is a slope. Descent.h sends both colors.
    dyed = node(ue.MaterialExpressionCustom, -760, -420)
    dyed.set_editor_property("description", "The hair and the cloth of one person")
    dyed.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
    sources = {"Dye": (color, ""), "Zone": (color, "A")}
    for index, own in enumerate(("Hair", "Cloth")):
        shade = node(ue.MaterialExpressionVectorParameter, -1120, -560 + 180 * index)
        shade.set_editor_property("parameter_name", own)
        shade.set_editor_property("use_custom_primitive_data", True)
        shade.set_editor_property("primitive_data_index", 4 * index)
        sources[own] = (shade, "")
    pins = []
    for own in sources:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", own)
        pins.append(pin)
    dyed.set_editor_property("inputs", pins)
    dyed.set_editor_property("code", """
        float cloth = Zone < .45, hair = cloth ? 0. : saturate((1. - Zone) / .34);
        return Dye.rgb * lerp(1., 2. * Hair.rgb, hair) * lerp(1., 2. * Cloth.rgb, cloth);
    """)
    for own, (source, output) in sources.items():
        assert lib.connect_material_expressions(source, output, dyed, own)
    color = dyed
surface, light, xy, z = [uv(i) for i in range(4)]
wear = node(ue.MaterialExpressionCustom, -590, -240)
wear.set_editor_property("description", "Worn albedo and roughness")
wear.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT4)
texture = node(ue.MaterialExpressionTextureObject, -1090, 745)
texture.set_editor_property("texture", paint)
texture.set_editor_property("sampler_type", ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
grain = node(ue.MaterialExpressionTextureObject, -1090, 575)
grain.set_editor_property("texture", ue.load_asset("/Game/T_Grain"))
grain.set_editor_property("sampler_type", ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
inputs = {"GrainMap": grain, "LightUV": light, "Dye": color, "FinishUV": surface, "LocalXY": xy, "LocalZ": z,
          "Paint": texture, "WorldPoint": node(ue.MaterialExpressionWorldPosition, -1050, 940)}
pins = []
for name in inputs:
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", name)
    pins.append(pin)
wear.set_editor_property("inputs", pins)
extras = []
for output, dim in (("ReliefNormal", ue.CustomMaterialOutputType.CMOT_FLOAT3),
                    ("MetalFraction", ue.CustomMaterialOutputType.CMOT_FLOAT1),
                    ("Reflectance", ue.CustomMaterialOutputType.CMOT_FLOAT1),
                    ("Cavity", ue.CustomMaterialOutputType.CMOT_FLOAT1)):
    pin = ue.CustomOutput()
    pin.set_editor_property("output_name", output)
    pin.set_editor_property("output_type", dim)
    extras.append(pin)
wear.set_editor_property("additional_outputs", extras)
program = (tools / "coating.ush").read_text()
if company:
    program = "#define QUEST_SEPARATE_LAYER 1\n" + program
wear.set_editor_property("code", ("#define QUEST_FOLIAGE 1\n" if scenery else "") + program)
for name, src in inputs.items():
    wire(src, wear, name)

assert lib.connect_material_property(wear, "ReliefNormal", ue.MaterialProperty.MP_NORMAL)
assert lib.connect_material_property(wear, "Cavity", ue.MaterialProperty.MP_AMBIENT_OCCLUSION)
assert lib.connect_material_property(wear, "MetalFraction", ue.MaterialProperty.MP_METALLIC)
assert lib.connect_material_property(wear, "Reflectance", ue.MaterialProperty.MP_SPECULAR)
emit = node(ue.MaterialExpressionMultiply, -210, 340)
wire(color, emit, "A")
wire(mask(light, "r", -450, 400), emit, "B")
for source, prop in [
    (mask(wear, "rgb", -245, -230), ue.MaterialProperty.MP_BASE_COLOR),
    (mask(wear, "a", -245, 60), ue.MaterialProperty.MP_ROUGHNESS),
    (emit, ue.MaterialProperty.MP_EMISSIVE_COLOR),
]:
    assert lib.connect_material_property(source, "", prop)
if scenery:
    wind = node(ue.MaterialExpressionCustom, -214, 725)
    wind.set_editor_property("description", "Bending from individually weighted roots")
    wind.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
    seconds = node(ue.MaterialExpressionScalarParameter, -782, 867)
    seconds.set_editor_property("parameter_name", "BreezeSeconds")
    params = {"LocalXY": xy, "LocalZ": z, "Seconds": seconds}
    pins = []
    for key in params:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", key)
        pins.append(pin)
    wind.set_editor_property("inputs", pins)
    wind.set_editor_property("code", (tools / "breeze.ush").read_text())
    for key, src in params.items():
        wire(src, wind, key)
    assert lib.connect_material_property(wind, "", ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
if defeat:
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
    burn=node(ue.MaterialExpressionCustom,-420,720)
    burn.set_editor_property("output_type",ue.CustomMaterialOutputType.CMOT_FLOAT1)
    cut=node(ue.MaterialExpressionScalarParameter,-780,750)
    cut.set_editor_property("parameter_name","Height")
    params={"Point":node(ue.MaterialExpressionWorldPosition,-820,635),"H":cut}
    pins=[]
    for key in params:
        pin=ue.CustomInput()
        pin.set_editor_property("input_name",key)
        pins.append(pin)
    burn.set_editor_property("inputs",pins)
    burn.set_editor_property("code","""
        float3 p = Point*.085;
        float v = sin(p.y+p.z)*sin(p.x*1.34-p.z*.59)*19.0;
        return Point.z + v + 7.*sin(p.y*5.+sin(p.z*3.)) - H;
    """)
    for key,src in params.items(): wire(src,burn,key)
    assert lib.connect_material_property(burn,"",ue.MaterialProperty.MP_OPACITY_MASK)
    rim=node(ue.MaterialExpressionCustom,-160,800)
    rim.set_editor_property("output_type",ue.CustomMaterialOutputType.CMOT_FLOAT3)
    pin=ue.CustomInput()
    pin.set_editor_property("input_name","Cut")
    rim.set_editor_property("inputs",[pin])
    rim.set_editor_property("code","return float3(4.,1.27,.14)*saturate(1.-Cut/10.);")
    wire(burn,rim,"Cut")
    heat=node(ue.MaterialExpressionAdd,110,500)
    wire(emit,heat,"A")
    wire(rim,heat,"B")
    assert lib.connect_material_property(heat,"",ue.MaterialProperty.MP_EMISSIVE_COLOR)
assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)

ue.log(f"Quest surfaces {mat.get_name()} from {paint.get_name()}")
if not (defeat or scenery or company) and os.environ.get("QUEST_SURFACES_ONLY") != "1":
    # Soft discs in world space, depth-tested against the landscape.
    mat = (ue.load_asset("/Game/M_Haze") if ue.EditorAssetLibrary.does_asset_exist("/Game/M_Haze")
           else ue.AssetToolsHelpers.get_asset_tools().create_asset(
               "M_Haze", "/Game", ue.Material, ue.MaterialFactoryNew()))
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    glow = node(ue.MaterialExpressionCustom, -350, -110)
    glow.set_editor_property("description", "Atmospheric falloff")
    glow.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = {"Pigment": node(ue.MaterialExpressionVertexColor, -900, -150),
              "Coord": uv(0), "Gain": uv(1)}
    pins = []
    for name in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    glow.set_editor_property("inputs", pins)
    glow.set_editor_property("code", """
    float strength = saturate(1.-dot(Coord,Coord));
    return Pigment.rgb*Gain.x*strength*strength*strength;
    """)
    for name, src in inputs.items():
        wire(src, glow, name)
    assert lib.connect_material_property(glow, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)

    # Direct shadows come from the sun. This soft occlusion term anchors the
    # feet to the road even in the shadow of the arch, where sky light dominates.
    mat = (ue.load_asset("/Game/M_Contact") if ue.EditorAssetLibrary.does_asset_exist("/Game/M_Contact")
           else ue.AssetToolsHelpers.get_asset_tools().create_asset(
               "M_Contact", "/Game", ue.Material, ue.MaterialFactoryNew()))
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    contact = node(ue.MaterialExpressionCustom, -340, 60)
    contact.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT1)
    inputs = {"Coord": uv(0), "Gain": uv(1)}
    pins = []
    for name in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    contact.set_editor_property("inputs", pins)
    contact.set_editor_property("code", """
    float f=saturate(1.-dot(Coord,Coord));
    return f*f*Gain.x;
    """)
    for name, src in inputs.items():
        wire(src, contact, name)
    color = node(ue.MaterialExpressionVertexColor, -340, -140)
    assert lib.connect_material_property(color, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(contact, "", ue.MaterialProperty.MP_OPACITY)
    assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)
