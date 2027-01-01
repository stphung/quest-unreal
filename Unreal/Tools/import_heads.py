"""Bind Quest's heads to the same Skeleton asset as both installed mannequin meshes."""

from pathlib import Path

import unreal as u

import validate_scenery

src = Path(__file__).parent
L = u.MaterialEditingLibrary
E = u.EditorAssetLibrary
T = u.AssetToolsHelpers.get_asset_tools()
S = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
base = "/Game/Characters/Mannequins"


def asset(path):
    obj = u.load_asset(path)
    if not obj:
        raise ValueError("Could not open " + path)
    return obj


def put(a, **props):
    for k, v in props.items():
        a.set_editor_property(k, v)
    return a


def save(a):
    assert E.save_loaded_asset(a, False), a
    return a


skeleton = asset(base + "/Meshes/SK_Mannequin")


def task(path, destination, opts=None):
    file = Path(path)
    assert file.exists()
    t = put(
        u.AssetImportTask(),
        filename=str(file),
        destination_path=destination,
        destination_name=file.stem,
        automated=True,
        replace_existing=True,
        save=False,
    )
    if opts is not None:
        put(t, factory=u.FbxFactory(), options=opts)
    T.import_asset_tasks([t])
    full = destination + "/" + file.stem
    assert full + "." + file.stem in t.imported_object_paths, full
    return asset(full)


def bring(fbx, destination):
    ui = put(
        u.FbxImportUI(),
        automated_import_should_detect_type=False,
        import_mesh=True,
        import_as_skeletal=True,
        mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
        skeleton=skeleton,
        import_materials=False,
        import_textures=False,
        import_animations=False,
        create_physics_asset=False,
    )
    data = ui.get_editor_property("skeletal_mesh_import_data")
    put(
        data,
        vertex_color_import_option=u.VertexColorImportOption.REPLACE,
        normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS,
        import_morph_targets=True,
        update_skeleton_reference_pose=False,
        use_t0_as_ref_pose=False,
        convert_scene=True,
        force_front_x_axis=False,
    )
    anim = ui.get_editor_property("anim_sequence_import_data")
    put(anim, add_curve_metadata_to_skeleton=False)
    return task(fbx, destination, ui)


def master():
    mat = T.create_asset("M_Portrait", "/Game/Aspen/Heads", u.Material, u.MaterialFactoryNew())
    L.delete_all_material_expressions(mat)
    L.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)

    def node(name, x, y, **kw):
        obj = L.create_material_expression(mat, getattr(u, "MaterialExpression" + name), x, y)
        assert obj, name
        return put(obj, **kw)

    def scalar(name, v, x, y, group="Surface"):
        return node("ScalarParameter", x, y, parameter_name=name, default_value=v, group=group)

    def plug(output, target, slot="", key=""):
        assert L.connect_material_expressions(output, key, target, slot), (slot, key)

    def root(target, name):
        assert L.connect_material_property(target, "", getattr(u.MaterialProperty, "MP_" + name))

    pigment = node("VertexColor", -980, -280)
    hue = node(
        "VectorParameter",
        -960,
        -60,
        parameter_name="Tint",
        default_value=u.LinearColor(0.7, 0.7, 0.7, 1.0),
        group="Surface",
    )
    mul = node("Multiply", -548, -230)
    plug(pigment, mul, "A")
    plug(hue, mul, "B")
    root(mul, "BASE_COLOR")
    root(scalar("Metallic", 0.0, -490, -42), "METALLIC")
    root(scalar("Specular", 0.36, -472, 87), "SPECULAR")
    root(scalar("Roughness", 0.6, -456, 219), "ROUGHNESS")
    return save(mat)


