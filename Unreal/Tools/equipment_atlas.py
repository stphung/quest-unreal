"""Render Quest's equipped models as a transparent inventory sheet.

blender -b --factory-startup --python-exit-code 1 -P equipment_atlas.py -- MESH_DIR OUTPUT.png

A file named ROW-COLUMN.bin contains little-endian vertex and index counts,
then xyz, normal, linear RGB, roughness, metalness and emission (12 floats per
vertex) and an indexed triangle list (uint32). The game addresses the PNG
from its top left. The last row and absent entries are intentionally blank.
Only Blender and its bundled Python and NumPy are needed.
"""
from math import radians
from pathlib import Path
import re
import struct
import sys
import tempfile

import bpy
from mathutils import Euler, Vector
import numpy as np


GRID = 8
CELL = 128
SCALE = 3
PADDING = .08

# Yaw towards the tip, pitch up to show the crown, roll in the picture
# plane. The weapon runs from pommel at lower left to point at upper right.
VIEWS = (
    (-13, 8, 38),    # Weapon
    (-21, 14, -6),   # Armor
    (-34, 11, 0),    # Helmet
    (-15, 13, -29),  # Gloves
    (-21, 11, 0),    # Boots
    (-11, 5, 0),     # Amulet
    (9, -21, -7),    # Ring
)


# The shorter weapons read better slightly upright. The longest fill
# the diagonal, and the visor gets a little more face than the cap.
# Keys match the slot and model columns in Source/Quest/Armory.h.
OVERRIDES = {
    (0, 0): (-21, 8, 32),    # Sword
    (0, 3): (-17, 11, 34),   # Dagger
    (0, 4): (-6, 9, 44),     # Greatsword
    (0, 5): (-10, 6, 44),    # Spear
    (2, 1): (-48, 16, 0),    # Helm
    (2, 3): (-26, 11, 0),    # Coif
    (6, 3): (-13, -25, 8),   # Loop
    (6, 4): (2, -10, -2),    # Megingjord
}


def read_mesh(path, row, column):
    with path.open("rb") as stream:
        header = stream.read(8)
        if len(header) != 8:
            raise ValueError(f"{path}: truncated mesh header")
        count, index_count = struct.unpack("<II", header)
        if (count < 3 or index_count < 3 or index_count % 3 or
                path.stat().st_size != 8 + 48 * count + 4 * index_count):
            raise ValueError(f"{path}: invalid vertex or triangle counts")
        raw = np.fromfile(stream, "<f4", count * 12).reshape(count, 12)
        triangles = np.fromfile(stream, "<u4", index_count).reshape(-1, 3)
    if not np.isfinite(raw).all() or int(triangles.max()) >= count:
        raise ValueError(f"{path}: non-finite vertex or index outside the mesh")

    # Compare the face and smoothed normals before changing handedness.
    # Small curls at the grip can otherwise turn inward under the knuckles.
    points = raw[:, :3].astype(np.float64)[triangles]
    faces = np.cross(points[:, 2] - points[:, 0], points[:, 1] - points[:, 0])
    size = np.linalg.norm(faces, axis=1)
    normals = raw[:, 3:6]
    facing = np.einsum("ij,ij->i", faces, normals[triangles].mean(axis=1))
    if (np.any(size < 1.e-9) or np.any(facing < -.001 * size)
            or np.any(np.abs(np.linalg.norm(normals, axis=1) - 1.) > .015)):
        raise ValueError(f"{path}: collapsed face or invalid normal")

    # Source +Y points screen right and -X faces the player. The reflection
    # in this axis exchange also converts Unreal's clockwise triangle winding.
    yaw, pitch, roll = map(radians, OVERRIDES.get((row, column), VIEWS[row]))
    rotation = np.asarray(Euler((pitch, roll, yaw), "ZXY").to_matrix(), dtype=np.float32)
    positions = raw[:, [1, 0, 2]] @ rotation.T
    normals = raw[:, [4, 3, 5]] @ rotation.T
    normals /= np.maximum(1.e-8, np.linalg.norm(normals, axis=1, keepdims=True))

    # Frame the projected silhouette. A long sword must get the same gutter
    # as a domed helm, even when their depths are completely different.
    visible = positions[triangles.ravel()]
    low, high = visible.min(axis=0), visible.max(axis=0)
    extent = max(high[0] - low[0], high[2] - low[2])
    if extent < 1.e-6:
        raise ValueError(f"{path}: empty projection")
    positions -= (low + high) * .5
    positions *= (1. - 2. * PADDING - 1. / CELL) / extent
    return positions, normals, raw[:, 6:], triangles


