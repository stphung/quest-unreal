"""Build M_Meadow in Unreal. Mesh-local coordinates keep the grain attached to moving armor."""
import unreal as ue

lib = ue.MaterialEditingLibrary
import os
travel = os.environ.get("QUEST_BUILD_PASSAGE") == "1"
defeat = os.environ.get("QUEST_BUILD_DEFEAT") == "1"
name = "M_Passage" if travel else "M_Defeat" if defeat else "M_Meadow"
mat = ue.load_asset("/Game/"+name) if ue.EditorAssetLibrary.does_asset_exist("/Game/"+name) else (
    ue.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game", ue.Material, ue.MaterialFactoryNew()))
lib.delete_all_material_expressions(mat)
mat.set_editor_property("two_sided", True)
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
surface, light, xy, z = [uv(i) for i in range(4)]
wear = node(ue.MaterialExpressionCustom, -590, -240)
wear.set_editor_property("description", "Worn albedo and roughness")
wear.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT4)
inputs = {"Dye": color, "FinishUV": surface, "LocalXY": xy, "LocalZ": z}
pins = []
for name in inputs:
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", name)
    pins.append(pin)
wear.set_editor_property("inputs", pins)
wear.set_editor_property("code", """
// Two scales of continuous 3D value noise. LocalZ.y selects surface wear.
// Fade unresolved detail instead of letting the texture flicker in motion.
struct Grain {
    float hash3(float3 p) {
        p = frac(p * float3(.1031,.1030,.0973));
        p += dot(p, p.yxz + 33.33);
        return frac((p.x+p.y)*p.z);
    }
    float layer(float3 p) {
        float3 i = floor(p), f = smoothstep(0.,1.,frac(p));
        float4 a = float4(hash3(i), hash3(i+float3(1,0,0)),
                          hash3(i+float3(0,1,0)), hash3(i+float3(1,1,0)));
        i.z++;
        float4 b = float4(hash3(i), hash3(i+float3(1,0,0)),
                          hash3(i+float3(0,1,0)), hash3(i+float3(1,1,0)));
        float4 t = lerp(a,b,f.z);
        float2 v = lerp(t.xy,t.zw,f.y);
        return lerp(v.x,v.y,f.x)-.5;
    }
};
Grain g;
float3 q = float3(LocalXY,LocalZ.x);
// Short broken strokes on the local surface. Vary the angle and palette
// across a broad wash, and keep the fine shapes above a pixel.
float texel = length(fwidth(q));
float3 p = q * float3(.047,.036,.043);
float wash = g.layer(p);
float3 stroke = float3(q.x*.103, q.y*.064, (q.z+.39*q.y-.16*q.x)*.30+wash*2.8);
float marks = g.layer(stroke);
float bristles = g.layer(stroke*float3(2.3,1.4,2.1));
float broken = marks + bristles*.37*saturate(1.94-texel);
float light = smoothstep(.055,.17,broken+wash*.46);
float dark = smoothstep(.04,.19,-broken-wash*.76);
float w = LocalZ.y*(.58*wash + .21*light - .21*dark);
float3 dye = lerp(float3(.70,.80,1.),float3(1.08,1.00,.86),saturate(.62+w));
return float4(saturate(Dye.rgb*(1.+w)*dye),clamp(FinishUV.x+w*.1,.18,1.));
""")
for name, src in inputs.items():
    wire(src, wear, name)

emit = node(ue.MaterialExpressionMultiply, -210, 340)
wire(color, emit, "A")
wire(mask(light, "r", -450, 400), emit, "B")
for source, prop in [
    (mask(wear, "rgb", -245, -230), ue.MaterialProperty.MP_BASE_COLOR),
    (mask(surface, "g", -245, -100), ue.MaterialProperty.MP_METALLIC),
    (mask(wear, "a", -245, 60), ue.MaterialProperty.MP_ROUGHNESS),
    (mask(light, "g", -245, 178), ue.MaterialProperty.MP_SPECULAR),
    (emit, ue.MaterialProperty.MP_EMISSIVE_COLOR),
]:
    assert lib.connect_material_property(source, "", prop)
if travel:
    # Project the boundary between two overlapping environments onto a
    # vertical plane through the side camera. Lighting and contact shadows
    # use the same plane as the main pass. Characters always use M_Meadow.
    mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
    clip_node = node(ue.MaterialExpressionCustom, -350, 750)
    clip_node.set_editor_property("description", "Travel boundary")
    clip_node.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT1)
    edge=node(ue.MaterialExpressionScalarParameter,-800,790)
    side=node(ue.MaterialExpressionScalarParameter,-800,924)
    edge.set_editor_property("parameter_name","Boundary")
    side.set_editor_property("parameter_name","Direction")
    inputs={"Point": node(ue.MaterialExpressionWorldPosition,-800,652),"Edge":edge,"Side":side}
    pins=[]
    for name in inputs:
        pin=ue.CustomInput()
        pin.set_editor_property("input_name",name)
        pins.append(pin)
    clip_node.set_editor_property("inputs",pins)
    clip_node.set_editor_property("code", """
        float depth = (Point.x+1550.)*.987688 + (365.-Point.z)*.156434;
        return step(0., Side*(Point.y-Edge*depth/1570.));
    """)
    for name, src in inputs.items():
        wire(src,clip_node,name)
    assert lib.connect_material_property(clip_node,"",ue.MaterialProperty.MP_OPACITY_MASK)
elif defeat:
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

if not travel and not defeat:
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
