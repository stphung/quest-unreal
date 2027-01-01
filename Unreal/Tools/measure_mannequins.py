"""Read the installed Simple mesh bind poses and the skin at each collar in Unreal."""
import json
from pathlib import Path

import unreal as ue


def measure(body):
    mesh = ue.load_asset(f"/Game/Characters/Mannequins/Meshes/SKM_{body}_Simple")
    bones = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem).list_bones(mesh)
    assert len(bones) == 89
    joints = {}
    for bone in bones:
        transform = bone.component_transform
        r, p = transform.rotation, transform.translation
        joints[str(bone.name)] = [str(bone.parent_name), [r.w, r.x, r.y, r.z], [p.x, p.y, p.z]]

    surface, status = ue.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        mesh, ue.DynamicMesh(), ue.GeometryScriptCopyMeshFromAssetOptions(), ue.GeometryScriptMeshReadLOD())
    assert status == ue.GeometryScriptOutcomePins.SUCCESS
    _, positions, _ = surface.get_all_vertex_positions(False)
    _, indices, _ = surface.get_all_triangle_indices(False)
    points = ue.GeometryScript_List.convert_vector_list_to_array(positions)
    triangles = ue.GeometryScript_List.convert_triangle_list_to_array(indices)
    section = {i: [v.x, v.y, v.z] for i, v in enumerate(points) if 145 < v.z < 166 and abs(v.x) < 14}
    faces = [[t.x, t.y, t.z] for t in triangles if t.x in section and t.y in section and t.z in section]
    weights = {i: {w.bone_index: w.weight for w in surface.get_vertex_bone_weights(i)[1]} for i in section}
    return dict(joints=joints, points=section, faces=faces, weights=weights)


Path(__file__).with_name("mannequins.json").write_text(json.dumps({k: measure(k) for k in ("Quinn", "Manny")}))
