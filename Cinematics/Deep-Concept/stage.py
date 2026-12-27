"""Stage for the Deep concept film. Metres, X right, Y away from camera, Z up.

Characters come from the generated bestiary and warband libraries. Their painted
colour and finish channels are read exactly as Unreal's M_Meadow reads them.
Everything else here is built from code: rock, timber, the root, cores, light.
"""
from functools import lru_cache
from math import atan2, cos, degrees, exp, hypot, pi, radians, sin, sqrt, tau
from pathlib import Path
import os
import random

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector as V

HERE = Path(__file__).resolve().parent
ART = Path(os.environ.get("QUEST_ART", HERE.parents[1] / "Unreal/Saved/SourceBuild/Art/Sculpt"))
LIBRARIES = {"Warband": HERE / "cache/Warband.blend", "Bestiary": ART / "Bestiary.blend", "Meadow": ART / "Meadow.blend"}
WARBAND = ("Vanguard", "Scout", "Arcanist", "Medic", "Saboteur")

# Core colours follow Chronicle.cpp's own table.
CORES = {3: 0xe8523f, 7: 0x63cbe0, 12: 0xa877e8, 18: 0xffc04d, 25: 0x63d9ad, 30: 0xf384cb}
AMBER, TEAL = 0xffa64a, 0x6fe3e0


def rgb(code, a=None):
    c = tuple(((code >> s & 255) / 255) ** 2.2 for s in (16, 8, 0))
    return c if a is None else (*c, a)


def clamp(x, lo=0., hi=1.):
    return max(lo, min(hi, x))


def ease(a, b, t):
    """Smoothstep from a to b over t."""
    x = clamp((t - a) / (b - a)) if b != a else float(t >= a)
    return x * x * (3 - 2 * x)


def lerp(a, b, t):
    return a + (b - a) * t


def back(a, b, t, over=1.4):
    """Arrive with a small overshoot, for things that drop or snap into place."""
    x = clamp((t - a) / (b - a)) - 1
    return 1 + (over + 1) * x ** 3 + over * x * x if t > a else 0.


# ── Scene ────────────────────────────────────────────────────────────────────

