"""Uncooked Unreal commandlet. Import one piece of the Deep's scenery with its paint and its lamps."""
import unreal as ue


def bring(source, folder='/Game/Deep'):
    path = f'{folder}/{source.stem}'
    # Over an old mesh Unreal keeps the color of every vertex that stayed in its place and paints the others white.
    if ue.EditorAssetLibrary.does_asset_exist(path) and not ue.EditorAssetLibrary.delete_asset(path):
        raise RuntimeError(f'Unable to replace {path}')
    task = ue.AssetImportTask()
    options = ue.FbxImportUI()
    for key, value in dict(automated_import_should_detect_type=False, import_mesh=True, import_as_skeletal=False, mesh_type_to_import=ue.FBXImportType.FBXIT_STATIC_MESH,
                           import_materials=False, import_textures=False, import_animations=False).items():
        options.set_editor_property(key, value)
    data = options.get_editor_property('static_mesh_import_data')
    for key, value in dict(vertex_color_import_option=ue.VertexColorImportOption.REPLACE, normal_import_method=ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                           combine_meshes=True, generate_lightmap_u_vs=False, auto_generate_collision=False, build_nanite=False, remove_degenerates=False,
                           reorder_material_to_fbx_order=False, distance_field_resolution_scale=.5).items():
        data.set_editor_property(key, value)
    for key, value in dict(filename=str(source), destination_path=folder, destination_name=source.stem, automated=True, replace_existing=True, save=False, options=options,
                           factory=ue.FbxFactory()).items():
        task.set_editor_property(key, value)

    # The FBX factory builds the mesh, broadcasts this event, then calls
    # PostEditChange. Cache the first distance field before that second build.
    def finish(_factory, asset):
        if isinstance(asset, ue.StaticMesh):
            ue.SystemLibrary.execute_console_command(None, 'Editor.AsyncAssetCompilationFinishAll')

    imported = ue.get_editor_subsystem(ue.ImportSubsystem).on_asset_post_import
    imported.add_callable(finish)
    try:
        ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    finally:
        imported.remove_callable(finish)
    mesh = ue.load_asset(path)
    if not isinstance(mesh, ue.StaticMesh):
        raise RuntimeError(f'No mesh imported for {source.name}')
    count = mesh.get_num_vertices(0)
    if count <= 0:
        raise RuntimeError(f'{source.name} arrived without a shape')
    ue.log(f'Quest scenery {path}: {count} vertices')
    if not ue.EditorAssetLibrary.save_loaded_asset(mesh, False):
        raise RuntimeError(f'Unable to save {path}')
    package = mesh.get_outermost()
    del mesh, task, options, data
    ue.EditorLoadingAndSavingUtils.unload_packages([package])