def surface():
    mat = bpy.data.materials.new("Quest equipment")
    mat.use_nodes = True
    tree = mat.node_tree
    shader = tree.nodes.get("Principled BSDF").inputs
    for field, socket in (("Dye", "Base Color"), ("Roughness", "Roughness"),
                          ("Metal", "Metallic"), ("Glow", "Emission Strength")):
        attr = tree.nodes.new("ShaderNodeAttribute")
        attr.attribute_name = field
        if field == "Dye":
            tree.links.new(attr.outputs["Color"], shader[socket])
            tree.links.new(attr.outputs["Color"], shader["Emission Color"])
        else:
            tree.links.new(attr.outputs["Fac"], shader[socket])
    return mat


def studio():
    scene = bpy.data.scenes.new("Quest inventory portraits")
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 16
    scene.cycles.seed = 19
    scene.cycles.use_denoising = False
    scene.cycles.use_adaptive_sampling = False
    scene.cycles.max_bounces = 2
    scene.cycles.diffuse_bounces = 1
    scene.cycles.glossy_bounces = 1
    scene.render.film_transparent = True
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = scene.render.resolution_y = CELL * SCALE
    scene.render.image_settings.file_format = "OPEN_EXR"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.image_settings.color_depth = "16"
    scene.render.image_settings.exr_codec = "ZIP"
    scene.render.dither_intensity = 0.
    scene.world = bpy.data.worlds.new("Cool skylight")
    scene.world.color = (.39, .48, .67)
    scene.display_settings.display_device = "sRGB"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = .49

    def aim(data, position):
        obj = bpy.data.objects.new(data.name, data)
        scene.collection.objects.link(obj)
        obj.location = position
        obj.rotation_euler = (-Vector(position)).to_track_quat("-Z", "Y").to_euler()
        return obj

    camera = bpy.data.cameras.new("Orthographic portrait")
    camera.type = "ORTHO"
    camera.ortho_scale = 1.
    camera.clip_start = .01
    camera.clip_end = 32.
    scene.camera = aim(camera, (0., -8., 0.))

    # A broad warm key models the leather, a long cool strip catches the
    # bevels and the rear light separates the silhouette from dark menus.
    for name, position, width, height, watts, color in (
            ("Key", (-1.45, -1.85, 2.42), 3.2, 1.22, 126., (1., .84, .66)),
            ("Steel", (1.87, -1.34, .77), .83, 2.95, 53., (.57, .77, 1.)),
            ("Rim", (-.73, .69, 2.36), 3.3, .68, 122., (1., .78, .51)),
            ("Bounce", (.31, -1.9, -1.41), 3.86, 1.06, 17., (.51, .71, 1.))):
        light = bpy.data.lights.new(name, "AREA")
        light.shape = "RECTANGLE"
        light.size, light.size_y = width, height
        light.energy, light.color = watts, color
        aim(light, position)
    return scene


