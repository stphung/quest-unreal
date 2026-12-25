"""Bind the game's Rowan sculpt to the actual film costume.

blender -b --factory-startup --disable-autoexec --python-exit-code 1 \
    -P rowan.py -- /path/Meadow.blend /path/Saved/DepartureParts cache/Rowan.bin

Coordinates in the cache are centimetres in the film's right/up/back basis.
The face keeps the game's Blink, Focus and Jaw controls. Additional channels
describe the flexible portions of the Asprika mantle, plume and gauntlet.
All inputs are read-only. This target is generated locally, never committed.
"""
from pathlib import Path
import os
import struct
import sys
import tempfile

import bpy
import numpy as np


PARTS = ("Legs", "Chest", "Arm", "Shoulder", "Vambrace", "RightGlove",
         "LeftGlove", "Weapon", "Cape", "OffHand", "Headgear", "RearBoot",
         "LeadBoot", "RearShin", "LeadShin")
# See Rowan::material in hero.hpp.
CLOTH, STEEL, GOLD, HIDE, SKIN, EYE, HAIR, GEM, FLAME = range(9)


def encode(rgb):
    linear = np.clip(rgb, 0, 1)
    return np.where(linear <= .0031308, linear * 12.92, 1.055 * linear**(1 / 2.4) - .055)


def field(data, channel, columns=1, kind=np.float32):
    values = np.empty(len(data) * columns, dtype=kind)
    data.foreach_get(channel, values)
    return values.reshape(-1, columns) if columns > 1 else values


def section(name, points, faces, keep):
    take = keep[faces].all(axis=1)
    if not take.any():
        raise ValueError(f"No geometry in {name}")
    used, back = np.unique(faces[take].ravel(), return_inverse=True)
    return name, points[used], back.reshape(-1, 3)


def sculpt(path):
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False)
    obj = bpy.data.objects["Rowan"]
    geo = obj.data
    geo.calc_loop_triangles()
    v = np.zeros((len(geo.vertices), 13), dtype='<f4')
    for key, offset in (("co", 0), ("normal", 3)):
        v[:, offset:offset + 3] = field(geo.vertices, key, 3)[:, [1, 2, 0]] * [-1, 1, -1]
    v[:, 6:9] = encode(field(geo.color_attributes['Dye'].data, "color", 4)[:, :3])
    part = field(geo.attributes['part_index'].data, 'value', kind=np.int32)
    finish = field(geo.attributes['finish_index'].data, 'value', kind=np.int32)
    v[:, 12] = np.take([CLOTH, SKIN, HAIR, EYE, SKIN, HIDE, CLOTH, SKIN, EYE, GOLD], finish)
    groups = {obj.vertex_groups[name].index: i for i, name in enumerate(('Blink', 'Focus', 'Jaw'))}
    for vertex in geo.vertices:
        for group in vertex.groups:
            if group.group in groups:
                v[vertex.index, 9 + groups[group.group]] = group.weight
    faces = field(geo.loop_triangles, 'vertices', 3, np.int32)
    for i, name in enumerate(('Tunic', 'SleeveR', 'SleeveL', None, None, 'Face', 'Neck',
                              None, None, 'RearLeg', 'LeadLeg')):
        # The hand, bracers and boots are covered by their rigid shells.
        if name:
            yield section(name, v, faces, part == i)


