"""Blender's side of the workshop: settle the paint in the corners, look at the result, write the file.

Light is never stored in a model. Unreal traces it live, so that a lamp on its
way down or a core that wakes can change the whole hall.
"""
from pathlib import Path

import bpy
import numpy as np

MIRROR = np.array([1, -1, 1], np.float32)


def lighting_device(context):
    """Use a device that Cycles can actually run with the installed driver."""
    prefs = context.preferences.addons['cycles'].preferences
    kinds = [entry[0] for entry in prefs.get_device_types(context) if entry[0] != 'NONE']
    # Keep Blender's native choice (Metal on Apple silicon). When a card
    # offers both NVIDIA backends, OptiX can accelerate the shadow rays.
    kinds.sort(key=lambda kind: (kind != prefs.compute_device_type, kind != 'OPTIX'))
    for kind in kinds:
        devices = prefs.get_devices_for_type(kind)
        usable = {device.id for device in devices if device.type == kind and device.meets_driver_requirement}
        if not usable:
            continue
        prefs.compute_device_type = kind
        for device in prefs.devices:
            device.use = device.id in usable
        if prefs.has_active_device():
            names = ', '.join(device.name for device in prefs.devices if device.use)
            print(f'Deep lighting · {kind} · {names}', flush=True)
            return 'GPU'
    print('Deep lighting · CPU', flush=True)
    return 'CPU'


def clean():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    scene.render.engine = 'CYCLES'
    scene.cycles.device = lighting_device(bpy.context)
    scene.world = bpy.data.worlds.new('Deep')
    scene.world.use_nodes = True
    return scene


def place(model, name=None):
    """A Blender object with the model's fields as attributes."""
    p = model.field('point') * MIRROR
    tris, quads = np.concatenate(model.tris), np.concatenate(model.quads)
    data = bpy.data.meshes.new(name or model.name)
    # Mirroring turns every face around.
    loops = np.concatenate([tris[:, ::-1].ravel(), quads[:, ::-1].ravel()])
    sizes = np.concatenate([np.full(len(tris), 3), np.full(len(quads), 4)])
    data.vertices.add(len(p))
    data.vertices.foreach_set('co', p.ravel())
    data.loops.add(len(loops))
    data.loops.foreach_set('vertex_index', loops.astype(np.int32))
    data.polygons.add(len(sizes))
    data.polygons.foreach_set('loop_start', (np.cumsum(sizes) - sizes).astype(np.int32))
    data.polygons.foreach_set('use_smooth', np.ones(len(sizes), bool))
    data.update(calc_edges=True)
    data.normals_split_custom_set_from_vertices((model.field('normal') * MIRROR).astype(np.float64))
    layer = data.color_attributes.new(name='dye', type='FLOAT_COLOR', domain='POINT')
    layer.data.foreach_set('color', np.column_stack([model.field('dye'), np.ones(len(p))]).astype(np.float32).ravel())
    for key in ('glow', 'ember', 'rough', 'metal'):
        layer = data.attributes.new(name=key, type='FLOAT', domain='POINT')
        layer.data.foreach_set('value', model.field(key))
    thing = bpy.data.objects.new(name or model.name, data)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def _nodes(material):
    material.use_nodes = True
    tree = material.node_tree
    tree.nodes.clear()
    return tree, tree.nodes.new, tree.links.new


def _attribute(tree, name):
    node = tree.nodes.new('ShaderNodeAttribute')
    node.attribute_name = name
    return node


def _times(tree, a, b, kind='MULTIPLY'):
    node = tree.nodes.new('ShaderNodeVectorMath')
    node.operation = kind
    for socket, value in zip(node.inputs, (a, b)):
        if hasattr(value, 'links') or hasattr(value, 'node'):
            tree.links.new(value, socket)
        else:
            socket.default_value = value
    return node.outputs[0]


