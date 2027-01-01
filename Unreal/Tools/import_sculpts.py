"""Uncooked Unreal commandlet. Import the Blender armatures and vertex paint."""
from pathlib import Path
import os
import runpy
import unreal as ue

def selection():
    """Direct Blender export imports can select a subset by name."""
    folder = Path(__file__).resolve().parents[1] / 'Art/Sculpt'
    names = os.environ.get('QUEST_FIGURE')
    wanted = set(names.split(',')) if names is not None else None
    for source in sorted(folder.glob("*.fbx")):
        if wanted is None or source.stem in wanted:
            yield source


meshes=ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
pending=[]
for source in globals().get("sources", selection()):
    if source.stem.startswith('Deep') and source.stem!='DeepSiren':
        # Scenery never bends, so it arrives as a static mesh. The Deep Siren is a monster.
        runpy.run_path(str(Path(__file__).with_name('import_scenery.py')))['bring'](source)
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
        save=False,options=opts,factory=ue.FbxFactory()).items():
        task.set_editor_property(key,value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    # An FBX payload failure can leave an empty SkeletalMesh beside a valid
    # skeleton. Verify the new geometry before replacing the package on disk.
    path=destination+'/'+source.stem
    if path+'.'+source.stem not in task.imported_object_paths:
        raise RuntimeError(f'No mesh imported for {source.name}')
    mesh=ue.load_asset(path)
    if not isinstance(mesh,ue.SkeletalMesh) or not mesh.get_editor_property('skeleton'):
        raise RuntimeError(f'Missing skeletal mesh or skeleton for {source.name}')
    vertices=meshes.get_num_verts(mesh,0)
    if vertices <= 0:
        raise RuntimeError(f'Empty base mesh for {source.name}')
    ue.log(f'Quest import {task.imported_object_paths} ({vertices} vertices)')
    # One that is also filmed from a hand's breadth away has more detail than a
    # fight shows. Smaller sizes and the rays of bounced light use less of it.
    if vertices > 300000:
        mesh.set_editor_property('ray_tracing_min_lod',2)
        if not meshes.regenerate_lod(mesh,3,False,False) or meshes.get_lod_count(mesh)!=3:
            raise RuntimeError(f'Unable to make the coarser models of {source.name}')
        ue.log(f'Quest import coarser {[meshes.get_num_verts(mesh,I) for I in (1,2)]}')
    skeleton=mesh.get_editor_property('skeleton')
    if source.stem in ('Aspen', 'Rowan'):
        # Tailor fits every helmet to the standing figure. Keep the imported
        # Head axes and apply the inverse bind once on the equipped component.
        previous = [s for s in meshes.list_sockets(mesh) if s.name.casefold() == 'helmet']
        if previous:
            if len(previous) != 1 or not previous[0].is_on_skeleton:
                raise RuntimeError(f'{source.stem}/Helmet has a duplicate or mesh override. Review before reimport')
            meshes.remove_sockets(mesh, ['Helmet'])
        meshes.add_socket(mesh, 'Helmet', 'Head', ue.Transform(), True)
    if not (ue.EditorAssetLibrary.save_loaded_asset(mesh,False)
            and ue.EditorAssetLibrary.save_loaded_asset(skeleton,False)):
        raise RuntimeError(f'Unable to save the imported model and skeleton for {source.name}')
    # Every model stays in memory otherwise, and several editors import at once.
    pending+=[mesh.get_outermost(),skeleton.get_outermost()]
    if len(pending)>=24:
        del mesh,skeleton,task,opts,data
        ue.EditorLoadingAndSavingUtils.unload_packages(pending)
        pending=[]