def gear(path):
    name = path.stem
    with path.open('rb') as src:
        count, indices = struct.unpack('<II', src.read(8))
        if (count == 0 or indices == 0 or indices % 3 or
                path.stat().st_size != 8 + 48 * count + 4 * indices):
            raise ValueError(f"Invalid departure export {name}")
        raw = np.fromfile(src, '<f4', count * 12).reshape(-1, 12)
        faces = np.fromfile(src, '<u4').reshape(-1, 3)
        if faces.max() >= count or not np.isfinite(raw).all():
            raise ValueError(f"Invalid triangles in {name}")

    v = np.zeros((count, 13), dtype='<f4')
    v[:, :6] = raw[:, [0, 2, 1, 3, 5, 4]] * [-1, 1, -1, -1, 1, -1]
    rgb = encode(raw[:, 6:9])
    v[:, 6:9] = rgb
    surface = v[:, 12]
    r, g, b = rgb.T
    rough, metal, glow = raw[:, 9:].T
    surface[rough < .9] = HIDE
    surface[metal > .32] = STEEL
    surface[(metal > .32) & (r > b * 1.25)] = GOLD
    surface[glow > .27] = GEM
    surface[glow > 1.] = FLAME

    if name == 'Headgear':
        # The in-game temple piece is modelled only on the side facing
        # the field camera. Complete the reverse side for the turn home.
        which = np.arange(count)
        temple = (which >= 7116) & (which < 8915)
        if count != 11249 or v[temple, 0].min() < 11:
            raise ValueError("The helm ornament changed. Refit the reverse face.")
        _, back, reflected = section(name, v, faces, temple)
        back[:, [0, 3]] *= -1
        # Four swept locks made from 23 sections of 19 vertices each.
        plume = np.arange(4 * 23 * 19)
        v[-len(plume):, 9] = (plume // 19 % 23) / 22.
        v[-len(plume):, 10] = plume // (19 * 23)
        surface[-len(plume):] = HAIR
        v = np.concatenate((v, back))
        faces = np.concatenate((faces, reflected[:, ::-1] + count))
    if name in ('RightGlove', 'LeftGlove'):
        # Retain the open-order information in the original five finger
        # grids. Hinging behind the inlaid plates preserves the knuckles.
        first = 39 * (21 + 6) + 36 * (16 + 6)
        digits = v[first:first + 5 * 37 * 19].reshape(5, 37, 19, -1)
        if not np.allclose(digits[:, 0, [0, 9], 1].mean(axis=1),
                           [7.46, 2.60, -2.26, -7.12, 1.96], atol=.05):
            raise ValueError("The gauntlet changed. Refit the curled fingers.")
        # The field glove is a solid fist. Separate the padded palm from the
        # signet and its backing so only the lining yields to the wider lever.
        v[:first, 11] = 1.
        digits[:, :, :, 9] = np.arange(1, 6)[:, None, None]
        digits[:, :, :, 10] = np.linspace(0, 1, 37)[None, :, None]
    if name == 'Shoulder':
        cap = v[:49 * 21, :3].reshape(21, 49, 3)
        if not (np.allclose(cap[:, 0], cap[:, 48], atol=.002) and
                np.allclose(cap[12, 24], [2.75, 7.79, 28.27], atol=.08)):
            raise ValueError("The shoulder dome changed. Refit the rear flutes.")
    if name == 'Cape':
        if count != 57 * 45 + 2 * 9 * 39:
            raise ValueError("The cut of Asprika changed. Refit the hem.")
        folds = v[:57 * 45].reshape(45, 57, -1)
        folds[:, :, 9] = np.linspace(-1, 1, 57)[None, :]
        folds[:, :, 10] = np.r_[np.arange(26) * .028, np.linspace(.728, 1., 19)][:, None]
        silk = v[57 * 45:].reshape(2, 39, 9, -1)
        silk[:, :, :, 9] = np.linspace(0, 1, 9)[None, None, :]
        silk[:, :, :, 10] = np.linspace(0, 1, 39)[None, :, None]
        silk[:, :, :, 11] = np.arange(1, 3)[:, None, None]
    return name, v, faces


def reduce(source, size):
    # Collapse only shared local cells for the distant launch views.
    # Retaining the generated bind-space controls keeps the pose in sync.
    name, v, f = source
    if size == 0:
        return source
    cells = np.rint(v[:, :3] / size).astype(np.int32)
    _, keep, table = np.unique(cells, axis=0, return_index=True, return_inverse=True)
    faces = table.ravel()[f]
    take = (faces != np.roll(faces, 1, axis=1)).all(axis=1)
    if not take.any():
        raise ValueError(f"{name} collapsed in the distant shot")
    return name, v[keep], faces[take]


def pack(meadow, parts, target):
    models = list(sculpt(meadow))
    models.extend(gear(parts / f"{name}.bin") for name in PARTS)
    target.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as temp:
        path = Path(temp) / "Rowan.bin"
        with path.open("wb") as out:
            out.write(struct.pack('<4sI', b'RW07', len(models)))
            for size in (0., 2.7, 6.5):
                total = 0
                for model in models:
                    name, v, f = reduce(model, size)
                    if not np.isfinite(v).all():
                        raise ValueError(f"{name} contains invalid geometry")
                    out.write(struct.pack('<16sII', name.encode(), len(v), f.size))
                    v.astype('<f4', copy=False).tofile(out)
                    f.astype('<u4', copy=False).tofile(out)
                    total += len(f)
                print(f"Rowan · {len(models)} sections, {total:,} triangles at {size:g} cm")
        os.replace(path, target)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    if len(args) != 3 or not bpy.app.background:
        raise SystemExit("Run in background Blender with -- Meadow.blend DepartureParts cache/Rowan.bin")
    pack(*(Path(name).expanduser().resolve() for name in args))