def surface(ember=(1., .32, .06), heat=1., fog=None):
    """The game's material, without its brushwork. `fog` is (color, density) for everything behind the back wall."""
    from .kit import linear
    material = bpy.data.materials.new('Deep')
    tree, new, link = _nodes(material)
    dye, glow, hot = (_attribute(tree, key) for key in ('dye', 'glow', 'ember'))
    shine = _times(tree, _times(tree, dye.outputs['Color'], glow.outputs['Vector']),
                   _times(tree, hot.outputs['Vector'], tuple(heat * c for c in ember)), 'ADD')
    body = new('ShaderNodeBsdfPrincipled')
    link(dye.outputs['Color'], body.inputs['Base Color'])
    link(_attribute(tree, 'rough').outputs['Fac'], body.inputs['Roughness'])
    link(_attribute(tree, 'metal').outputs['Fac'], body.inputs['Metallic'])
    body.inputs['Specular IOR Level'].default_value = .25
    link(shine, body.inputs['Emission Color'])
    body.inputs['Emission Strength'].default_value = 1
    out = new('ShaderNodeOutputMaterial').inputs['Surface']
    if fog is None:
        link(body.outputs[0], out)
        return material
    # Unreal's height fog: it starts behind the hall and never hides more than six tenths.
    where = new('ShaderNodeSeparateXYZ')
    link(new('ShaderNodeNewGeometry').outputs['Position'], where.inputs[0])

    def sum_(kind, a, b):
        node = new('ShaderNodeMath')
        node.operation = kind
        for socket, value in zip(node.inputs, (a, b)):
            if hasattr(value, 'node'):
                link(value, socket)
            else:
                socket.default_value = value
        return node.outputs[0]
    way = sum_('MAXIMUM', sum_('SUBTRACT', where.outputs['X'], 560.), 0.)
    clear = sum_('POWER', np.exp(-.000703 * fog[1]), way)
    seen = new('ShaderNodeLightPath').outputs['Is Camera Ray']
    share = sum_('MULTIPLY', sum_('MINIMUM', sum_('SUBTRACT', 1., clear), .60), seen)
    air = new('ShaderNodeEmission')
    air.inputs['Color'].default_value = (*linear(fog[0]), 1)
    both = new('ShaderNodeMixShader')
    link(share, both.inputs[0])
    link(body.outputs[0], both.inputs[1])
    link(air.outputs[0], both.inputs[2])
    link(both.outputs[0], out)
    return material


def card(spec):
    """The hidden wall in front of the hall. It gives light back, and the camera looks through it."""
    from .kit import linear
    bpy.ops.mesh.primitive_cube_add(size=1, location=tuple(np.asarray(spec.at, np.float32) * MIRROR))
    thing = bpy.context.object
    thing.scale = (20, spec.shape[1], spec.shape[0])
    material = bpy.data.materials.new('Card')
    tree, new, link = _nodes(material)
    body = new('ShaderNodeBsdfPrincipled')
    body.inputs['Base Color'].default_value = (*[spec.size / 1000] * 3, 1)
    body.inputs['Roughness'].default_value = 1
    body.inputs['Specular IOR Level'].default_value = 0
    body.inputs['Emission Color'].default_value = (*linear(spec.color), 1)
    body.inputs['Emission Strength'].default_value = spec.power
    link(body.outputs[0], new('ShaderNodeOutputMaterial').inputs['Surface'])
    thing.data.materials.append(material)
    thing.visible_camera = thing.visible_shadow = thing.visible_glossy = False
    return thing


def lamp(spec, name='Lamp'):
    if spec.role == 'G':
        return card(spec)
    from .kit import linear
    from mathutils import Vector
    data = bpy.data.lights.new(name, spec.kind)
    data.color = tuple(linear(spec.color))
    data.energy = spec.power * (1. if spec.kind == 'SUN' else 1e4)
    if spec.kind == 'AREA':
        data.shape = 'RECTANGLE'
        data.size, data.size_y = spec.shape or (spec.size, spec.size)
        data.use_shadow = spec.shadow
    elif spec.kind == 'SUN':
        data.angle = spec.size
    else:
        data.shadow_soft_size = spec.size
        if spec.kind == 'SPOT':
            data.spot_size, data.spot_blend = spec.shape or (1., .6)
    thing = bpy.data.objects.new(name, data)
    thing.location = tuple(np.asarray(spec.at, np.float32) * MIRROR)
    if spec.aim is not None:
        way = Vector(np.asarray(spec.aim, np.float64) * MIRROR)
        thing.rotation_euler = way.to_track_quat('-Z', 'Y').to_euler()
    bpy.context.scene.collection.objects.link(thing)
    return thing


def ambient(color, strength):
    from .kit import linear
    node = bpy.context.scene.world.node_tree.nodes.get('Background')
    node.inputs['Color'].default_value = (*linear(color), 1)
    node.inputs['Strength'].default_value = strength