def finish(dest, hero, studio, name, tint, roughness, specular, metallic):
    label = "MI_" + hero + name
    path = dest + "/" + label
    m = (
        asset(path)
        if E.does_asset_exist(path)
        else T.create_asset(label, dest, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    )
    L.set_material_instance_parent(m, studio)
    assert L.set_material_instance_vector_parameter_value(m, "Tint", u.LinearColor(*tint, 1.0))
    for attr, num in [("Roughness", roughness), ("Specular", specular), ("Metallic", metallic)]:
        assert L.set_material_instance_scalar_parameter_value(m, attr, num)
    L.update_material_instance(m)
    return save(m)


def collar(dest, body, mesh):
    # Clip in reference space so the opening follows the moving neck.
    manny = body == "Manny"
    height = 157.15 if manny else 156.0
    m = E.duplicate_asset(base + "/Materials/M_Mannequin", dest + "/M_" + body + "_OpenCollar")

    def node(name, x, y, **kw):
        obj = L.create_material_expression(m, getattr(u, "MaterialExpression" + name), x, y)
        assert obj, name
        return put(obj, **kw)

    def plug(output, target, slot="", key=""):
        assert L.connect_material_expressions(output, key, target, slot), (slot, key)

    p = node("PreSkinnedPosition", -1560, 1750)
    if manny:
        axis = node("Constant3Vector", -1620, 1950, constant=u.LinearColor(0.0, 0.40, 1.0, 0.0))
        h = node("DotProduct", -1320, 1750)
        plug(p, h, "A")
        plug(axis, h, "B")
    else:
        h = node("ComponentMask", -1320, 1750, r=False, g=False, b=True)
        plug(p, h)
    iv = node("VertexInterpolator", -1088, 1750)
    plug(h, iv)
    v = node("ScalarParameter", -1120, 1550, parameter_name="Collar Height", default_value=height, group="Neck")
    b = node("Subtract", -820, 1610)
    plug(v, b, "A")
    plug(iv, b, "B")
    op = node("Sign", -545, 1610)
    plug(b, op)
    assert L.connect_material_property(op, "", u.MaterialProperty.MP_OPACITY_MASK)
    save(m)

    for i, sl in enumerate(list(mesh.materials)[: 1 if manny else 2]):
        path = dest + f"/MI_{body}_Collar0{i+1}"
        mi = E.duplicate_asset(sl.material_interface.get_path_name().split(".")[0], path)
        L.set_material_instance_parent(mi, m)
        L.set_material_instance_scalar_parameter_value(mi, "Collar Height", height)
        L.update_material_instance(mi)
        save(mi)


def bones(mesh):
    return {str(b.name): str(b.parent_name) for b in S.list_bones(mesh)}


def install(hero, body, key, studio):
    dest = f"/Game/{hero}/Heads"
    suit = asset(base + f"/Meshes/SKM_{body}_Simple")
    collar(dest, body, suit)
    mats = {
        name: finish(dest, hero, studio, name, *values)
        for name, values in {
            "Portrait": ((0.74, 0.743, 0.755), 0.56, 0.33, 0.0),
            "Locks": ((0.68, 0.71, 0.74), 0.44, 0.38, 0.0),
            "Iris": ((0.88, 0.88, 0.9), 0.21, 0.45, 0.0),
        }.items()
    }
    if hero == "Aspen":
        mats["Pins"] = finish(dest, hero, studio, "Gold", (0.94, 0.86, 0.68), 0.29, 0.48, 0.9)
    m = bring(src / (key + ".fbx"), dest)
    settings = S.get_lod_build_settings(m, 0)
    put(
        settings,
        recompute_normals=False,
        recompute_tangents=False,
        use_mikk_t_space=False,
        compute_weighted_normals=False,
        use_high_precision_tangent_basis=True,
        use_high_precision_skin_weights=True,
    )
    S.set_lod_build_settings(m, 0, settings)
    slots = list(m.materials)
    for sl in slots:
        sl.material_interface = mats[str(sl.material_slot_name)]
    put(m, materials=slots)

    for level in (1, 2):
        assert S.import_lod(m, level, str(src / f"{key}_LOD{level}.fbx")) == level
    assert m.skeleton == suit.skeleton == skeleton and len(bones(m)) == 89 and bones(m) == bones(suit)
    # Check the actual imported bind, including any FBX precision repair by the importer.
    rest = {str(b.name): b.component_transform for b in S.list_bones(suit)}
    for bone in S.list_bones(m):
        a, b = bone.component_transform, rest[str(bone.name)]
        offset = a.translation - b.translation
        assert offset.x**2 + offset.y**2 + offset.z**2 < .05**2, bone.name
        r, q = a.rotation, b.rotation
        assert abs(r.x*q.x + r.y*q.y + r.z*q.z + r.w*q.w) > .999999, bone.name
    lods = list(S.list_lo_ds(m))
    assert len(lods) == 3 and lods[0].num_triangles > lods[1].num_triangles > lods[2].num_triangles
    for lod in lods:
        parts = {
            str(section.material_slot_name): section.num_triangles for section in S.list_sections(m, lod.index)
        }
        assert not lod.is_generated and parts.get("Iris", 0) > 1700, parts
        u.log(f"{hero} LOD{lod.index} {lod.num_triangles} triangles {parts}")
    save(m)
    validate_scenery.require(dest)


studio = master()
install("Aspen", "Quinn", "SK_AspenMainHead", studio)
install("Rowan", "Manny", "SK_RowanHead", studio)
(src / "heads.complete").write_text("ok\n")