def portrait(scene, material, path, row, column, scratch):
    positions, normals, paint, faces = read_mesh(path, row, column)
    mesh = bpy.data.meshes.new(path.stem)
    mesh.from_pydata(positions.tolist(), [], faces.tolist())
    mesh.update()
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    mesh.normals_split_custom_set_from_vertices(normals.tolist())
    dye = mesh.color_attributes.new(name="Dye", type="FLOAT_COLOR", domain="POINT")
    rgba = np.ones((len(paint), 4), dtype=np.float32)
    rgba[:, :3] = np.maximum(0., paint[:, :3])
    dye.data.foreach_set("color", rgba.ravel())
    for i, field in enumerate(("Roughness", "Metal", "Glow")):
        attr = mesh.attributes.new(name=field, type="FLOAT", domain="POINT")
        attr.data.foreach_set("value", paint[:, i + 3].copy())
    mesh.materials.append(material)
    obj = bpy.data.objects.new(path.stem, mesh)
    scene.collection.objects.link(obj)
    try:
        # Rendering one object at a time prevents reflected neighbors,
        # contact shadows or framing from depending on the other slots.
        scene.render.filepath = str(scratch)
        status = bpy.ops.render.render(write_still=True, scene=scene.name)
        if "FINISHED" not in status:
            raise RuntimeError(f"{path}: render cancelled")
        image = bpy.data.images.load(str(scratch), check_existing=False)
        try:
            side = CELL * SCALE
            pixels = np.empty((side, side, 4), dtype=np.float32)
            image.pixels.foreach_get(pixels.ravel())
            if image.alpha_mode == "STRAIGHT":
                pixels[:, :, :3] *= pixels[:, :, 3:]
        finally:
            bpy.data.images.remove(image)
    finally:
        bpy.data.objects.remove(obj, do_unlink=True)
        bpy.data.meshes.remove(mesh)

    # Average premultiplied, scene-linear colors before tone mapping. Empty
    # samples contribute no fringe of black to the anti-aliased edge.
    tile = pixels.reshape(CELL, SCALE, CELL, SCALE, 4).mean(axis=(1, 3))
    if not np.isfinite(tile).all() or tile[:, :, 3].max() < .5:
        raise ValueError(f"{path}: empty or invalid miniature")
    # Thin weapons and spear shafts share more screen pixels with the
    # dark socket. Lift them before tone mapping, leaving alpha intact.
    if row == 0:
        tile[:, :, :3] *= 1.39
    return tile


def build(source, target):
    cells = []
    for path in sorted(source.glob("*.bin")):
        match = re.fullmatch(r"([0-6])-([0-7])\.bin", path.name)
        if not match:
            raise ValueError(f"{path}: expected ROW-COLUMN.bin, rows 0–6 and columns 0–7")
        cells.append((*map(int, match.groups()), path))
    # A partial export must not silently clear working portraits.
    header = Path(__file__).resolve().parents[1] / "Source/Quest/Armory.h"
    slots = header.read_text().split("Models[][Grid] = {", 1)[1].split("};", 1)[0]
    expected = {(row, col) for row, block in enumerate(re.findall(r"\{([^}]+)\}", slots))
                for col in range(block.count('TEXT("'))}
    found = {(row, column) for row, column, _ in cells}
    if not expected or expected != found:
        raise ValueError(f"{source}: missing cells {expected - found}, extra cells {found - expected}")
    if target.suffix.lower() != ".png":
        raise ValueError("Expected a PNG output path")
    target.parent.mkdir(parents=True, exist_ok=True)
    scene = studio()
    material = surface()
    size = GRID * CELL
    sheet = np.zeros((size, size, 4), dtype=np.float32)
    with tempfile.TemporaryDirectory(dir=target.parent, prefix=".inventory-") as work:
        for row, column, path in cells:
            x = column * CELL
            y = (GRID - 1 - row) * CELL  # Blender stores its bottom row first.
            tile = portrait(scene, material, path, row, column, Path(work) / f"{path.stem}.exr")
            sheet[y:y+CELL, x:x+CELL] = tile
            print(f"Rendered {path.name}", flush=True)

        atlas = bpy.data.images.new("Equipment", width=size, height=size,
                                    alpha=True, float_buffer=True)
        atlas.alpha_mode = "PREMUL"
        atlas.pixels.foreach_set(sheet.ravel())
        scene.render.image_settings.file_format = "PNG"
        scene.render.image_settings.color_mode = "RGBA"
        scene.render.image_settings.color_depth = "8"
        output = Path(work) / "equipment.png"
        atlas.save_render(str(output), scene=scene)
        output.replace(target)
    print(f"Wrote {target} ({len(cells)} miniatures, {size} x {size} RGBA)")


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(args) != 2 or not bpy.app.background:
        raise SystemExit("Use blender -b --factory-startup --python-exit-code 1 "
                         "-P equipment_atlas.py -- MESH_DIR OUTPUT.png")
    build(*(Path(arg).expanduser().resolve() for arg in args))