def occlude(models, others=(), *, reach=85., samples=32):
    """Darken what is closed in, towards the cool of a shadow and never to black."""
    from .mason import COOL, to_linear
    scene = bpy.context.scene
    scene.world.light_settings.distance = reach
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False
    scene.render.bake.target = 'VERTEX_COLORS'
    things = [place(one) for one in (*models, *others)]
    plain = bpy.data.materials.new('Plain')
    for thing in things:
        thing.data.materials.append(plain)
    for model, thing in zip(models, things):
        shade = thing.data.color_attributes.new(name='shade', type='FLOAT_COLOR', domain='POINT')
        thing.data.color_attributes.active_color = shade
        bpy.ops.object.select_all(action='DESELECT')
        thing.select_set(True)
        bpy.context.view_layer.objects.active = thing
        bpy.ops.object.bake(type='AO')
        out = np.empty(len(thing.data.vertices) * 4, np.float32)
        shade.data.foreach_get('color', out)
        shut = np.clip((1 - out.reshape(-1, 4)[:, 0]) * 1.25 - .16, 0, 1)
        matte = 1 - np.clip(model.field('glow'), 0, 1)
        shut = shut * matte
        dye = model.field('dye') * (1 - .42 * shut)[:, None]
        k = (.40 * shut)[:, None]
        model.parts['dye'] = [(dye * (1 - k) + to_linear(COOL) * k).astype(np.float32)]
    for thing in things:
        bpy.data.objects.remove(thing, do_unlink=True)


def only(light, things):
    """A light for these things and nothing else, like a lighting channel in Unreal."""
    group = bpy.data.collections.new(light.name)
    for thing in things:
        group.objects.link(thing)
    light.light_linking.receiver_collection = group


def picture(models, path, *, target=(60, 122, 262), distance=2700., pitch=-9.5, yaw=0., lens=34., size=(1600, 900), lamps=(),
            samples=192, bounces=6, region=None, heat=1., ember=(1., .32, .06)):
    """What the game's camera would see, with every ray of light traced. The game should come close to this."""
    from .kit import Lamp
    from .rig import REGIONS
    scene = bpy.context.scene
    things, near, away = [], [], []
    air = REGIONS.get(region)
    look = surface(ember, heat, air and (air.fog, air.thick))
    for model in models:
        thing = place(model)
        thing.data.materials.append(look)
        # The far rooms never stand in the light's way. In the game they don't either.
        thing.visible_shadow = not model.name.startswith('DeepFar')
        things.append(thing)
        for side in (-1, 1):
            # Every hall carries the next one on its back.
            twin = bpy.data.objects.new(thing.name, thing.data)
            twin.location.z = 760 * side
            twin.visible_shadow = thing.visible_shadow
            bpy.context.scene.collection.objects.link(twin)
            things.append(twin)
        (near if thing.visible_shadow else away).extend(things[-3:])
    ambient(0x000000, 0.)
    for one in lamps:
        things.append(lamp(one))
        if things[-1].type == 'LIGHT':
            only(things[-1], near)
    if air:
        y, p = np.radians(150), np.radians(-35)
        things.append(lamp(Lamp((0, 0, 0), air.key[0], air.far, np.radians(3), 'SUN', aim=(np.cos(p) * np.cos(y), np.cos(p) * np.sin(y), np.sin(p)), shadow=False)))
        only(things[-1], away)
    data = bpy.data.cameras.new('Eye')
    data.angle = np.radians(lens)
    data.clip_end = 60000
    eye = bpy.data.objects.new('Eye', data)
    p, y = np.radians(pitch), np.radians(yaw)
    ahead = np.array([np.cos(p) * np.cos(y), np.cos(p) * np.sin(y), np.sin(p)])
    from mathutils import Vector
    eye.location = tuple((np.asarray(target) - ahead * distance) * MIRROR)
    eye.rotation_euler = Vector(ahead * MIRROR).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(eye)
    things.append(eye)
    scene.camera = eye
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.resolution_percentage = 100
    scene.cycles.samples = samples
    scene.cycles.max_bounces = scene.cycles.diffuse_bounces = bounces
    scene.cycles.sample_clamp_indirect = 6
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = 'Filmic'
    scene.view_settings.look = 'Medium High Contrast'
    scene.render.image_settings.file_format = 'JPEG' if str(path).endswith('jpg') else 'PNG'
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    for thing in things:
        bpy.data.objects.remove(thing, do_unlink=True)