def reset(width=1600, height=900, samples=24, fog=None, sky=0x03050a, glow=.5, look="AgX - Medium High Contrast", exposure=.55):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "BLENDER_EEVEE"
    s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = width, height, 100
    s.render.fps = 24
    s.render.image_settings.file_format = "PNG"
    s.render.image_settings.compression = 20
    s.eevee.taa_render_samples = int(os.environ.get("SAMPLES", samples))
    s.eevee.use_raytracing = False
    s.eevee.use_shadows = True
    s.eevee.shadow_pool_size = "1024"
    s.eevee.shadow_ray_count = 1
    s.eevee.shadow_resolution_scale = .5
    s.eevee.shadow_step_count = 4
    s.eevee.volumetric_tile_size = "8"
    s.eevee.volumetric_samples = 48
    s.eevee.use_volumetric_shadows = False
    s.view_settings.view_transform = "AgX"
    s.view_settings.look = look
    s.view_settings.exposure = exposure
    w = bpy.data.worlds.new("Deep")
    s.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = rgb(sky, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 1
    if fog:
        density, colour, near, far = fog
        n = w.node_tree
        vol = n.nodes.new("ShaderNodeVolumeScatter")
        vol.inputs["Color"].default_value = rgb(colour, 1)
        vol.inputs["Density"].default_value = density
        vol.inputs["Anisotropy"].default_value = .25
        n.links.new(vol.outputs[0], n.nodes["World Output"].inputs["Volume"])
        s.eevee.volumetric_start, s.eevee.volumetric_end = near, far
    if glow:
        bloom(s, glow)
    _materials.cache_clear()
    paint.cache_clear()
    emit.cache_clear()
    gemstone.cache_clear()
    fire.cache_clear()
    _library.cache_clear()
    _parts.clear()
    _families.clear()
    return s


def bloom(scene, strength):
    tree = bpy.data.node_groups.new("Lens", "CompositorNodeTree")
    tree.interface.new_socket("Image", in_out="OUTPUT", socket_type="NodeSocketColor")
    src = tree.nodes.new("CompositorNodeRLayers")
    glare = tree.nodes.new("CompositorNodeGlare")
    out = tree.nodes.new("NodeGroupOutput")
    for key, value in (("Type", "Bloom"), ("Quality", "High"), ("Threshold", 1.1), ("Strength", strength),
                       ("Size", .62), ("Saturation", 1.), ("Smoothness", .4)):
        if key in glare.inputs:
            glare.inputs[key].default_value = value
    tree.links.new(src.outputs["Image"], glare.inputs["Image"])
    tree.links.new(glare.outputs["Image"], out.inputs[0])
    scene.compositing_node_group = tree
    scene.render.use_compositing = True


def camera(at, look, lens=40, dof=None, fstop=2.8):
    s = bpy.context.scene
    if s.camera is None:
        o = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
        s.collection.objects.link(o)
        s.camera = o
        o.data.clip_end = 900
        o.data.clip_start = .05
    o = s.camera
    at, look = V(at), V(look)
    o.location = at
    o.rotation_euler = (look - at).to_track_quat("-Z", "Y").to_euler()
    o.data.lens = lens
    o.data.dof.use_dof = dof is not None
    if dof is not None:
        o.data.dof.focus_distance = dof if isinstance(dof, (int, float)) else (V(dof) - at).length
        o.data.dof.aperture_fstop = fstop
    return o


def light(at, colour, power, size=.25, kind="POINT", look=None, spot=60, shadow=True, name="Light"):
    d = bpy.data.lights.new(name, kind)
    d.color = rgb(colour) if isinstance(colour, int) else colour
    d.energy = power
    if kind in ("POINT", "SPOT"):
        d.shadow_soft_size = size
    elif kind == "AREA":
        d.size = size
    elif kind == "SUN":
        d.angle = size
    if kind == "SPOT":
        d.spot_size = radians(spot)
        d.spot_blend = .7
    d.use_shadow = shadow
    o = bpy.data.objects.new(name, d)
    o.location = at
    if look is not None:
        o.rotation_euler = (V(look) - V(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(o)
    return o


# ── Paint ────────────────────────────────────────────────────────────────────

class Graph:
    """Small helper so node code reads like arithmetic."""

    def __init__(self, tree):
        self.t = tree

    def node(self, kind, **values):
        n = self.t.nodes.new(kind)
        for k, v in values.items():
            setattr(n, k, v)
        return n

    def wire(self, a, b):
        self.t.links.new(a, b)

    def math(self, op, a, b=0., clampit=False):
        n = self.node("ShaderNodeMath", operation=op, use_clamp=clampit)
        for i, x in enumerate((a, b)):
            if hasattr(x, "links"):
                self.wire(x, n.inputs[i])
            else:
                n.inputs[i].default_value = x
        return n.outputs[0]

    def mix(self, f, a, b, blend="MIX"):
        n = self.node("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        for i, x in ((0, f), (6, a), (7, b)):
            if hasattr(x, "links"):
                self.wire(x, n.inputs[i])
            else:
                n.inputs[i].default_value = x
        return n.outputs[2]


@lru_cache(None)
def paint(colour, rough=.86, metal=0., top=None, under=None, grain=1., scale=1.3, bump=.35, wet=0.):
    """Hand-painted stone or timber: warm lit tops, cool hollows, broad brush patches."""
    m = bpy.data.materials.new(f"Paint {colour:06x}")
    m.use_nodes = True
    g = Graph(m.node_tree)
    b = m.node_tree.nodes["Principled BSDF"]
    place = g.node("ShaderNodeNewGeometry")
    tex = g.node("ShaderNodeTexCoord")
    where = place.outputs["Position"]
    broad = g.node("ShaderNodeTexNoise")
    broad.inputs["Scale"].default_value = scale * .55
    broad.inputs["Detail"].default_value = 3
    g.wire(where, broad.inputs["Vector"])
    fine = g.node("ShaderNodeTexNoise")
    fine.inputs["Scale"].default_value = scale * 4.6
    fine.inputs["Detail"].default_value = 4
    fine.inputs["Distortion"].default_value = .8
    g.wire(where, fine.inputs["Vector"])
    base = rgb(colour)
    dark = tuple(c * k for c, k in zip(base, (.42, .45, .56)))
    lite = tuple(min(1, c * k) for c, k in zip(base, (1.5, 1.4, 1.22)))
    ramp = g.node("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = .3, .72
    ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (*dark, 1), (*lite, 1)
    mid = ramp.color_ramp.elements.new(.5)
    mid.color = (*base, 1)
    value = g.math("ADD", g.math("MULTIPLY", broad.outputs[0], 1 - .3 * grain), g.math("MULTIPLY", fine.outputs[0], .3 * grain))
    g.wire(value, ramp.inputs[0])
    out = ramp.outputs[0]
    n = g.node("ShaderNodeSeparateXYZ")
    g.wire(place.outputs["Normal"], n.inputs[0])
    if top is not None:
        up = g.math("MULTIPLY", g.math("SUBTRACT", n.outputs[2], .35), 2.1, True)
        out = g.mix(g.math("MULTIPLY", up, g.math("ADD", fine.outputs[0], .35), True), out, rgb(top, 1))
    if under is not None:
        down = g.math("MULTIPLY", g.math("ADD", g.math("MULTIPLY", n.outputs[2], -1.), .1), .9, True)
        out = g.mix(down, out, rgb(under, 1))
    g.wire(out, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Specular IOR Level"].default_value = .3 + wet
    if bump:
        rise = g.node("ShaderNodeBump")
        rise.inputs["Strength"].default_value = bump
        rise.inputs["Distance"].default_value = .06
        g.wire(fine.outputs[0], rise.inputs["Height"])
        g.wire(rise.outputs[0], b.inputs["Normal"])
    return m


@lru_cache(None)
def emit(colour, strength=4., name=""):
    m = bpy.data.materials.new(f"Glow {name or hex(colour)}")
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = rgb(colour, 1)
    b.inputs["Emission Color"].default_value = rgb(colour, 1)
    b.inputs["Emission Strength"].default_value = strength
    b.inputs["Roughness"].default_value = .35
    return m


@lru_cache(None)
def gemstone(colour, glow=.5):
    """Cut crystal: lit from inside, with facets that still catch the room."""
    m = bpy.data.materials.new(f"Crystal {colour:06x}")
    m.use_nodes = True
    g = Graph(m.node_tree)
    b = m.node_tree.nodes["Principled BSDF"]
    edge = g.node("ShaderNodeLayerWeight")
    edge.inputs["Blend"].default_value = .55
    base = rgb(colour)
    deep = (*(c * .28 for c in base), 1)
    pale = (*(min(1, c * .6 + .3) for c in base), 1)
    g.wire(g.mix(edge.outputs["Facing"], deep, pale), b.inputs["Base Color"])
    g.wire(g.mix(edge.outputs["Facing"], (*(c * .8 for c in base), 1), pale), b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = glow
    b.inputs["Roughness"].default_value = .16
    b.inputs["Specular IOR Level"].default_value = .9
    return m


def own(mat):
    """An independent copy, for a glow that changes over time."""
    return mat.copy()


def power(mat, value):
    mat.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = value


# ── Geometry ─────────────────────────────────────────────────────────────────

def link(o, parent=None):
    bpy.context.scene.collection.objects.link(o)
    if parent is not None:
        o.parent = parent
    return o


def solid(name, verts, faces, mat, at=(0, 0, 0), turn=(0, 0, 0), size=1., smooth=True, parent=None):
    d = bpy.data.meshes.new(name)
    d.from_pydata([tuple(v) for v in verts], [], [tuple(int(i) for i in f) for f in faces])
    d.update()
    if smooth:
        d.polygons.foreach_set("use_smooth", [True] * len(d.polygons))
    if mat:
        d.materials.append(mat)
    return place(d, at, turn, size, parent)


def place(data, at=(0, 0, 0), turn=(0, 0, 0), size=1., parent=None):
    o = bpy.data.objects.new(data.name, data)
    o.location = at
    o.rotation_euler = turn
    o.scale = (size,) * 3 if isinstance(size, (int, float)) else size
    return link(o, parent)


def empty(at=(0, 0, 0), parent=None):
    o = bpy.data.objects.new("Pivot", None)
    o.location = at
    return link(o, parent)


_parts = {}
_families = {}


def family(o, deep=True):
    """Children are a linear search in Blender, so look them up once."""
    if o.name not in _families:
        _families[o.name] = (tuple(o.children), tuple(o.children_recursive))
    return _families[o.name][deep]


def hide(o, off):
    if o.hide_render != off:
        o.hide_render = off


def shared(key, make):
    if key not in _parts:
        _parts[key] = make()
    return _parts[key]


@lru_cache(None)
def _ico(level):
    import bmesh
    b = bmesh.new()
    bmesh.ops.create_icosphere(b, subdivisions=level, radius=1)
    v = np.array([x.co[:] for x in b.verts])
    f = [[x.index for x in p.verts] for p in b.faces]
    b.free()
    return v, f


def boulder(seed, mat, cuts=17, soft=22., squash=(1, 1, 1), level=4):
    """A chiselled block. The softened minimum of random planes gives rounded edges."""
    def make():
        rng = np.random.default_rng(seed)
        d, faces = _ico(level)
        n = rng.normal(size=(cuts, 3))
        n[:6] = [(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]
        n[:6] += rng.normal(scale=.16, size=(6, 3))
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        reach = rng.uniform(.74, 1.02, cuts)
        t = (d @ n.T) / reach
        r = 1 / (np.log(np.exp(soft * np.maximum(t, 0)).sum(1)) / soft)
        v = d * r[:, None] * np.array(squash)
        mesh = bpy.data.meshes.new(f"Boulder {seed}")
        mesh.from_pydata(v.tolist(), [], faces)
        mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
        mesh.materials.append(mat)
        return mesh
    return shared(("boulder", seed, mat.name, squash, level), make)


def block(size, mat, bevel=.06, at=(0, 0, 0), turn=(0, 0, 0), parent=None, seed=0, wobble=.0):
    """A bevelled box, cached by size so walls and floors stay light."""
    size = tuple(round(x, 3) for x in size)

    def make():
        import bmesh
        b = bmesh.new()
        bmesh.ops.create_cube(b, size=1)
        rng = random.Random(seed)
        for v in b.verts:
            v.co = V([c * s + rng.uniform(-wobble, wobble) for c, s in zip(v.co, size)])
        bmesh.ops.bevel(b, geom=b.edges[:], offset=min(bevel, min(size) * .4), segments=2, profile=.6, affect="EDGES")
        d = bpy.data.meshes.new("Block")
        b.to_mesh(d)
        b.free()
        d.polygons.foreach_set("use_smooth", [True] * len(d.polygons))
        d.materials.append(mat)
        d.set_sharp_from_angle(angle=radians(42))
        return d
    return place(shared(("block", size, bevel, seed, wobble, mat.name), make), at, turn, 1., parent)


def tube(points, radii, mat, n=12, name="Tube", ribs=None, at=(0, 0, 0), parent=None, closed=True, uv=False):
    """Sweep a ring along points. ribs(u, angle) scales the radius for bark or fluting."""
    p = [V(q) for q in points]
    r = list(radii) if hasattr(radii, "__len__") else [radii] * len(p)
    verts, faces, hot = [], [], []
    axis = V((0, 1, 0))
    for i, q in enumerate(p):
        d = (p[min(i + 1, len(p) - 1)] - p[max(i - 1, 0)]).normalized()
        if abs(axis.dot(d)) > .97:
            axis = V((1, 0, 0))
        b = d.cross(axis).normalized()
        axis = b.cross(d).normalized()
        for k in range(n):
            a = tau * k / n
            s = ribs(i / (len(p) - 1), a) if ribs else 1.
            verts.append(q + (axis * cos(a) + b * sin(a)) * r[i] * s)
            hot.append(s)
    for i in range(len(p) - 1):
        for k in range(n):
            a, c = i * n + k, i * n + (k + 1) % n
            faces.append((a, c, c + n, a + n))
    if closed:
        faces += [tuple(reversed(range(n))), tuple(range(len(verts) - n, len(verts)))]
    o = solid(name, verts, faces, mat, at, parent=parent)
    if uv:
        o.data.attributes.new("groove", "FLOAT", "POINT").data.foreach_set("value", hot)
    return o


def curve(points, steps=8):
    p = [V(q) for q in points]
    out = []
    for i in range(len(p) - 1):
        x, y, z, w = p[max(0, i - 1)], p[i], p[i + 1], p[min(i + 2, len(p) - 1)]
        for j in range(steps):
            t = j / steps
            out.append(y + .5 * t * ((z - x) + t * ((2 * x - 5 * y + 4 * z - w) + t * (-x + 3 * y - 3 * z + w))))
    return out + [p[-1]]


def lathe(rows, mat, n=20, at=(0, 0, 0), turn=(0, 0, 0), size=1., parent=None, name="Turned"):
    verts, faces = [], []
    for z, r in rows:
        verts += [(r * cos(tau * k / n), r * sin(tau * k / n), z) for k in range(n)]
    for i in range(len(rows) - 1):
        for k in range(n):
            a, c = i * n + k, i * n + (k + 1) % n
            faces.append((a, c, c + n, a + n))
    faces += [tuple(reversed(range(n))), tuple(range(len(verts) - n, len(verts)))]
    o = solid(name, verts, faces, mat, at, turn, size, parent=parent)
    o.data.set_sharp_from_angle(angle=radians(48))
    return o


def crystal(mat, at, height, width, turn=(0, 0, 0), sides=6, parent=None):
    rows = [(0, .72), (.12, .9), (.66, 1.), (.8, .74), (1., .03)]
    verts, faces = [], []
    for z, r in rows:
        verts += [(r * width * cos(tau * k / sides), r * width * sin(tau * k / sides), z * height) for k in range(sides)]
    for i in range(len(rows) - 1):
        for k in range(sides):
            a, c = i * sides + k, i * sides + (k + 1) % sides
            faces.append((a, c, c + sides, a + sides))
    faces += [tuple(reversed(range(sides)))]
    return solid("Crystal", verts, faces, mat, at, turn, smooth=False, parent=parent)


# ── Characters ───────────────────────────────────────────────────────────────

@lru_cache(None)
def _materials(ghost=None, lift=0.):
    """Vertex dye with the roughness, metal, glow and specular packed in two UV maps."""
    m = bpy.data.materials.new(f"Figure {ghost}")
    m.use_nodes = True
    g = Graph(m.node_tree)
    b = m.node_tree.nodes["Principled BSDF"]
    dye = g.node("ShaderNodeVertexColor", layer_name="Dye").outputs[0]
    if ghost is None:
        finish, glow = g.node("ShaderNodeSeparateXYZ"), g.node("ShaderNodeSeparateXYZ")
        g.wire(g.node("ShaderNodeUVMap", uv_map="Finish").outputs[0], finish.inputs[0])
        g.wire(g.node("ShaderNodeUVMap", uv_map="Light").outputs[0], glow.inputs[0])
        g.wire(dye, b.inputs["Base Color"])
        g.wire(finish.outputs[0], b.inputs["Roughness"])
        g.wire(g.math("SUBTRACT", 1., finish.outputs[1]), b.inputs["Metallic"])
        g.wire(dye, b.inputs["Emission Color"])
        g.wire(g.math("ADD", g.math("MULTIPLY", glow.outputs[0], 2.4), lift), b.inputs["Emission Strength"])
    else:
        # A solid shade: the painted light and dark of the model in one cold hue.
        value = g.node("ShaderNodeRGBToBW")
        g.wire(dye, value.inputs[0])
        rim = g.node("ShaderNodeLayerWeight")
        rim.inputs["Blend"].default_value = .3
        edge = g.math("POWER", rim.outputs["Facing"], 3.)
        tone = g.math("POWER", value.outputs[0], .8)
        g.wire(g.math("ADD", g.math("MULTIPLY", tone, 1.5), g.math("MULTIPLY", edge, .5)), b.inputs["Emission Strength"])
        b.inputs["Base Color"].default_value = (*(c * .1 for c in rgb(ghost)), 1)
        b.inputs["Emission Color"].default_value = rgb(ghost, 1)
        b.inputs["Roughness"].default_value = .9
    return m


@lru_cache(None)
def _library(name):
    with bpy.data.libraries.load(str(LIBRARIES[name]), link=False) as (src, _):
        return tuple(src.objects)


class Figure:
    """One rigged model. Rotations are given in the figure's own frame, about its
    left-right axis, as absolute turns from the rest pose. Children follow."""

    def __init__(self, model, at=(0, 0, 0), face=0., size=1., ghost=None, lift=0.):
        lib = "Warband" if model in WARBAND else "Meadow" if model in ("Rowan", "Aspen") else "Bestiary"
        with bpy.data.libraries.load(str(LIBRARIES[lib]), link=False) as (_, dst):
            dst.objects = [model]
        self.mesh, self.model = dst.objects[0], model
        self.rig = self.mesh.parent
        if self.rig.name not in bpy.context.scene.collection.objects:
            bpy.context.scene.collection.objects.link(self.rig)
        bpy.context.scene.collection.objects.link(self.mesh)
        self.mesh.data.materials.clear()
        self.mesh.data.materials.append(_materials(ghost, lift))
        self.root = empty(at)
        self.rig.parent = self.root
        self.rig.location = (0, 0, 0)
        # Fighters are sculpted facing -X, the heroes facing +X.
        self.sign = 1 if lib == "Meadow" else -1
        self.rig.rotation_euler = (0, 0, 0 if self.sign > 0 else pi)
        self.rig.scale = (.01 * size,) * 3
        self.size = size
        self.bones = {b.name: b for b in self.rig.data.bones}
        self.turns, self.shift = {}, V((0, 0, 0))
        self.face(face)
        for b in self.rig.pose.bones:
            b.rotation_mode = "QUATERNION"

    def face(self, angle):
        """0 looks along +X. Positive turns toward the back of the set."""
        self.root.rotation_euler = (0, 0, radians(angle))

    def pitch(self, bone, angle, roll=0., yaw=0.):
        """Lean forward for positive angles."""
        if bone in self.bones:
            q = Quaternion((0, 1, 0), radians(angle) * self.sign)
            if roll:
                q = Quaternion((1, 0, 0), radians(roll)) @ q
            if yaw:
                q = Quaternion((0, 0, 1), radians(yaw)) @ q
            self.turns[bone] = q
        return self

    def leg(self, side, dx, lift=0., drop=0.):
        """Two-bone solve that puts the ankle dx cm ahead of its hip."""
        up, low, foot = (self.bones.get(f"Leg{side}{k}") for k in ("", "Shin", "Foot"))
        if up is None:
            return
        hip, knee, ankle = up.head_local, low.head_local, foot.head_local
        f = -1
        a, b = hypot(knee.x - hip.x, knee.z - hip.z), hypot(ankle.x - knee.x, ankle.z - knee.z)
        tx, tz = dx, -(hip.z - drop - 17 - lift)
        d = clamp(hypot(tx, tz), abs(a - b) + 1, a + b - .5)
        lean = atan2(tx, -tz)
        bend = np.arccos(clamp((a * a + d * d - b * b) / (2 * a * d), -1, 1))
        thigh = lean + bend
        kx, kz = a * sin(thigh), -a * cos(thigh)
        shin = atan2(tx - kx, -(tz - kz))
        rest_t = atan2((knee.x - hip.x) * f, hip.z - knee.z)
        rest_s = atan2((ankle.x - knee.x) * f, knee.z - ankle.z)
        self.turns[f"Leg{side}"] = Quaternion((0, 1, 0), (thigh - rest_t))
        self.turns[f"Leg{side}Shin"] = Quaternion((0, 1, 0), (shin - rest_s))
        self.turns[f"Leg{side}Foot"] = Quaternion((0, 1, 0), 0)

    def apply(self):
        done = {}

        def absolute(b):
            if b is None:
                return Quaternion()
            if b.name not in done:
                done[b.name] = self.turns.get(b.name) or absolute(b.parent)
            return done[b.name]
        for b in self.rig.pose.bones:
            bone = b.bone
            mine, parent = absolute(bone), absolute(bone.parent)
            rest = bone.matrix_local.to_quaternion()
            b.rotation_quaternion = rest.inverted() @ parent.inverted() @ mine @ rest
        core = "Body" if "Body" in self.bones else "Pelvis"
        root = self.rig.pose.bones[core]
        root.location = self.bones[core].matrix_local.to_3x3().inverted() @ self.shift
        return self

    # Motion. Every clip is a pure function of time, so any frame can be rendered alone.
    def stand(self, t, seed=0., breath=1., weapon=0., lean=0.):
        w = sin(t * 1.7 + seed) * breath
        self.shift = V((0, 0, -2. + .8 * w))
        self.pitch("Body", lean).pitch("Chest", lean + 1.4 * w).pitch("Head", -1.2 * w + 2.5 * sin(t * .53 + seed * 2), yaw=9 * sin(t * .37 + seed * 3))
        for s, dx in (("Near", 13), ("Far", -13)):
            self.leg(s, dx, drop=2. - .8 * w)
        self.pitch("BicepNear", 3 * w + weapon * .4).pitch("ElbowNear", 2 * w + weapon).pitch("HandNear", weapon)
        self.pitch("BicepFar", -2 * w + 14).pitch("ElbowFar", 26 - 2 * w)
        self.cloth(t, seed, 1.)
        return self

    def carry(self, t, seed=0.):
        """A tower shield stays upright, and rune-plates keep their own orbit."""
        if "Runes" in self.bones:
            self.pitch("Runes", 0, yaw=degrees(t * .55 + seed) % 360)
        if self.model == "Vanguard":
            self.pitch("Guard", -4)
        return self

    def cloth(self, t, seed=0., amount=1., drag=0.):
        self.carry(t, seed)
        for k, name in enumerate(("CapeNear", "CapeFar", "CoatNear", "CoatFar", "Robe")):
            if name in self.bones:
                self.pitch(name, drag + amount * (2.5 * sin(t * 1.9 + seed + k * 1.1) + 1.3 * sin(t * 3.7 + k + seed)))

    def walk(self, t, pace=1.05, stride=27., seed=0., carry=0., lean=5.):
        """pace is steps a second for each foot. Feet plant for just over half the cycle."""
        c = t * pace + seed
        bob = abs(sin(tau * c)) if "LegNear" in self.bones else .5 + .5 * sin(tau * c)
        self.shift = V((0, 0, -5 + 3.4 * bob))
        self.pitch("Body", lean).pitch("Chest", lean + 1.8 * sin(2 * tau * c), yaw=4 * sin(tau * c)).pitch("Head", lean * .3)
        for s, offset in (("Near", 0.), ("Far", .5)):
            u = (c + offset) % 1
            if u < .56:
                dx, lift = stride * (1 - 2 * u / .56), 0.
            else:
                v = (u - .56) / .44
                dx, lift = stride * (-1 + 2 * v * v * (3 - 2 * v)), 15 * sin(pi * v)
            self.leg(s, dx, lift, drop=5 - 3.4 * bob)
        swing = sin(tau * c)
        self.pitch("BicepNear", 9 * swing + 10).pitch("ElbowNear", 9 * swing + 4 - carry).pitch("HandNear", -carry + 3 * swing)
        self.pitch("BicepFar", -13 * swing + 12).pitch("ElbowFar", -13 * swing + 18)
        self.cloth(t, seed, 2.2, drag=11)
        return self

    def hammer(self, t, seed=0., rate=.82):
        """Wind up slowly, strike fast, hold the contact for a beat."""
        u = (t * rate + seed) % 1
        up = ease(0, .52, u) * (1 - ease(.6, .7, u))
        hit = ease(.58, .7, u) * (1 - ease(.84, 1., u))
        self.shift = V((-4 * hit, 0, -4 - 5 * hit + 2 * up))
        self.pitch("Body", 7 - 6 * up + 13 * hit).pitch("Chest", 9 - 15 * up + 26 * hit).pitch("Head", 13 - 7 * up + 14 * hit)
        self.leg("Near", 22, drop=4 + 5 * hit - 2 * up)
        self.leg("Far", -24, drop=4 + 5 * hit - 2 * up)
        self.pitch("BicepNear", 8 - 82 * up + 18 * hit).pitch("ElbowNear", 2 - 66 * up + 38 * hit).pitch("HandNear", 4 - 58 * up + 82 * hit)
        self.pitch("BicepFar", 10 - 30 * up + 20 * hit).pitch("ElbowFar", 24 - 22 * up + 14 * hit)
        self.cloth(t, seed, 1.5, drag=6 * hit)
        return u


def petrify(figure, colour, eyes, wet=.5, grain=2.2):
    """Turn a painted model to stone. Its own lights stay, in a new colour."""
    m = bpy.data.materials.new("Stone figure")
    m.use_nodes = True
    g = Graph(m.node_tree)
    b = m.node_tree.nodes["Principled BSDF"]
    value = g.node("ShaderNodeRGBToBW")
    g.wire(g.node("ShaderNodeVertexColor", layer_name="Dye").outputs[0], value.inputs[0])
    noise = g.node("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = grain
    noise.inputs["Detail"].default_value = 6
    g.wire(g.node("ShaderNodeNewGeometry").outputs["Position"], noise.inputs["Vector"])
    n = g.node("ShaderNodeSeparateXYZ")
    g.wire(g.node("ShaderNodeNewGeometry").outputs["Normal"], n.inputs[0])
    tone = g.math("ADD", g.math("MULTIPLY", g.math("POWER", value.outputs[0], .55), .75), g.math("MULTIPLY", noise.outputs[0], .55))
    base = rgb(colour)
    ramp = g.node("ShaderNodeValToRGB")
    e = ramp.color_ramp.elements
    e[0].position, e[1].position = .22, .95
    e[0].color, e[1].color = (*(c * .22 for c in base), 1), (*(min(1, c * 1.8) for c in base), 1)
    g.wire(tone, ramp.inputs[0])
    g.wire(ramp.outputs[0], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 1 - wet
    rise = g.node("ShaderNodeBump")
    rise.inputs["Strength"].default_value, rise.inputs["Distance"].default_value = .7, .08
    g.wire(noise.outputs[0], rise.inputs["Height"])
    g.wire(rise.outputs[0], b.inputs["Normal"])
    light_ = g.node("ShaderNodeSeparateXYZ")
    g.wire(g.node("ShaderNodeUVMap", uv_map="Light").outputs[0], light_.inputs[0])
    awake = g.node("ShaderNodeValue", name="Awake")
    b.inputs["Emission Color"].default_value = rgb(eyes, 1)
    lit = g.math("GREATER_THAN", light_.outputs[0], .25)
    g.wire(g.math("MULTIPLY", lit, awake.outputs[0]), b.inputs["Emission Strength"])
    figure.mesh.data.materials.clear()
    figure.mesh.data.materials.append(m)

    def wake(level):
        awake.outputs[0].default_value = level
    return wake


class Ash:
    """A figure coming apart: motes that start on its own surface and drift up."""

    def __init__(self, count, colour, size=.014, strength=8., seed=0):
        r = np.random.default_rng(seed)
        self.pick, self.count = r.uniform(0, 1, count), count
        self.v = r.normal(size=(count, 3)) * (.16, .12, .12) + (.05, 0, .34)
        self.late, self.phase = r.uniform(0, .8, count), r.uniform(0, tau, count)
        d, f = _ico(1)
        self.shape, m = d * size, len(d)
        self.obj = solid("Ash", np.zeros((count * m, 3)), [[i + j * m for i in tri] for j in range(count) for tri in f], own(emit(colour, strength, "ash")))
        self.from_ = None

    def take(self, figure):
        dg = bpy.context.evaluated_depsgraph_get()
        o = figure.mesh.evaluated_get(dg)
        n = len(o.data.vertices)
        co = np.empty(n * 3)
        o.data.vertices.foreach_get("co", co)
        co = co.reshape(-1, 3)[(self.pick * (n - 1)).astype(int)]
        w = np.array(figure.mesh.matrix_world)
        self.from_ = co @ w[:3, :3].T + w[:3, 3]

    def update(self, age):
        hide(self.obj, age <= 0 or age > 3)
        if age <= 0 or self.from_ is None:
            return
        a = np.maximum(0, age - self.late)[:, None]
        q = self.from_ + self.v * a * (1 + a) + .07 * np.sin(self.phase[:, None] + a * 5) * a
        k = np.clip(1.15 - a[:, 0] / 1.7, 0, 1)[:, None, None]
        self.obj.data.vertices.foreach_set("co", (q[:, None] + self.shape[None] * k).reshape(-1))
        self.obj.data.update()


class Throne:
    """Coral and bone, grown rather than built."""

    def __init__(self, at, face=0., size=1.):
        self.root = o = empty(at)
        o.rotation_euler, o.scale = (0, 0, radians(face)), (size,) * 3
        bone, coral = paint(0xb8ad92, .8, top=0xe0d6b4, under=0x2a2622), paint(0x8e4650, .8, top=0xc97a74, under=0x2a1218)
        sea = paint(0x2f5a5c, .7, top=0x55898a, under=0x071416, wet=.3)
        block((2.6, 2.7, .5), sea, .08, (-.2, 0, .25), parent=o)
        block((1.9, 2.1, .6), sea, .08, (-.1, 0, .8), parent=o)
        for s in (-1, 1):
            block((1.7, .36, .5), bone, .1, (0, s * 1.05, 1.5), parent=o)
            tube(curve([(.9, s * 1.05, 1.0), (1.05, s * 1.1, 1.6), (.7, s * 1.2, 2.0), (.95, s * 1.25, 2.4)], 5), [.2 - .008 * i for i in range(16)], bone, 8, parent=o)
        for i in range(9):
            a = (i - 4) / 4
            h = 4.9 - 2. * a * a + .35 * (i % 2)
            tube(curve([(-.95, a * .95, .9), (-1.15, a * 1.15, 2.3), (-1.3 - .1 * abs(a), a * 1.5, h * .75), (-1.15, a * 1.9, h)], 6), [.23 * (1 - .82 * k / 18) for k in range(19)], bone if i % 2 == 0 else coral, 9, parent=o)
        r = random.Random(2)
        for i in range(22):
            s = r.choice((-1, 1))
            p = V((r.uniform(-1.3, .8), s * r.uniform(1.0, 1.5), r.uniform(.1, 1.2)))
            d = V((r.uniform(-.6, .4), s * r.uniform(.2, .8), r.uniform(.5, 1.2)))
            tube(curve([p, p + d * .5, p + d + V((.1 * s, .1, .15))], 4), [.13 * (1 - .1 * k) for k in range(9)], coral, 7, parent=o)


class Lamp:
    """The warband's light. A bent pole rises from the back and carries a lantern
    ahead of the face, so every mercenary stays readable at any camera distance."""

    def __init__(self, figure, colour=AMBER, energy=55., reach=.62, shadow=False):
        self.f, self.energy = figure, energy
        wood, iron = paint(0x5a3a26, .8), paint(0x2c2f38, .5, .7)
        self.base = empty((0, 0, 0), figure.root)
        k = figure.size
        rod = curve([(-.26, .1, 1.0), (-.36, .1, 1.7), (-.3, .1, 2.32), (.05, .1, 2.68), (reach, .1, 2.62)], 6)
        tube([p * k for p in rod], [.028 * k * (1 - .45 * i / len(rod)) for i in range(len(rod))], wood, 8, parent=self.base)
        self.hook = empty((reach * k, .1 * k, 2.62 * k), self.base)
        self.glass = own(emit(colour, 9.))
        tube([(0, 0, 0), (0, 0, -.13 * k)], .008 * k, iron, 6, parent=self.hook)
        lathe([(-.17, .02), (-.18, .09), (-.21, .1), (-.22, .07)], iron, 8, size=k, parent=self.hook)
        lathe([(-.22, .06), (-.27, .075), (-.36, .07), (-.4, .05)], self.glass, 8, size=k, parent=self.hook)
        lathe([(-.4, .08), (-.43, .1), (-.45, .06)], iron, 8, size=k, parent=self.hook)
        self.light = light((0, 0, 0), colour, energy, .09, shadow=shadow)
        self.light.parent = self.hook
        self.light.location = (0, -.02, -.31 * k)

    def update(self, t, seed=0., level=1., sway=1.):
        flick = 1 + .07 * sin(t * 13 + seed * 7) + .05 * sin(t * 23.7 + seed * 3)
        self.hook.rotation_euler = (.05 * sway * sin(t * 1.9 + seed), .1 * sway * sin(t * 2.4 + seed * 2), 0)
        self.light.data.energy = self.energy * level * flick
        power(self.glass, 9. * level * flick + .04)


# ── Set dressing ─────────────────────────────────────────────────────────────

ROCK = dict(top=0x4d5a78, under=0x10131f)


def cave(mat, x0, x1, z0, z1, y, seed=0, size=1.5, depth=1.1, hole=None):
    """A wall of chiselled boulders."""
    rng = random.Random(seed)
    z = z0
    row = 0
    while z < z1:
        x = x0 + (row % 2) * size * .7
        while x < x1:
            s = size * rng.uniform(.72, 1.3)
            px, pz = x + rng.uniform(-.3, .3) * size, z + rng.uniform(-.25, .25) * size
            if hole is None or not hole(px, pz):
                place(boulder(rng.randrange(9), mat, level=3), (px, y + rng.uniform(-.5, .5) * depth, pz),
                      (rng.uniform(0, tau), rng.uniform(0, tau), rng.uniform(0, tau)), (s, s * .8, s * .9))
            x += size * 1.25
        z += size * 1.05
        row += 1


def flags(mat, x0, x1, y0, y1, z, seed=0, size=1.1, thick=.35, missing=0.):
    """Uneven flagstones."""
    rng = random.Random(seed)
    y = y0
    row = 0
    while y < y1:
        x = x0 + (row % 2) * size * .5
        while x < x1:
            if rng.random() >= missing:
                w = size * rng.choice((.95, .95, 1.45))
                block((w, size * .955, thick), mat, .05, (x + w / 2, y + size / 2, z - thick / 2 + rng.uniform(-.045, .02)),
                      (rng.uniform(-.018, .018), rng.uniform(-.018, .018), rng.uniform(-.02, .02)))
                x += w + size * .045
            else:
                x += size
        y += size
        row += 1


def masonry(mat, x0, x1, z0, z1, y, seed=0, course=.52, width=1.05, hole=None, depth=.6):
    """Coursed stone, slightly irregular, with an optional opening."""
    rng = random.Random(seed)
    z, row = z0, 0
    while z < z1:
        x = x0 + (row % 2) * width * .5
        while x < x1:
            w = width * rng.choice((.72, 1., 1., 1.28))
            if hole is None or not hole(x + w / 2, z + course / 2):
                block((w * .96, depth, course * .95), mat, .045, (x + w / 2, y + rng.uniform(-.06, .06), z + course / 2),
                      (rng.uniform(-.01, .01), 0, rng.uniform(-.015, .015)))
            x += w
        z += course
        row += 1


def arch(mat, at, width, height, depth=.9, stones=11, block_h=.62, parent=None):
    """Round-headed arch from voussoirs over coursed jambs."""
    x, y, z = at
    r = width / 2
    spring = height - r
    n = max(1, round(spring / .62))
    for s in (-1, 1):
        for i in range(n):
            block((block_h * (1.12 if i % 2 else .96), depth, spring / n * .96), mat, .05,
                  (x + s * (r + block_h * .5), y, z + (i + .5) * spring / n), parent=parent)
    for i in range(stones):
        a = pi * (i + .5) / stones
        w = pi * (r + block_h) / stones * .96
        big = 1.25 if i == stones // 2 else 1.
        block((block_h * big, depth * (1.12 if big > 1 else 1), w), mat, .05,
              (x + cos(a) * (r + block_h * .5), y, z + spring + sin(a) * (r + block_h * .5)), (0, -a, 0), parent=parent)


def timber(a, b, thick, mat, parent=None, seed=0):
    a, b = V(a), V(b)
    d = b - a
    o = block((thick, thick * .92, d.length), mat, thick * .12, (a + b) / 2, d.to_track_quat("Z", "Y").to_euler(), parent, seed, thick * .04)
    return o


def rope(a, b, sag=.3, mat=None, r=.03, parent=None):
    a, b = V(a), V(b)
    pts = [a.lerp(b, i / 14) - V((0, 0, 1)) * sag * 4 * (i / 14) * (1 - i / 14) for i in range(15)]
    return tube(pts, r, mat or paint(0x8a6b43, .95, bump=0), 6, parent=parent)


def chain(top, length, mat, link_len=.3, parent=None):
    """Alternating flat links, instanced."""
    def make():
        pts = [(0.075 * cos(a), 0, .13 * sin(a) + (0.05 if sin(a) > 0 else -.05)) for a in np.linspace(0, tau, 15)]
        o = tube(pts, .024, mat, 6, "Link", closed=False)
        d = o.data
        bpy.data.objects.remove(o)
        return d
    d = shared(("link", mat.name), make)
    k = link_len / .3
    for i in range(int(length / (link_len * .84))):
        place(d, (top[0], top[1], top[2] - (i + .5) * link_len * .84), (0, 0, (i % 2) * pi / 2), k, parent)


@lru_cache(None)
def fire(colour, core, tall):
    """White-hot at the wick, tinted at the tips."""
    m = bpy.data.materials.new(f"Fire {colour:06x}")
    m.use_nodes = True
    g = Graph(m.node_tree)
    b = m.node_tree.nodes["Principled BSDF"]
    z = g.node("ShaderNodeSeparateXYZ")
    g.wire(g.node("ShaderNodeTexCoord").outputs["Object"], z.inputs[0])
    ramp = g.node("ShaderNodeValToRGB")
    e = ramp.color_ramp.elements
    e[0].position, e[1].position = .1, .98
    e[0].color, e[1].color = rgb(core, 1), (*(c * .55 for c in rgb(colour)), 1)
    e.new(.48).color = rgb(colour, 1)
    g.wire(g.math("DIVIDE", z.outputs[2], tall), ramp.inputs[0])
    b.inputs["Base Color"].default_value = (0, 0, 0, 1)
    b.inputs["Specular IOR Level"].default_value = 0
    g.wire(ramp.outputs[0], b.inputs["Emission Color"])
    fall = g.math("SUBTRACT", 9.5, g.math("MULTIPLY", g.math("DIVIDE", z.outputs[2], tall), 6.5))
    g.wire(fall, b.inputs["Emission Strength"])
    return m


def flame(at, size=1., colour=0xff6a1e, core=0xffc56a, parent=None):
    """A leaning cluster of tongues. Animate with flicker()."""
    root = empty(at, parent)
    mat = fire(colour, core, .95)
    tongues = ((0, 0, 1., 0), (.11, .03, .66, .5), (-.12, .02, .74, -.42), (.03, -.1, .56, .2), (-.03, .1, .6, -.2))
    for i, (x, y, k, bend) in enumerate(tongues):
        rows = [(0, .05), (.06, .13), (.16, .185), (.28, .19), (.42, .15), (.56, .1), (.7, .058), (.84, .024), (.95, .004)]
        n, verts, faces = 12, [], []
        for z, r in rows:
            off = bend * .28 * z * z + .045 * sin(z * 8 + i * 2)
            verts += [(r * cos(tau * j / n) + off, r * sin(tau * j / n), z) for j in range(n)]
        for r in range(len(rows) - 1):
            for j in range(n):
                q, w = r * n + j, r * n + (j + 1) % n
                faces.append((q, w, w + n, q + n))
        faces.append(tuple(range(len(verts) - n, len(verts))))
        o = solid("Tongue", verts, faces, mat, (x * size, y * size, 0), parent=root)
        o.scale = (.9 * size * (.75 + .25 * k), .9 * size * (.75 + .25 * k), 1.02 * size * k)
        o["seed"] = i * 1.7
    return root


def flicker(root, t, seed=0.):
    s = 1 + .13 * sin(t * 11 + seed) + .09 * sin(t * 19.3 + seed * 2)
    root.scale = (1, 1, s)
    for o in family(root, False):
        k = o["seed"] + seed
        o.rotation_euler = (.1 * sin(t * 7.1 + k), .15 * sin(t * 9.3 + k * 2), .5 * sin(t * 2 + k))
    return s


class Torch:
    def __init__(self, at, energy=160., colour=0xff8a3a, size=1., stand=False, seed=0.):
        iron = paint(0x31343f, .5, .75)
        x, y, z = at
        self.seed, self.energy = seed, energy
        if stand:
            tube([(x, y, z - 1.7), (x, y, z - .1)], .05, iron, 8)
            lathe([(0, .3), (.06, .3), (.12, .1)], iron, 8, (x, y, z - 1.72))
        else:
            tube([(x, y + .5, z - .5), (x, y + .12, z - .42), (x, y, z - .1)], .045, iron, 8)
        lathe([(-.12, .08), (-.04, .2), (.08, .24), (.1, .2)], iron, 10, at)
        self.fire = flame((x, y, z + .04), size, colour)
        self.light = light((x, y - .3, z + .55 * size), colour, energy, .14)

    def update(self, t, level=1.):
        s = flicker(self.fire, t, self.seed)
        self.light.data.energy = self.energy * level * s


def banner(at, width=1.1, drop=2.6, cloth=0x8c2130, trim=0xe0a53c, parent=None):
    """The warband diamond, as it hangs in the dungeon halls."""
    root = empty(at, parent)
    n, k = 10, 14
    verts, faces = [], []
    for j in range(k + 1):
        for i in range(n + 1):
            u, v = i / n - .5, j / k
            tail = .24 * (1 - abs(2 * u)) if v > .8 else 0
            z = -v * drop - (tail * (v - .8) / .2) * drop * .35
            verts.append((u * width, .06 * sin(u * 9 + v * 3) * (.3 + v), z))
    for j in range(k):
        for i in range(n):
            a = j * (n + 1) + i
            faces.append((a, a + 1, a + n + 2, a + n + 1))
    solid("Banner", verts, faces, paint(cloth, .9, bump=.1), parent=root)
    gold = paint(trim, .42, .6, bump=0)
    tube([(-width * .6, 0, .02), (width * .6, 0, .02)], .045, gold, 8, parent=root)
    d = width * .27
    for s, w, y, tone in ((1., .035, -.07, gold), (.42, .0, -.08, gold)):
        pts = [(0, y, -drop * .42 + d * 1.35 * s), (d * s, y, -drop * .42), (0, y, -drop * .42 - d * 1.35 * s), (-d * s, y, -drop * .42)]
        if w:
            tube(pts + [pts[0], pts[1]], w, tone, 6, parent=root, closed=False)
        else:
            solid("Gem", pts, [(0, 3, 2, 1)], tone, parent=root, smooth=False)
    return root


def crate(at, size=.8, turn=0., mat=None, parent=None):
    wood = mat or paint(0x7b5533, .85, top=0xa67b4a)
    dark = paint(0x4d3422, .85)
    o = empty(at, parent)
    o.rotation_euler = (0, 0, turn)
    block((size * .92,) * 3, wood, .03, (0, 0, size / 2), parent=o)
    e = size * .46
    for x in (-1, 1):
        for y in (-1, 1):
            block((size * .13, size * .13, size), dark, .02, (x * e, y * e, size / 2), parent=o)
    for z in (.06, .94):
        for s in (-1, 1):
            block((size, size * .1, size * .13), dark, .02, (0, s * e, z * size), parent=o)
            block((size * .1, size, size * .13), dark, .02, (s * e, 0, z * size), parent=o)
    return o


def barrel(at, size=1., parent=None):
    o = empty(at, parent)
    o.scale = (size,) * 3
    lathe([(0, .27), (.08, .31), (.4, .36), (.72, .31), (.8, .27)], paint(0x7a4d2c, .8), 18, parent=o)
    for z, r in ((.12, .335), (.62, .345)):
        lathe([(z, r - .01), (z + .01, r), (z + .07, r), (z + .08, r - .01)], paint(0x3a3f4b, .5, .7), 18, parent=o)
    return o


def sack(at, seed=0, size=1.):
    return place(boulder(40 + seed, paint(0xa88b5c, .95, bump=.2), 9, 9., (.36, .3, .42), 3), at, (0, 0, seed), size)


# ── The root, the cores and the light that climbs ────────────────────────────

@lru_cache(None)
def _bark_key():
    return 0


def bark(colour=0x4a3b3a, vein=0xffa64a):
    """Petrified root. Light sits in the grooves, driven by height above the pulse."""
    m = bpy.data.materials.new("Root bark")
    m.use_nodes = True
    g = Graph(m.node_tree)
    b = m.node_tree.nodes["Principled BSDF"]
    pos = g.node("ShaderNodeNewGeometry").outputs["Position"]
    xyz = g.node("ShaderNodeSeparateXYZ")
    g.wire(pos, xyz.inputs[0])
    groove = g.node("ShaderNodeAttribute", attribute_name="groove").outputs["Fac"]
    noise = g.node("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 1.9
    noise.inputs["Detail"].default_value = 5
    stretch = g.node("ShaderNodeMapping")
    stretch.inputs["Scale"].default_value = (1.6, 1.6, .28)
    g.wire(pos, stretch.inputs["Vector"])
    g.wire(stretch.outputs[0], noise.inputs["Vector"])
    base = rgb(colour)
    ramp = g.node("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = .34, .7
    ramp.color_ramp.elements[0].color = (*(c * .35 for c in base), 1)
    ramp.color_ramp.elements[1].color = (*(min(1, c * 1.7) for c in base), 1)
    g.wire(noise.outputs[0], ramp.inputs[0])
    shade = g.math("MULTIPLY", g.math("SUBTRACT", groove, .74), 3.6, True)
    g.wire(g.mix(shade, (*(c * .16 for c in base), 1), ramp.outputs[0]), b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = .83
    rise = g.node("ShaderNodeBump")
    rise.inputs["Strength"].default_value = .55
    rise.inputs["Distance"].default_value = .1
    g.wire(noise.outputs[0], rise.inputs["Height"])
    g.wire(rise.outputs[0], b.inputs["Normal"])
    # Veins: deep grooves, broken up by the bark noise.
    vein_mask = g.math("MULTIPLY", g.math("SUBTRACT", .9, groove), 4.6, True)
    vein_mask = g.math("MULTIPLY", vein_mask, g.math("ADD", g.math("MULTIPLY", noise.outputs[0], 1.5), -.25, True), True)
    head = g.node("ShaderNodeValue", name="Head", label="Head")
    tail = g.node("ShaderNodeValue", name="Tail", label="Tail")
    lit = g.node("ShaderNodeValue", name="Lit", label="Lit")
    idle = g.node("ShaderNodeValue", name="Idle", label="Idle")
    tail.outputs[0].default_value, idle.outputs[0].default_value = 6., .0
    below = g.math("SUBTRACT", head.outputs[0], xyz.outputs[2])
    crest = g.math("EXPONENT", g.math("MULTIPLY", g.math("DIVIDE", below, tail.outputs[0]), -1.))
    crest = g.math("MULTIPLY", crest, g.math("GREATER_THAN", below, 0.))
    total = g.math("ADD", g.math("MULTIPLY", crest, lit.outputs[0]), idle.outputs[0])
    colour_node = g.node("ShaderNodeRGB", name="Vein")
    colour_node.outputs[0].default_value = rgb(vein, 1)
    g.wire(colour_node.outputs[0], b.inputs["Emission Color"])
    g.wire(g.math("MULTIPLY", vein_mask, total), b.inputs["Emission Strength"])
    return m


def pulse(mat, head=None, lit=None, idle=None, tail=None, colour=None):
    n = mat.node_tree.nodes
    for key, v in (("Head", head), ("Lit", lit), ("Idle", idle), ("Tail", tail)):
        if v is not None:
            n[key].outputs[0].default_value = v
    if colour is not None:
        n["Vein"].outputs[0].default_value = rgb(colour, 1) if isinstance(colour, int) else (*colour, 1)


def root(points, radii, mat, strands=5, twist=2.2, seed=0, steps=10, n=60):
    """A twisted trunk of fused strands with deep glowing channels."""
    rng = random.Random(seed)
    phase = [rng.uniform(0, tau) for _ in range(4)]
    p = curve(points, steps)
    r = np.interp(np.linspace(0, 1, len(p)), np.linspace(0, 1, len(radii)), radii)

    def ribs(u, a):
        w = a + twist * u * tau + .5 * sin(u * 9 + phase[0])
        main = abs(cos(w * strands / 2 + phase[1]))
        fine = abs(cos(w * strands * 1.5 + phase[2] + 3 * sin(u * 14)))
        return .7 + .32 * main ** .45 + .07 * fine
    return tube(p, r, mat, n, "Root", ribs, uv=True)


class Core:
    """A cut heart held in turning rings. Each later core gains a ring."""

    def __init__(self, at, layer, size=1., parent=None):
        self.colour = CORES[layer]
        self.rank = list(CORES).index(layer) + 1
        self.at, self.size = V(at), size
        self.root = empty(at, parent)
        self.root.scale = (size,) * 3
        self.gem = own(emit(self.colour, .0, f"core{layer}"))
        b = self.gem.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (*(c * .35 for c in rgb(self.colour)), 1)
        b.inputs["Roughness"].default_value = .12
        b.inputs["Specular IOR Level"].default_value = .8
        self.heart = empty(parent=self.root)
        rows = [(-1., .02), (-.52, .46), (-.1, .66), (.1, .66), (.5, .42), (1.05, .02)]
        verts, faces, n = [], [], 7
        for j, (z, r) in enumerate(rows):
            verts += [(r * cos(tau * (k + j * .5) / n), r * sin(tau * (k + j * .5) / n), z) for k in range(n)]
        for i in range(len(rows) - 1):
            for k in range(n):
                a, c = i * n + k, i * n + (k + 1) % n
                faces += [(a, c, a + n), (c, c + n, a + n)]
        solid("Heart", verts, faces, self.gem, smooth=False, parent=self.heart)
        self.inner = own(emit(self.colour, 0., "inner"))
        gold = paint(0xd79a3a, .35, .8, bump=.05)
        self.rings = []
        for i in range(self.rank):
            ring = empty(parent=self.root)
            ring_r = 1.15 + .2 * i
            pts = [(ring_r * cos(a), ring_r * sin(a), 0) for a in np.linspace(0, tau, 65)]
            tube(pts, .045 if i % 2 else .06, gold, 8, "Ring", closed=False, parent=ring)
            for k in range(4 + i):
                a = tau * k / (4 + i)
                block((.17, .1, .14), gold, .02, (ring_r * cos(a), ring_r * sin(a), 0), (0, 0, a), ring)
            self.rings.append(ring)
        self.light = light((0, -.4 * size, 0), self.colour, 0, .5)
        self.light.parent = self.root

    def update(self, t, level, energy=900., spin=1.):
        """level 0 is a dead stone, 1 is awake, more is the flash."""
        beat = 1 + .16 * sin(t * 3.2) * min(1, level)
        power(self.gem, .03 + 7. * level * beat)
        self.light.data.energy = energy * level * beat
        self.heart.rotation_euler = (0, 0, t * .7 * spin)
        self.heart.scale = (.92 + .1 * min(1.6, level),) * 3
        for i, r in enumerate(self.rings):
            k = t * spin * (.55 + .16 * i) * (-1 if i % 2 else 1)
            r.rotation_euler = (radians(64) + .5 * i + .2 * sin(k * .7), k, .9 * i + k * .5)


# ── Air ──────────────────────────────────────────────────────────────────────

class Motes:
    """Dust, spores, embers or stars. Positions are functions of time."""

    def __init__(self, count, box, colour, size=.02, strength=4., drift=(0, 0, .12), seed=0, wander=.35):
        self.rng = np.random.default_rng(seed)
        lo, hi = np.array(box[0], float), np.array(box[1], float)
        self.lo, self.span = lo, hi - lo
        self.p = self.rng.uniform(0, 1, (count, 3)) * self.span
        self.phase = self.rng.uniform(0, tau, (count, 3))
        self.k = self.rng.uniform(.45, 1.5, count)
        self.drift, self.wander = np.array(drift), wander
        self.mat = own(emit(colour, strength, "mote"))
        d, f = _ico(1)
        self.shape, m = d * size, len(d)
        faces = [[i + j * m for i in tri] for j in range(count) for tri in f]
        verts = np.zeros((count * m, 3))
        self.obj = solid("Motes", verts, faces, self.mat)
        self.count, self.m = count, m
        self.update(0)

    def update(self, t, level=1.):
        q = self.p + self.drift * t * self.k[:, None] + self.wander * np.sin(self.phase + t * .7 * self.k[:, None])
        q = q % self.span + self.lo
        s = (self.k * (.75 + .35 * np.sin(self.phase[:, 0] + t * 2.3)) * level)[:, None, None]
        v = q[:, None, :] + self.shape[None] * s
        self.obj.data.vertices.foreach_set("co", v.reshape(-1))
        self.obj.data.update()


class Sparks:
    """Bursts thrown from a point, with gravity. Restart at each given time."""

    def __init__(self, count=40, colour=0xffb04a, size=.022, strength=14., seed=0, speed=3.2, life=.8, gravity=7.):
        r = np.random.default_rng(seed)
        a, e = r.uniform(0, tau, count), r.uniform(.1, 1.35, count)
        v = r.uniform(.35, 1., count) * speed
        self.v = np.stack([np.cos(a) * np.cos(e) * v, np.sin(a) * np.cos(e) * v, np.sin(e) * v], 1)
        self.life = life * r.uniform(.5, 1., count)
        self.g, self.count = gravity, count
        d, f = _ico(1)
        self.shape, self.m = d * size, len(d)
        faces = [[i + j * self.m for i in tri] for j in range(count) for tri in f]
        self.obj = solid("Sparks", np.zeros((count * self.m, 3)), faces, emit(colour, strength, "spark"))

    def update(self, at, age):
        if age < 0 or age > self.life.max():
            self.obj.hide_render = True
            return
        self.obj.hide_render = False
        q = np.array(at)[None] + self.v * age
        q[:, 2] -= .5 * self.g * age * age
        s = np.clip(1 - age / self.life, 0, 1)[:, None, None]
        self.obj.data.vertices.foreach_set("co", (q[:, None, :] + self.shape[None] * s).reshape(-1))
        self.obj.data.update()


def water(x0, x1, y0, y1, z, colour=0x0d4a55, rough=.08, ripple=.35, name="Water"):
    """Dark, reflective water with a moving swell. Animate with tide()."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    g = Graph(m.node_tree)
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = rgb(colour, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Specular IOR Level"].default_value = .9
    b.inputs["Alpha"].default_value = .82
    noise = g.node("ShaderNodeTexNoise", noise_dimensions="4D", name="Swell")
    noise.inputs["Scale"].default_value = 1.7
    noise.inputs["Detail"].default_value = 2
    g.wire(g.node("ShaderNodeNewGeometry").outputs["Position"], noise.inputs["Vector"])
    rise = g.node("ShaderNodeBump")
    rise.inputs["Strength"].default_value = ripple
    rise.inputs["Distance"].default_value = .16
    g.wire(noise.outputs[0], rise.inputs["Height"])
    g.wire(rise.outputs[0], b.inputs["Normal"])
    m.surface_render_method = "BLENDED"
    o = solid(name, [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], [(0, 1, 2, 3)], m)
    return o


def tide(o, t):
    o.data.materials[0].node_tree.nodes["Swell"].inputs["W"].default_value = t * .35


# ── Render ───────────────────────────────────────────────────────────────────

def render(path):
    s = bpy.context.scene
    s.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def shoot(name, seconds, frame, fps=24):
    """Render a shot. FRAMES='12,60' takes test stills, FRAMES='a:b' a range, otherwise the
    whole shot. Stills and takes live apart, and TAKE names a fresh folder, so an old
    frame never ends up in a new film."""
    pick = os.environ.get("FRAMES", "")
    test = pick and ":" not in pick
    out = HERE / "cache" / ("tests" if test else "takes") / (name if test else f"{name}-{os.environ.get('TAKE', '1')}")
    out.mkdir(parents=True, exist_ok=True)
    count = round(seconds * fps)
    if ":" in pick:
        a, b = (int(x) if x else None for x in pick.split(":"))
        todo = range(count)[a:b]
    elif pick:
        todo = [min(count - 1, int(x)) for x in pick.split(",")]
    else:
        todo = range(count)
    import time
    start = time.time()
    for k, i in enumerate(todo):
        target = out / f"{i:04d}.png"
        if target.exists() and not pick:
            continue
        frame(i / fps)
        render(target)
        if k % 24 == 0 or pick:
            print(f"SHOT {name} {i}/{count} {(time.time() - start) / (k + 1):.2f}s per frame", flush=True)


def quake(t, start, size=.06, fade=1.2):
    """A shove and a settle, for impacts."""
    k = size * exp(-(t - start) / fade * 3) if t > start else 0.
    return V((sin(t * 61), 0, cos(t * 47))) * k


BUILD = {"Scout": .97, "Medic": .97, "Saboteur": .92}


def party(specs, energy=55., parent=None):
    """Mercenaries with their lanterns: (class, x, y, z, facing)."""
    out = []
    for who, x, y, z, turn in specs:
        f = Figure(who, (x, y, z), turn, BUILD.get(who, 1.), lift=.035)
        if parent:
            f.root.parent = parent
        out.append((f, Lamp(f, energy=energy)))
    return out


# ── Pieces used by more than one shot ────────────────────────────────────────

class Hoist:
    """The platform every expedition rides. Origin at deck level."""

    def __init__(self, at=(0, 0, 0), width=4.6, depth=3., up=30., ghost=None):
        wood, iron = paint(0x74492c, .84, top=0xa8774a), paint(0x3a3f4c, .5, .75)
        gold = paint(0xc98f38, .4, .75, bump=.05)
        if ghost:
            wood = iron = gold = own(emit(ghost, .16))
            wood.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*(c * .1 for c in rgb(ghost)), 1)
        self.root = r = empty(at)
        n = 9
        for i in range(n):
            block((width / n * .94, depth, .14), wood, .025, (width * ((i + .5) / n - .5), 0, -.07), parent=r, seed=i % 3, wobble=.012)
        for y in (-1, 1):
            block((width + .3, .2, .3), iron, .05, (0, y * depth / 2, -.2), parent=r)
        for x in (-1, 0, 1):
            block((.2, depth, .24), iron, .05, (x * width / 2, 0, -.3), parent=r)
        for x in (-1, 1):
            block((.34, .08, .34), gold, .03, (x * width * .3, -depth / 2 - .12, -.2), (0, pi / 4, 0), r)
        lathe([(-.55, .02), (-.42, .16), (-.34, .3), (-.2, .34)], iron, 10, (0, 0, -.2), parent=r)
        top = 5.1
        for x in (-1, 1):
            for y in (-1, 1):
                a = V((x * width * .48, y * depth * .46, 0))
                tube([a, a + V((0, 0, 1.05))], .055, iron, 8, parent=r)
                b = V((x * .55, 0, top))
                rope(a + V((0, 0, 1.05)), b, 0, iron, .032, r)
            tube([(x * width * .48, -depth * .46, .98), (x * width * .48, depth * .46, .98)], .04, iron, 8, parent=r)
        tube([(-width * .48, depth * .46, .98), (width * .48, depth * .46, .98)], .04, iron, 8, parent=r)
        tube([(.55 * cos(a), .55 * sin(a), top) for a in np.linspace(0, tau, 33)], .09, iron, 8, closed=False, parent=r)
        for x in (-.42, .42):
            chain((x, 0, top + up), up, iron, .42, r)

    def move(self, z, t, sway=1.):
        self.root.location.z = z + .02 * sin(t * 6.1) * sway
        self.root.rotation_euler = (.006 * sin(t * 1.7) * sway, .011 * sin(t * 1.3 + 1) * sway, 0)


def carve(text, at, size=.7, mat=None, turn=(pi / 2, 0, 0), depth=.05, parent=None, align="CENTER"):
    """Raised lettering in the game's own display face."""
    c = bpy.data.curves.new("Text", "FONT")
    font = HERE.parents[1] / "Unreal/Content/Slate/Fonts/Spectral/Spectral-Bold.ttf"
    c.font = next((f for f in bpy.data.fonts if f.filepath == str(font)), None) or bpy.data.fonts.load(str(font))
    c.body, c.size, c.extrude, c.bevel_depth = text, size, depth, .008
    c.align_x, c.align_y = align, "CENTER"
    c.space_character = 1.12
    o = bpy.data.objects.new("Text", c)
    o.location, o.rotation_euler = at, turn
    c.materials.append(mat or paint(0xe8b85a, .35, .7, bump=0))
    return link(o, parent)


def toadstool(at, h=1.6, cap=0x2fae9a, glow=0x67ffd8, seed=0, parent=None, strength=1.6):
    """Warrens fungus: pale stalk, lit gills, freckled cap."""
    rng = random.Random(seed)
    o = empty(at, parent)
    bend = rng.uniform(-.25, .25)
    pts = curve([(0, 0, -.1), (bend * .3, 0, h * .4), (bend, 0, h * .92)], 6)
    tube(pts, [.13 * h * (1.25 - .55 * i / len(pts)) for i in range(len(pts))], paint(0xc9b79a, .9), 10, parent=o)
    head = empty((bend, 0, h * .9), o)
    head.rotation_euler = (rng.uniform(-.15, .15), bend * .7, 0)
    lathe([(-.1, .16), (-.13, .62), (-.05, .68), (.08, .62), (.26, .42), (.38, .18), (.41, .02)], paint(cap, .5, bump=.15), 18, size=h * .8, parent=head)
    lathe([(-.105, .12), (-.14, .58), (-.15, .56), (-.12, .1)], emit(glow, strength * 2.6, "gill"), 18, size=h * .8, parent=head)
    for i in range(6):
        a, r = rng.uniform(0, tau), rng.uniform(.15, .5)
        z = .41 - r * r * 1.05
        place(boulder(3, emit(glow, strength, "freckle"), level=2), (r * cos(a) * h * .8, r * sin(a) * h * .8, z * h * .8), size=.05 * h, parent=head)
    return o


def spire(at, mat, h=2., n=5, seed=0, spread=.6, down=False, parent=None):
    """A crystal cluster."""
    rng = random.Random(seed)
    o = empty(at, parent)
    if down:
        o.rotation_euler = (pi, 0, 0)
    for i in range(n):
        a = tau * i / n + rng.uniform(-.4, .4)
        k = 1. if i == 0 else rng.uniform(.35, .75)
        lean = 0 if i == 0 else rng.uniform(.3, .62) * spread / .6
        crystal(mat, (cos(a) * .18 * h * (i > 0), sin(a) * .18 * h * (i > 0), -.1), h * k, h * .13 * (.6 + .5 * k), (-lean * sin(a), lean * cos(a), a), parent=o)
    return o


class Build:
    """Parts that arrive one after another as a mission's progress goes from 0 to 1."""

    def __init__(self, at, size=1.):
        self.root = empty(at)
        self.root.scale = (size,) * 3
        self.parts, self.lamps = [], []

    def part(self, k, o, over=.075):
        self.parts.append((k, o, V(o.location), o.scale.copy(), o.rotation_euler.copy(), over))
        return o

    def lantern(self, at, k, energy=190):
        glass = own(emit(AMBER, 0, "camp"))
        hook = self.part(k, empty(at, self.root))
        lathe([(-.22, .1), (-.18, .13), (.16, .12), (.2, .08)], glass, 8, parent=hook)
        lathe([(.2, .15), (.27, .1), (.3, .02)], paint(0x31343f, .5, .75), 8, parent=hook)
        lamp = light((0, -.2, 0), AMBER, 0, .15, shadow=False)
        lamp.parent = hook
        self.lamps.append((glass, lamp, energy))

    def shine(self, level, t):
        f = 1 + .06 * sin(t * 12.3) + .04 * sin(t * 21)
        for glass, lamp, energy in self.lamps:
            power(glass, 10 * max(0, level) * f)
            lamp.data.energy = energy * max(0, level) * f

    def grow(self, u, t=0., drop=1.5):
        for k, o, home, size, turn, over in self.parts:
            v = back(k, k + over, u, 1.8)
            for c in (o, *family(o)):
                hide(c, v <= 0)
            o.location = home + V((0, 0, (1 - clamp(v)) * drop))
            o.scale = size * max(.001, v)
        self.shine(back(.95, .985, u, 4.) if u < 1 else 1., t)

    def gather(self, u, t=0., reach=7., seed=0):
        """The Void builds without hands: every part drifts in from the dark and settles."""
        rng = random.Random(seed)
        for i, (k, o, home, size, turn, over) in enumerate(self.parts):
            d = V((rng.uniform(-1, 1), rng.uniform(-.7, .5), rng.uniform(-.5, 1.))).normalized() * reach * rng.uniform(.6, 1.2)
            spin = [rng.uniform(-2.6, 2.6) for _ in range(3)]
            v = ease(k * .72, k * .72 + .26, u)
            w = (1 - v) ** 1.6
            drift = V((sin(t * .8 + i), cos(t * .7 + i * 2), sin(t * .6 + i * 3))) * .16 * (1 - v)
            o.location = home + d * w + drift
            o.rotation_euler = [a + b * w for a, b in zip(turn, spin)]
            for c in (o, *family(o)):
                hide(c, False)
        self.shine(back(.95, .985, u, 4.) if u < 1 else 1., t)


class Watchtower(Build):
    """Stone foot, timber legs, a fighting deck and a beacon."""

    def __init__(self, at, size=1., stone=None):
        super().__init__(at, size)
        r, part = self.root, self.part
        wood, dark = paint(0x74492c, .84, top=0xa8774a), paint(0x4d3422, .85)
        stone = stone or paint(0x55617f, .88, top=0x8492b4, under=0x141826)
        cloth, gold = paint(0x9c2734, .9, top=0xc04a46), paint(0xd7a03f, .4, .7, bump=0)
        for j in range(3):
            for i in range(10):
                a = tau * (i + .5 * (j % 2)) / 10
                part(.02 + .05 * j + .004 * i, block((.98, .62, .56), stone, .06, (1.42 * cos(a), 1.42 * sin(a), .28 + .57 * j), (0, 0, a + pi / 2), r, i % 4, .03), .04)
        part(.18, block((2.3, 2.3, .2), wood, .04, (0, 0, 1.72), parent=r))
        for x in (-1, 1):
            for y in (-1, 1):
                part(.2 + .02 * (x + y + 2), timber((x * .95, y * .95, 1.6), (x * .8, y * .8, 5.6), .22, dark, r))
        for h0, h1, k in ((1.9, 3.6, .3), (3.7, 5.4, .36)):
            for s in (-1, 1):
                part(k, timber((-.95, s * .92, h0), (.88, s * .86, h1), .12, wood, r))
                part(k + .02, timber((.95, s * .92, h0), (-.88, s * .86, h1), .12, wood, r))
                part(k + .03, timber((s * .92, -.95, h0), (s * .86, .88, h1), .12, wood, r))
        for i in range(9):
            part(.44 + .008 * i, block((.33, 2.9, .13), wood, .03, (-1.32 + i * .33, 0, 5.68), parent=r, seed=i % 4, wobble=.02), .04)
        for i in range(10):
            z = 1.9 + i * .38
            part(.4 + .012 * i, tube([(-.24, -1.2, z), (.24, -1.2, z)], .035, wood, 6, parent=r), .03)
        for s in (-1, 1):
            part(.4, tube([(s * .24, -1.2, 1.6), (s * .24, -1.2, 5.9)], .045, dark, 6, parent=r))
        for s in (-1, 1):
            for i in range(5):
                part(.54 + .008 * i, block((.42, .12, .8 if i % 2 == 0 else .52), wood, .03, (-1.16 + i * .58, s * 1.4, 6.05 if i % 2 == 0 else 5.95), parent=r), .04)
                part(.55 + .008 * i, block((.12, .42, .8 if i % 2 == 0 else .52), wood, .03, (s * 1.4, -1.16 + i * .58, 6.05 if i % 2 == 0 else 5.95), parent=r), .04)
        for x in (-1, 1):
            for y in (-1, 1):
                part(.63, timber((x * 1.2, y * 1.2, 5.7), (x * 1.1, y * 1.1, 7.7), .15, dark, r))
        part(.72, lathe([(7.5, 2.05), (7.56, 2.1), (8.2, 1.2), (8.9, .45), (9.35, .06)], cloth, 8, turn=(0, 0, pi / 8), parent=r))
        part(.75, lathe([(9.3, .12), (9.42, .17), (9.6, .05), (9.85, .02)], gold, 8, parent=r))
        part(.84, banner((0, -1.5, 5.6), 1.15, 2.1, parent=r))
        self.lantern((0, 0, 7.0), .9, 420)


class Bridge(Build):
    """Planks laid one at a time across the drop."""

    def __init__(self, a, b, width=1.9, sag=.42):
        super().__init__((0, 0, 0))
        a, b, r, part = V(a), V(b), self.root, self.part
        wood, dark, hemp = paint(0x74492c, .84, top=0xa8774a), paint(0x4d3422, .85), paint(0x9a7a4e, .95, bump=0)
        n = round((b - a).length / .46)
        self.line = lambda u: a.lerp(b, u) - V((0, 0, 1)) * sag * sin(pi * u)
        for e, k in ((a, .02), (b, .3)):
            for s in (-1, 1):
                part(k, timber(e + V((0, s * width / 2, -.5)), e + V((0, s * width / 2, 1.3)), .24, dark, r))
        for s in (-1, 1):
            o = V((0, s * width / 2, 0))
            part(.34, tube([self.line(i / 16) + o + V((0, 0, 1.15)) for i in range(17)], .035, hemp, 6, parent=r))
            part(.34, tube([self.line(i / 16) + o + V((0, 0, -.05)) for i in range(17)], .05, hemp, 6, parent=r))
        for i in range(n):
            u = (i + .5) / n
            slope = -sag * pi * cos(pi * u) / (b - a).length
            part(.42 + .5 * u, block((.42, width, .11), wood, .025, self.line(u), (0, -slope, 0), r, i % 4, .02), .035)
            if i % 2:
                for s in (-1, 1):
                    q = self.line(u) + V((0, s * width / 2, 0))
                    part(.43 + .5 * u, tube([q, q + V((0, 0, 1.15))], .018, hemp, 5, parent=r), .03)


class Cache(Build):
    """Crates, barrels and sacks under a lean-to."""

    def __init__(self, at, size=1.):
        super().__init__(at, size)
        r, part = self.root, self.part
        dark, cloth = paint(0x4d3422, .85), paint(0x37577a, .9, top=0x5a80a4)
        for i, (x, y, z, s, a) in enumerate(((-1., .5, 0, .85, .1), (0, .6, 0, .9, -.15), (.95, .45, 0, .8, .3), (-.55, .55, .86, .75, .4), (.42, .6, .88, .7, -.2), (-.05, .6, 1.62, .55, .7))):
            part(.05 + .09 * i, crate((x, y, z), s, a, parent=r))
        for i, x in enumerate((-1.5, -.75, 1.55)):
            part(.55 + .06 * i, barrel((x, -.45 + .2 * (i == 2), 0), 1.05, r))
        for x in (-1.9, 1.9):
            part(.74, timber((x, -.9, 0), (x, -.9, 2.3), .16, dark, r))
            part(.74, timber((x, 1.3, 0), (x, 1.3, 2.9), .16, dark, r))
        verts = [(x * 2.15, -1.3 + 2.8 * v, 2.28 + .62 * v - .12 * sin(pi * v) + .03 * sin(x * 9)) for v in (0, .25, .5, .75, 1) for x in (-1, -.5, 0, .5, 1)]
        part(.84, solid("Lean-to", verts, [(j * 5 + i, j * 5 + i + 1, j * 5 + i + 6, j * 5 + i + 5) for j in range(4) for i in range(4)], cloth, parent=r))
        self.lantern((0, -.95, 1.95), .9, 120)


class Outpost(Build):
    """A warband camp on a cleared layer. grow() raises it from survey stakes to lit windows."""

    def __init__(self, at, size=1.):
        super().__init__(at, size)
        r, part = self.root, self.part
        wood, dark = paint(0x74492c, .84, top=0xa8774a), paint(0x4d3422, .85)
        cloth, gold = paint(0x9c2734, .9, top=0xc04a46), paint(0xd7a03f, .4, .7, bump=0)
        for i, x in enumerate((-1.7, 0, 1.7)):
            for y in (-1, 1):
                part(.05 + .03 * i, timber((x, y, -.1), (x, y, .75), .26, dark, r, i))
        for i in range(9):
            part(.18 + .02 * i, block((.45, 2.5, .13), wood, .03, (-1.8 + i * .45, 0, .8), parent=r, seed=i % 4, wobble=.02))
        for i, x in enumerate((-1.7, 1.7)):
            for y in (-1, 1):
                part(.4 + .03 * i, timber((x, y, .8), (x, y, 2.7), .2, dark, r, 4 + i))
        for y in (-1, 1):
            part(.52, timber((-1.9, y, 2.7), (1.9, y, 2.7), .2, wood, r))
        part(.56, timber((-1.95, 0, 3.75), (1.95, 0, 3.75), .2, wood, r))
        for x in (-1.7, 1.7):
            part(.54, timber((x, -1, 2.7), (x, 0, 3.75), .16, wood, r))
            part(.54, timber((x, 1, 2.7), (x, 0, 3.75), .16, wood, r))
        verts, faces = [], []
        for i in range(13):
            for j in range(9):
                u, v = i / 12, j / 8
                y = (v - .5) * 2.9
                z = 3.86 - abs(v - .5) * 2.35 - .1 * sin(pi * u) * (1 - abs(2 * v - 1)) + .05 * sin(u * 21) * abs(2 * v - 1)
                verts.append(((u - .5) * 4.2, y, z))
        for i in range(12):
            for j in range(8):
                a = i * 9 + j
                faces.append((a, a + 9, a + 10, a + 1))
        part(.66, solid("Canvas", verts, faces, cloth, parent=r))
        for x in (-2.1, 0, 2.1):
            tube([(x, (v - .5) * 2.92, 3.88 - abs(v - .5) * 2.35 - (.1 if x == 0 else 0)) for v in np.linspace(0, 1, 9)], .035, gold, 6, parent=part(.68, empty(parent=r)))
        part(.74, crate((-1.15, .35, .87), .62, .2, parent=r))
        part(.77, crate((-.45, .55, .87), .5, -.3, parent=r))
        part(.8, barrel((1.2, .5, .87), .85, r))
        self.pole = part(.84, tube([(2.05, -1.1, 0), (2.05, -1.1, 5.2)], .06, dark, 8, parent=r))
        self.flag = part(.88, banner((2.72, -1.1, 5.), 1.2, 1.5, parent=r))
        self.lantern((-.1, -1.05, 2.35), .86)
