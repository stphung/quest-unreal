"""Uncooked Unreal commandlet. Import the Blender armatures and vertex paint."""
from pathlib import Path
import os
import unreal as ue

folder=Path(__file__).resolve().parents[1]/'Saved'/'Sculpt'
for source in sorted(folder.glob("*.fbx")):
    if source.stem not in os.environ.get('QUEST_FIGURE',source.stem).split(','):
        continue
    # Story creatures are separate from the encounter registry.
    destination='/Game/Legends' if source.stem=='StormLeviathan' else '/Game/Figures'
    task=ue.AssetImportTask()
    opts=ue.FbxImportUI()
    for key,value in dict(automated_import_should_detect_type=False,import_mesh=True,
        import_as_skeletal=True,mesh_type_to_import=ue.FBXImportType.FBXIT_SKELETAL_MESH,
        import_materials=False,import_textures=False,import_animations=False,
        create_physics_asset=False).items():
        opts.set_editor_property(key,value)
    data=opts.get_editor_property('skeletal_mesh_import_data')
    data.set_editor_property('vertex_color_import_option',ue.VertexColorImportOption.REPLACE)
    data.set_editor_property('normal_import_method',ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    for key,value in dict(filename=str(source),destination_path=destination,
        destination_name=source.stem,automated=True,replace_existing=True,
        save=True,options=opts,factory=ue.FbxFactory()).items():
        task.set_editor_property(key,value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    ue.log(f'Quest import {task.imported_object_paths}')
    mesh=ue.load_asset(destination+'/'+source.stem)
    assert isinstance(mesh,ue.SkeletalMesh),source
    ue.EditorAssetLibrary.save_loaded_asset(mesh,False)
    ue.EditorAssetLibrary.save_loaded_asset(mesh.get_editor_property('skeleton'),False)