def _repair_normals(data, model, index):
    """Keep the sculpted direction where Blender cannot encode a corner normal."""
    def valid(vectors):
        return np.isfinite(vectors).all(axis=1) & (np.linalg.norm(vectors, axis=1) >= 1e-4)

    corners = np.empty((len(index), 3), np.float32)
    data.corner_normals.foreach_get('vector', corners.ravel())
    bad = ~valid(corners)
    if not bad.any():
        return
    # A short edge almost parallel to the face normal leaves no usable
    # reference for Blender's two angles. Store vectors on the same corners,
    # keeping every direction that survived the conversion.
    source = model.field('normal') * MIRROR
    lost = index[bad]
    directions = source[lost]
    # A chip flattened by the bevel can lack even a source normal. The
    # bevel's copy of the same point still has a direction. Allow for rounding.
    missing = ~valid(directions)
    if missing.any():
        points = model.field('point')
        unusable = ~valid(source)
        for i in np.flatnonzero(missing):
            delta = points - points[lost[i]]
            squared = np.einsum('ij,ij->i', delta, delta)
            squared[unusable] = np.inf
            nearest = squared.argmin()
            if squared[nearest] > .001 ** 2:
                raise ValueError(f'{model.name} has no normal at vertex {lost[i]}')
            directions[i] = source[nearest]
    corners[bad] = directions / np.linalg.norm(directions, axis=1, keepdims=True)
    data.attributes.remove(data.attributes['custom_normal'])
    layer = data.attributes.new('custom_normal', 'FLOAT_VECTOR', 'CORNER')
    layer.data.foreach_set('vector', corners.ravel())
    data.update()
    data.corner_normals.foreach_get('vector', corners.ravel())
    if not valid(corners).all():
        raise ValueError(f'{model.name} lost corner normals before export')


def export(model, folder, lamps=()):
    """An FBX with the channels that M_Deep reads, and the places of its lamps."""
    if not model.count:
        raise RuntimeError(f'{model.name} is empty')
    thing = place(model)
    data = thing.data
    f = model.field
    p = f('point')
    n = len(p)
    # UV3.x already controls when a building appears. Preserve it and all
    # ember/edge weights. Named finishes use the other half of this UV.
    from fabrics import check_selectors
    index = np.empty(len(data.loops), np.int32)
    data.loops.foreach_get('vertex_index', index)
    first = np.empty(len(data.polygons), np.int32)
    data.polygons.foreach_get('loop_start', first)
    rough, metal, spec, selector = (f(key)[index] for key in ('rough', 'metal', 'spec', 'selector'))
    if model.seams:
        # Blender reverses each face in place(). Only clay boundaries and
        # tube bends have a recorded owner. Other mixed selectors must fail.
        def varies(a):
            return np.minimum.reduceat(a, first) != np.maximum.reduceat(a, first)
        end = np.append(first[1:], len(index))
        for i in np.flatnonzero(varies(selector) | ((selector[first] >= 0) & varies(spec))):
            at = slice(first[i], end[i])
            key = tuple(index[at][::-1])
            if key in model.seams:
                edge, metal[at], selector[at], spec[at] = model.seams[key]
                rough[at] = edge[::-1]
    check_selectors(model.name, spec, selector, first=first)
    # A named repeat describes one physical width. Painted specular can vary.
    if np.any((spec[first] < 0) & (np.minimum.reduceat(spec, first) != np.maximum.reduceat(spec, first))):
        raise ValueError(f'{model.name} mixes grain widths on one face')
    rows = [(rough, metal), (f('glow')[index], spec), (f('ember')[index], f('wear')[index]),
            (f('order')[index], np.maximum(selector, 0))]
    _repair_normals(data, model, index)
    for title, (a, b) in zip(('Finish', 'Glow', 'Ember', 'Order'), rows):
        layer = data.uv_layers.new(name=title, do_init=False)
        layer.data.foreach_set('uv', np.column_stack([a, 1 - b]).astype(np.float32).ravel())
    # Unreal keeps eight bits of every color. A dark tone survives better as its root.
    data.color_attributes['dye'].data.foreach_set('color', np.column_stack([np.sqrt(np.clip(f('dye'), 0, 1)), np.ones(n)]).astype(np.float32).ravel())
    for key in ('glow', 'ember', 'rough', 'metal'):
        data.attributes.remove(data.attributes[key])
    data.color_attributes.active_color = data.color_attributes['dye']
    bpy.ops.object.select_all(action='DESELECT')
    thing.select_set(True)
    bpy.context.view_layer.objects.active = thing
    hooks = []
    for index, one in enumerate(lamps):
        hook = bpy.data.objects.new(one.label(index), None)
        hook.location = tuple(np.asarray(one.at, np.float32) * MIRROR)
        hook.parent = thing
        bpy.context.scene.collection.objects.link(hook)
        hook.select_set(True)
        hooks.append(hook)
    path = Path(folder) / (model.name + '.fbx')
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={'MESH', 'EMPTY'}, bake_anim=False, mesh_smooth_type='FACE',
                             apply_unit_scale=True, colors_type='LINEAR', axis_forward='Y', axis_up='Z')
    for one in (*hooks, thing):
        bpy.data.objects.remove(one, do_unlink=True)
    return path


if __name__ == '__main__' and bpy.app.background:
    # The --workers probe starts its own factory session and makes no art.
    lighting_device(bpy.context)
