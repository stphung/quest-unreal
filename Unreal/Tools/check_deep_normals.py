"""Export three small stones and check the corners that Unreal will read.

    python3 -B Unreal/Tools/check_deep_normals.py
"""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

try:
    import bpy
except ModuleNotFoundError:
    import host
    sys.exit(host.blender(__file__))

if not bpy.app.background:
    raise RuntimeError("Use a dedicated background Blender process.")
sys.path.insert(0, str(Path(__file__).resolve().parent))

from io_scene_fbx import parse_fbx
import numpy as np
from deepset import mason, studio
from deepset.kit import Model


def child(node, name):
    result, = [part for part in node.elems if part.id == name]
    return result


def values(node, name):
    return np.asarray(child(node, name).props[0])


def check(folder, seed):
    model = Model(f'Stone{seed}')
    mason.block(model, (-260, 320, 0), (12, 15, 12), mason.Stuff(0x887766), np.random.default_rng(seed), chips=3)
    original = studio.place(model)
    before = np.empty((len(original.data.loops), 3), np.float32)
    original.data.corner_normals.foreach_get('vector', before.ravel())
    bpy.data.objects.remove(original, do_unlink=True)
    # Even the two ends of a short edge can carry different amounts of light.
    model.parts['glow'] = [np.linspace(0, 1, model.count, dtype=np.float32)]
    path = studio.export(model, folder)
    root, _ = parse_fbx.parse(str(path))
    mesh = child(child(root, b'Objects'), b'Geometry')
    np.testing.assert_array_equal(values(mesh, b'Vertices').reshape(-1, 3), model.field('point') * studio.MIRROR)
    # Mirroring Y reverses each face. The FBX complements its last vertex index.
    faces = []
    for group in (model.tris, model.quads):
        indices = np.concatenate(group)[:, ::-1].copy()
        indices[:, -1] = ~indices[:, -1]
        faces.append(indices.ravel())
    raw = values(mesh, b'PolygonVertexIndex')
    np.testing.assert_array_equal(raw, np.concatenate(faces))
    index = np.where(raw < 0, ~raw, raw)
    layer = child(mesh, b'LayerElementNormal')
    normals = values(layer, b'Normals').reshape(-1, 3)[values(layer, b'NormalsIndex')]
    if len(normals) != len(index) or not np.isfinite(normals).all() or (np.linalg.norm(normals, axis=1) < 1e-4).any():
        raise ValueError(f'{model.name} lost a corner normal')
    kept = np.linalg.norm(before, axis=1) >= 1e-4
    np.testing.assert_array_equal(normals[kept], before[kept])
    wanted = model.field('normal')[index] * studio.MIRROR
    restored = ~kept & (np.linalg.norm(wanted, axis=1) >= 1e-4)
    np.testing.assert_allclose(normals[restored], wanted[restored], atol=1e-6)
    np.testing.assert_allclose(np.linalg.norm(normals[~kept], axis=1), 1, atol=1e-6)
    layers = [part for part in mesh.elems if part.id == b'LayerElementUV']
    fields = [('rough', 'metal'), ('glow', 'spec'), ('ember', 'wear'), ('order', None)]
    if len(layers) != len(fields):
        raise ValueError(f'{model.name} lost a material channel')
    for layer, (a, b) in zip(layers, fields):
        uv = values(layer, b'UV').reshape(-1, 2)[values(layer, b'UVIndex')]
        np.testing.assert_array_equal(uv[:, 0], model.field(a)[index])
        np.testing.assert_array_equal(uv[:, 1], 1 - model.field(b)[index] if b else 1)


studio.clean()
with TemporaryDirectory() as folder:
    # A control, a short edge parallel to the face normal and a collapsed chip.
    for seed in (0, 5, 6):
        check(folder, seed)
print('Three stones preserved their corner normals, winding and four material channels.')
