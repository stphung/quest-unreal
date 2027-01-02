"""Editor Data Validation for Quest's generated assets and any authored scene.

init_unreal.py registers these rules in the editor and in every import project.
An error means that the game would lose something. A warning asks for a review.
"""
from collections import defaultdict, deque
import math
from pathlib import Path
import time

import unreal as ue

import landmarks


# Physical surfaces. M_DeepCard and the other effects have their own lighting.
FINISHES = {f'/Game/M_{name}.M_{name}': decoder
            for decoder, names in (('MF_VertexRole', ('Meadow', 'Verge', 'Flurry', 'Defeat', 'Vision', 'Squall')),
                                   ('MF_PackedRole', ('Company', 'Deep', 'DeepWorks', 'Hide')))
            for name in names}
CHANNELS = dict(BASE_COLOR='BaseColor', METALLIC='Metallic', ROUGHNESS='Roughness',
                SPECULAR='Specular', NORMAL='Normal', AMBIENT_OCCLUSION='AmbientOcclusion')
# These add their own over the finish, in the custom node that Paint feeds.
COVERED = {'/Game/M_Vision.M_Vision': dict(BaseColor='Base'),
           '/Game/M_Hide.M_Hide': dict(BaseColor='Base', Roughness='Rough', Normal='Normal'),
           '/Game/M_Squall.M_Squall': dict(BaseColor='Base', Roughness='Rough', Normal='Normal')}
# Scalar and vector parameters set by Halls.cpp and Descent.cpp.
PARAMETERS = {
    '/Game/M_Deep.M_Deep': (('Heat', 'Sleep', 'Front', 'Blaze'), ('Ember',)),
    '/Game/M_DeepWorks.M_DeepWorks': (('Heat', 'Stage', 'Drop', 'Rim'), ('Ember',)),
    '/Game/M_DeepCard.M_DeepCard': (('Paint',), ('Glow',)),
}
# Script, sRGB, compression and mips. Only the Armory sheet carries color.
TEXTURES = {
    '/Game/T_Fieldwork.T_Fieldwork': ('material.py', False, 'TC_MASKS', None),
    '/Game/T_Sunbreak.T_Sunbreak': ('daylight.py', False, 'TC_MASKS', None),
    '/Game/T_Grain.T_Grain': ('import_surfaces.py', False, 'TC_BC7', 'TMGS_SIMPLE_AVERAGE'),
    '/Game/T_Armory.T_Armory': ('import_armory.py', True, 'TC_EDITOR_ICON', None),
}
# A cooked game draws the engine's default material where one of these is off.
USAGES = {
    '/Game/M_Meadow.M_Meadow': ('MATUSAGE_SKELETAL_MESH', 'MATUSAGE_NIAGARA_MESH_PARTICLES'),
    '/Game/M_Flurry.M_Flurry': ('MATUSAGE_NIAGARA_MESH_PARTICLES',),
    '/Game/M_Flame.M_Flame': ('MATUSAGE_NIAGARA_MESH_PARTICLES',),
    '/Game/M_Whitecaps.M_Whitecaps': ('MATUSAGE_NIAGARA_MESH_PARTICLES',),
    '/Game/M_Smoke.M_Smoke': ('MATUSAGE_NIAGARA_MESH_PARTICLES',),
    '/Game/M_Defeat.M_Defeat': ('MATUSAGE_SKELETAL_MESH',),
    '/Game/M_Hide.M_Hide': ('MATUSAGE_SKELETAL_MESH',),
    '/Game/M_Squall.M_Squall': ('MATUSAGE_SKELETAL_MESH',),
    '/Game/M_Company.M_Company': ('MATUSAGE_SKELETAL_MESH',),
}
HEROES = tuple(f'/Game/Figures/{name}.{name}' for name in sorted(landmarks.HEROES))
# The equipment meshes still have their own attachment bones.
HERO_BONES = dict(landmarks.HERO_PARENTS, Root=None, Blink='Head')
# People who act in a scene but never fight. Depths.cpp poses their joints by name.
PEOPLE = ('/Game/Figures/Captain.Captain',)
PERSON_BONES = dict(Pelvis=None, Spine='Pelvis', Chest='Spine', Neck='Chest', Head='Neck', Blink='Head',
                    ForearmL='ArmL', HandL='ForearmL', ForearmR='ArmR', HandR='ForearmR',
                    CalfL='ThighL', FootL='CalfL', CalfR='ThighR', FootR='CalfR',
                    SkirtFL='Pelvis', SkirtBL='Pelvis', SkirtFR='Pelvis', SkirtBR='Pelvis')
# Forward aims anyone else, and strikes and hits use the other two.
FIGURE_BONES = dict(Forward=None, Impact=None, Body=None)
# Both heroes play the same full poses. Lengths exclude the last key at 30 Hz.
MESHES = '/Game/Characters/Mannequins/Meshes'
MANNEQUIN = MESHES + '/SK_Mannequin.SK_Mannequin'
CLIPS = dict(Walk=45, Idle=227, Guard=1, Cut=69, Rise=69, Cross=69, Thrust=69)
QUADRUPEDS = ('FieldBoar', 'GrassHare')
MOTIONS = {f'Hero{action}': action for action in CLIPS}
MOTIONS.update({f'{rig}Strike': 'Strike' for rig in QUADRUPEDS})
CHARGE_BONES = ('Root', 'Body', 'Forward', 'Spine', 'Head', 'Impact', 'EarNear', 'EarFar',
                *(leg + side + joint for leg in ('Front', 'Hind') for side in ('Near', 'Far')
                  for joint in ('', 'Shin', 'Foot')))


def folder(asset):
    return asset.get_path_name().rsplit('/', 1)[0]


def absent(required, names):
    # Unreal ignores case and returns whichever spelling it loaded first.
    known = {str(name).casefold() for name in names}
    return sorted(name for name in required if name.casefold() not in known)


def mesh_errors(mesh):
    # Halls.cpp overrides only slot 0, even when a prop changes mesh.
    slots = mesh.get_editor_property('static_materials')
    if len(slots) != 1:
        names = [str(slot.material_slot_name) for slot in slots]
        yield (f'needs only material slot 0, found {len(slots)} {names}. '
               'Assign all faces to slot 0 in Blender, remove extra slots, re-export and reimport')
    # M_DeepCard uses uniform paint and glow, without the packed UVs.
    if mesh.get_path_name() != '/Game/Deep/DeepCard.DeepCard':
        count = mesh.get_num_tex_coords(0)
        if count < 4:
            yield (f'needs UV0–3 on LOD 0, found {count} channels. Restore Finish, Glow, Ember and Order '
                   'in deepset/studio.py, re-export and reimport')
    yield from traced(mesh)


def traced(mesh):
    # Lumen traces hardware rays, so such a mesh would cast no bounced light.
    if not mesh.get_editor_property('support_ray_tracing'):
        yield 'is missing from ray-traced Lumen. Turn on Support Ray Tracing and reimport'


def inputs(material, node):
    # A node may feed several inputs. UE 5.9 returns these three lists in pin order.
    lib = ue.MaterialEditingLibrary
    names = lib.get_material_expression_input_names(node)
    sources = lib.get_inputs_for_material_expression(material, node)
    pins = lib.get_input_node_output_names_for_material_expression(node)
    return dict(zip(names, zip(sources, pins)))


def calls(node, name):
    if not isinstance(node, ue.MaterialExpressionMaterialFunctionCall):
        return False
    function = node.get_editor_property('material_function')
    return function is not None and function.get_path_name() == f'/Game/Functions/{name}.{name}'


def uv(node, index):
    return (isinstance(node, ue.MaterialExpressionTextureCoordinate)
            and node.get_editor_property('coordinate_index') == index)


def uv_channel(material, node, index, channel):
    if not isinstance(node, ue.MaterialExpressionComponentMask):
        return False
    channels = ''.join(channel for channel in 'rgba' if node.get_editor_property(channel))
    sources = ue.MaterialEditingLibrary.get_inputs_for_material_expression(material, node)
    return channels == channel and len(sources) == 1 and uv(sources[0], index)


def packed_rest(material, node):
    if material.get_path_name() in ('/Game/M_Deep.M_Deep', '/Game/M_DeepWorks.M_DeepWorks'):
        # The prop may rotate or drop into place. Its grain is local.
        space = ue.MaterialPositionTransformSource
        if (not isinstance(node, ue.MaterialExpressionTransformPosition)
                or node.get_editor_property('transform_source_type') != space.TRANSFORMPOSSOURCE_WORLD
                or node.get_editor_property('transform_type') != space.TRANSFORMPOSSOURCE_LOCAL):
            return False
        sources = ue.MaterialEditingLibrary.get_inputs_for_material_expression(material, node)
        return len(sources) == 1 and isinstance(sources[0], ue.MaterialExpressionWorldPosition)
    # Animated Company and Hide meshes carry their rest position in UV2 and UV3.x.
    if not isinstance(node, ue.MaterialExpressionAppendVector):
        return False
    pair = inputs(material, node)
    return (uv(pair.get('A', (None, ''))[0], 2)
            and uv_channel(material, pair.get('B', (None, ''))[0], 3, 'r'))


def primitive(node, name, index):
    return (str(node.get_editor_property('parameter_name')).casefold() == name.casefold()
            and node.get_editor_property('use_custom_primitive_data')
            and node.get_editor_property('primitive_data_index') == index)


def dye_errors(material, dye):
    # Check the connected parameters, not a spare Hair or Cloth elsewhere in the graph.
    pending, seen, vectors = [dye], set(), []
    while pending:
        node = pending.pop()
        if not node or node in seen:
            continue
        seen.add(node)
        if isinstance(node, ue.MaterialExpressionVectorParameter):
            vectors.append(node)
        else:
            pending.extend(ue.MaterialEditingLibrary.get_inputs_for_material_expression(material, node))
    for name, index in (('Hair', 0), ('Cloth', 4)):
        if not any(primitive(node, name, index) for node in vectors):
            yield f'needs {name} from Custom Primitive Data at index {index} feeding Dye. Repair material.py and rebuild Materials'


def finish_errors(material):
    path = material.get_path_name()
    # Light comes through the fins of the Leviathan.
    fins = path == '/Game/M_Hide.M_Hide'
    model = ue.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE if fins else ue.MaterialShadingModel.MSM_DEFAULT_LIT
    if material.get_editor_property('shading_model') != model:
        yield f"needs {'Two Sided Foliage' if fins else 'Default Lit'} shading. Restore the surface model and rebuild Materials"
    deep = path == '/Game/M_Deep.M_Deep'
    if material.get_editor_property('tangent_space_normal') == deep:
        space = 'world' if deep else 'tangent'
        yield f'needs {space}-space normals. Restore tangent_space_normal and rebuild Materials'

    lib = ue.MaterialEditingLibrary
    outputs = {}
    for prop, name in CHANNELS.items():
        key = getattr(ue.MaterialProperty, 'MP_' + prop)
        outputs[name] = (lib.get_material_property_input_node(material, key),
                         lib.get_material_property_input_node_output_name(material, key))
    finish = outputs['Metallic'][0]
    if not calls(finish, 'MF_Finish'):
        yield 'needs Metallic from /Game/Functions/MF_Finish. Restore the function call and rebuild Materials'
        return

    # Vision adds growth over the finished color, Hide adds water and Squall adds cloud. Deep applies
    # world-space relief to the shared normal. Follow each path back to the same call.
    if path in COVERED:
        wired = {name: outputs.pop(name) for name in COVERED[path]}
        cover = wired['BaseColor'][0]
        added = inputs(material, cover) if isinstance(cover, ue.MaterialExpressionCustom) else {}
        paint = added.get('Paint', (None, ''))[0]
        wear = inputs(material, paint) if isinstance(paint, ue.MaterialExpressionAppendVector) else {}
        if (wired != {name: (cover, pin) for name, pin in COVERED[path].items()}
                or wear.get('A') != (finish, 'BaseColor') or wear.get('B') != (finish, 'Roughness')):
            yield 'needs MF_Finish BaseColor and Roughness through Paint. Restore vision.py and rebuild Materials'
        if 'Normal' in wired and added.get('Relief') != (finish, 'Normal'):
            yield 'needs the MF_Finish Normal through Relief. Restore vision.py and rebuild Materials'
    if deep:
        vault, pin = outputs.pop('Normal')
        relief = inputs(material, vault) if isinstance(vault, ue.MaterialExpressionCustom) else {}
        flag = relief.get('StoneRelief', (None, ''))[0]
        if (not isinstance(flag, ue.MaterialExpressionScalarParameter) or not primitive(flag, 'StoneRelief', 0)
                or flag.get_editor_property('default_value') != 0.):
            yield 'needs StoneRelief from Custom Primitive Data at index 0, off by default. Repair deep_surface.py and rebuild Materials'
        expected = dict(Tilted='Normal', Gradient='Gradient', Strokes='Strokes', Reach='Reach')
        if pin or any(relief.get(key) != (finish, value) for key, value in expected.items()):
            yield 'needs Normal through vault relief from MF_Finish. Restore deep_surface.py and rebuild Materials'
    for name, wire in outputs.items():
        if wire != (finish, name):
            yield f'needs {name} from the matching output on the same MF_Finish call. Repair the wiring and rebuild Materials'

    wires = inputs(material, finish)
    for name, index in (('Finish', 0), ('Light', 1)):
        if not uv(wires.get(name, (None, ''))[0], index):
            yield f'needs UV{index} for MF_Finish {name}. Restore the channel and rebuild Materials'
    for name in ('Dye', 'Amount'):
        if not wires.get(name, (None, ''))[0]:
            yield f'has no MF_Finish input for {name}. Restore the connection and rebuild Materials'
    if path == '/Game/M_Company.M_Company':
        yield from dye_errors(material, wires.get('Dye', (None, ''))[0])
    decoder = FINISHES[path]
    role = wires.get('Role', (None, ''))[0]
    if not calls(role, decoder) or any(wires.get(name) != (role, name) for name in ('Role', 'Rest')):
        yield f'needs Role and Rest from the same {decoder} call. Restore both connections and rebuild Materials'
    elif decoder == 'MF_PackedRole':
        packed = inputs(material, role)
        if not packed_rest(material, packed.get('Rest', (None, ''))[0]):
            source = 'local position' if deep or path == '/Game/M_DeepWorks.M_DeepWorks' else 'UV2 and UV3.x'
            yield f'needs {source} for MF_PackedRole Rest. Restore the coordinates and rebuild Materials'
        for name, index in (('Code', 3), ('Repeat', 1)):
            if not uv_channel(material, packed.get(name, (None, ''))[0], index, 'g'):
                yield f'needs UV{index}.y for MF_PackedRole {name}. Restore the channel and rebuild Materials'


def wind_errors(material):
    # A scalar exposed elsewhere in the graph cannot provide velocity.
    # Follow displacement back through Vision's local-to-world transform.
    lib = ue.MaterialEditingLibrary
    wind = lib.get_material_property_input_node(material, ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    if isinstance(wind, ue.MaterialExpressionTransform):
        sources = lib.get_inputs_for_material_expression(material, wind)
        wind = sources[0] if sources else None
    if not isinstance(wind, ue.MaterialExpressionCustom):
        yield 'needs the rooted wind expression on World Position Offset'
        return
    switch = inputs(material, wind).get('Seconds', (None, ''))[0]
    if not isinstance(switch, ue.MaterialExpressionPreviousFrameSwitch):
        yield 'needs Previous Frame Switch on wind time. Rebuild Materials'
        return
    pins = inputs(material, switch)
    for pin, expected in [('Current Frame', 'BreezeSeconds'), ('Previous Frame', 'PreviousBreezeSeconds')]:
        source = pins.get(pin, (None, ''))[0]
        if (not isinstance(source, ue.MaterialExpressionScalarParameter)
                or str(source.get_editor_property('parameter_name')) != expected):
            yield f'needs {expected} on {pin} for wind velocity. Rebuild Materials'


def material_errors(material):
    path = material.get_path_name()
    if path in FINISHES:
        yield from finish_errors(material)
    if path in ('/Game/M_Verge.M_Verge', '/Game/M_Vision.M_Vision'):
        yield from wind_errors(material)
    if path in USAGES:
        yield from usage_errors(material)
    if path not in PARAMETERS:
        return
    scalars, vectors = PARAMETERS[path]
    library = ue.MaterialEditingLibrary
    missing = []
    for kind, required, names in (
            ('scalar', scalars, library.get_scalar_parameter_names(material)),
            ('vector', vectors, library.get_vector_parameter_names(material))):
        missing.extend(f'{kind} {name}' for name in absent(required, names))
    if missing:
        yield f"is missing {', '.join(missing)}. Restore these parameters in deep_surface.py and rebuild Materials"


def texture_errors(texture):
    script, srgb, compression, mips = TEXTURES[texture.get_path_name()]
    fixes = []
    if texture.get_editor_property('srgb') != srgb:
        fixes.append('enable sRGB' if srgb else 'disable sRGB')
    if texture.get_editor_property('compression_settings') != getattr(ue.TextureCompressionSettings, compression):
        fixes.append(f'set compression to {compression}')
    if mips and texture.get_editor_property('mip_gen_settings') != getattr(ue.TextureMipGenSettings, mips):
        fixes.append(f'set mip generation to {mips}')
    if fixes:
        yield f"stores {'color' if srgb else 'linear data'}. In {script}, {', '.join(fixes)} and reimport"


def usage_errors(material):
    missing = [name for name in USAGES[material.get_path_name()]
               if not ue.MaterialEditingLibrary.has_material_usage(material, getattr(ue.MaterialUsage, name))]
    if missing:
        effects = ('/Game/M_Whitecaps.M_Whitecaps', '/Game/M_Flame.M_Flame', '/Game/M_Smoke.M_Smoke', '/Game/M_Hide.M_Hide', '/Game/M_Squall.M_Squall')
        script = 'vision.py' if material.get_path_name() in effects else 'material.py'
        yield f"needs {' and '.join(missing)}. Restore it in {script} and rebuild Materials"


def particle_errors(mesh):
    # The trail and shoulder cards use the live instance of M_Flame, and dust that of M_Smoke.
    # SM_Cinder0 is a painted spark.
    name = mesh.get_path_name().rsplit('.', 1)[-1]
    fire = name in ('SM_Cinder1', 'SM_Cinder2', 'SM_Plume0', 'SM_Plume1')
    paint = 'M_Flame' if fire else 'M_Smoke' if name in ('SM_Dust', 'SM_Vent0') else 'M_Meadow'
    if name == 'SM_Whitecaps0':
        paint = 'M_Whitecaps'
    if name == 'SM_Vent1':
        paint = 'M_Haze'
    if name in ('SM_Drift4', 'SM_Drift5', 'SM_Drift6', 'SM_Drift7', 'SM_Drift8', 'SM_Shore0', 'SM_Shore1', 'SM_GaleRain0'):
        paint = 'M_Flurry'
    slots = [slot.material_interface for slot in mesh.get_editor_property('static_materials')]
    names = [slot.get_path_name() if slot else 'nothing' for slot in slots]
    if names != [f'/Game/{paint}.{paint}']:
        yield f'must use only {paint}, found {names}. Restore it in BuildImpacts.cpp and rebuild Materials'
    # Shards, earth clods and the two Reach blocks are solid. Exclude dust and light cards.
    if name.startswith(('SM_Crystal', 'SM_Clod')) or name in ('SM_Drift7', 'SM_Drift8'):
        problem = ue.FinishSurvey.check_fragment(mesh)
        if problem:
            yield f'{problem}. Restore the fragment finish in BuildImpacts.cpp and rebuild Materials'


def system_errors(system):
    # A disabled emitter is a valid choice while another one still draws.
    if not any('bIsEnabled=True' in handle.export_text() for handle in system.get_editor_property('emitter_handles')):
        yield 'has no enabled emitter. Restore it in BuildImpacts.cpp and rebuild Materials'


def socket_errors(body, bones, sockets):
    # GetSocketTransform resolves a matching socket ahead of the bone, including mesh overrides.
    for socket in sockets:
        if socket.name.casefold() in bones:
            yield (f'{body}/{socket.name} expected a bone, observed a socket on {socket.bone_name}. '
                   'Rename the socket and reimport')


def hero_errors(body, bones, sockets):
    # Measure the mesh before ResetPose can hide an import error by rescaling it.
    marks = landmarks.HEROES[body]
    observed = {}
    for name in marks:
        bone = bones.get(name.casefold())
        if bone:
            at = bone.component_transform.translation
            observed[name] = landmarks.hero_point(at.x, at.y, at.z)
    try:
        landmarks.compare(body, 'reference pose', marks, observed)
    except ValueError as problem:
        yield f'{problem}. Check Blender units and FBX axes, re-export and reimport'
    yield from socket_errors(body, bones, (s for s in sockets if s.name.casefold() != 'helmet'))
    # Mesh overrides take precedence over skeleton sockets. Headgear and the
    # scene's hand target both need the Head frame, even when hair hides the hat.
    if 'helmet' in bones:
        yield f'{body}/Helmet expected a socket, observed a bone with the same name. Rename the bone and reimport'
    helmets = [socket for socket in sockets if socket.name.casefold() == 'helmet']
    if len(helmets) != 1:
        yield f'{body}/Helmet expected one skeleton socket on Head, observed {len(helmets)}. Reimport the hero'
        return
    socket = helmets[0]
    if not socket.is_on_skeleton or socket.bone_name.casefold() != 'head' or not socket.force_always_animated:
        owner = 'skeleton' if socket.is_on_skeleton else 'mesh'
        yield (f'{body}/Helmet expected an always animated skeleton socket on Head, observed {owner} on '
               f'{socket.bone_name} with always animated {socket.force_always_animated}. Reimport the hero')
    for name, value, axes, expected, tolerance in (
            ('location in cm', socket.relative_location, 'xyz', (0, 0, 0), landmarks.TOLERANCE),
            ('rotation in degrees', socket.relative_rotation, ('pitch', 'yaw', 'roll'), (0, 0, 0), .01),
            ('scale', socket.relative_scale, 'xyz', (1, 1, 1), .001)):
        observed = tuple(getattr(value, axis) for axis in axes)
        if not math.dist(observed, expected) <= tolerance:
            yield f'{body}/Helmet {name} expected {expected}, observed {observed}. Reimport the hero'


def mesh_bones(editor, mesh):
    # Read the mesh, as the game does. Its skeleton asset can keep a bone that the mesh has lost.
    return {str(bone.name).casefold(): bone for bone in editor.list_bones(mesh)}


def head_errors(head, body):
    """Compare the imported bind with the exact Simple mesh driving this head in play."""
    path = f'{MESHES}/SKM_{body}_Simple'
    suit = ue.load_asset(path)
    if not isinstance(suit, ue.SkeletalMesh):
        yield f'cannot check the missing mesh {path}'
        return

    def components(value, axes='xyz'):
        return tuple(getattr(value, axis) for axis in axes)

    editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
    # Headwear hides Locks and Pins. The brows, lashes and beard use
    # the same hair material but must remain independently visible.
    slots = {str(s.material_slot_name): s.material_interface for s in head.get_editor_property('materials')}
    if not slots.get('Features') or slots['Features'] != slots.get('Locks'):
        yield f'{body} facial hair must share the Locks material in a separate Features slot'
    for lod in editor.list_lo_ds(head):
        parts = {str(s.material_slot_name) for s in editor.list_sections(head, lod.index) if s.num_triangles}
        missing = {'Portrait', 'Locks', 'Features', 'Iris'} - parts
        if missing:
            yield f'{body} LOD {lod.index} missing head sections {sorted(missing)}'
    leader, follower = mesh_bones(editor, suit), mesh_bones(editor, head)
    for mesh, bones, label in ((suit, leader, body), (head, follower, body + ' fitted head')):
        skeleton = mesh.get_editor_property('skeleton')
        observed = skeleton.get_path_name() if skeleton else None
        if observed != MANNEQUIN:
            yield f'{label} expected {MANNEQUIN}, observed {observed}. Restore the shared skeleton and reimport'
        yield from socket_errors(label, bones, editor.list_sockets(mesh))
        for name, bone in bones.items():
            scale = components(bone.local_transform.scale3d)
            if not all(abs(s - 1) < .001 for s in scale):
                yield f'{label}/{name} expected unit scale, observed {scale}. Check the FBX units and reimport'
                break
    if len(leader) != 89 or leader.keys() != follower.keys():
        missing = sorted(leader.keys() - follower.keys())
        extra = sorted(follower.keys() - leader.keys())
        yield (f'{body} expected 89 matching joints, observed {len(leader)} on the body and {len(follower)} '
               f'on the head, missing {missing}, extra {extra}. Refit and reimport the head')
        return

    # Keep the original FBX bind tolerances. Report the first shifted joint before its children.
    for name, bone in leader.items():
        other = follower[name]
        if bone.parent_name.casefold() != other.parent_name.casefold():
            yield (f'{body}/{name} expected parent {bone.parent_name}, observed {other.parent_name}. '
                   'Refit and reimport the head')
            return
        a, b = bone.component_transform, other.component_transform
        p, q = components(a.translation), components(b.translation)
        if not math.dist(p, q) < .05:
            yield f'{body}/{name} expected {p} cm in component space, observed {q} cm. Check FBX axes and reimport'
            return
        r, s = components(a.rotation, 'xyzw'), components(b.rotation, 'xyzw')
        # Compare orientation independently of rounding in the two unit quaternions.
        lengths = math.hypot(*r), math.hypot(*s)
        alignment = abs(sum(x * y for x, y in zip(r, s)))
        if not all(abs(n - 1) < .001 for n in lengths) or alignment <= .999999 * math.prod(lengths):
            yield f'{body}/{name} expected rotation {r}, observed {s}. Check FBX axes and reimport'
            return


def bone_errors(mesh, required):
    editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
    bones = mesh_bones(editor, mesh)
    path = mesh.get_path_name()
    if path in HEROES:
        yield from hero_errors(path.rsplit('.', 1)[1], bones, editor.list_sockets(mesh))
    missing = absent(required, bones)
    if missing:
        yield f"is missing the bones {', '.join(missing)}. Restore them in its Blender rig, re-export and reimport"
    for name, parent in required.items():
        if parent and name not in missing:
            carrier = str(bones[name.casefold()].parent_name)
            if carrier.casefold() != parent.casefold():
                yield f'hangs {name} from {carrier} instead of {parent}. Repair its Blender rig, re-export and reimport'
    scaled = [str(bone.name) for bone in bones.values() if not all(
        abs(getattr(bone.local_transform.scale3d, axis) - 1) < .001 for axis in 'xyz')]
    if scaled:
        yield f"scales the bones {', '.join(scaled[:3])}. Apply the scale in Blender, re-export and reimport"
    ahead = bones.get('forward')
    if 'Forward' in required and ahead:
        at = ahead.component_transform.translation
        if max(abs(at.x + 100), abs(at.y), abs(at.z)) > 1:
            yield (f'faces the wrong way, with Forward at {at.x:.0f}, {at.y:.0f}, {at.z:.0f} cm. '
                   'Point it one meter ahead in Blender, re-export and reimport')


def figure_errors(mesh):
    path = mesh.get_path_name()
    hero = path in HEROES
    yield from bone_errors(mesh, HERO_BONES if hero else PERSON_BONES if path in PEOPLE else FIGURE_BONES)
    slots = [str(slot.material_slot_name) for slot in mesh.get_editor_property('materials')]
    # Physique.h hides section 1 under gloves.
    if hero and (len(slots) != 2 or not slots[1].casefold().startswith('hands')):
        yield f'needs its clothes in slot 0 and bare hands in slot 1, found {slots}. Repair the Blender materials'
    if not slots:
        yield 'has no material slot, so nothing can be painted. Assign one in Blender and reimport'
    # The Captain shares Rowan's head. These people still mix finishes with legacy paint.
    legacy = hero or path in PEOPLE or path.startswith('/Game/Figures/Merc')
    problem = ue.FinishSurvey.check_figure(mesh, legacy)
    if problem:
        yield f'{problem}. Repair the finish and vertex channels in Blender, re-export and reimport'
    yield from traced(mesh)


def figure_warnings(mesh):
    # The game paints every slot, so a spare one costs a draw and loses nothing.
    count = len(mesh.get_editor_property('materials'))
    if mesh.get_path_name() not in HEROES and count > 1:
        yield f'has {count} material slots where one is enough. Review its Blender materials'


def mannequin_bones(fixes):
    # SK_Mannequin also includes joints absent from the two Simple meshes.
    # Check the bones actually driven in play, including the hands and IK targets.
    editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
    required = set()
    for body in ('Quinn', 'Manny'):
        path = f'{MESHES}/SKM_{body}_Simple'
        mesh = ue.load_asset(path)
        if not isinstance(mesh, ue.SkeletalMesh):
            fixes.append(f'cannot check the missing mesh {path}')
            continue
        skeleton = mesh.get_editor_property('skeleton')
        if not skeleton or skeleton.get_path_name() != MANNEQUIN:
            fixes.append(f'{path} must use {MANNEQUIN}')
        bones = {str(bone.name) for bone in editor.list_bones(mesh)}
        if len(bones) != 89:
            fixes.append(f'{path} has {len(bones)} bones instead of 89')
        required.update(bones)
    return required


def clip_errors(clip):
    name = clip.get_name()
    action = MOTIONS.get(name)
    if not action:
        yield f'is not a shared hero or quadruped clip. Expected one of {sorted(MOTIONS)}'
        return
    library = ue.AnimationLibrary
    skeleton = clip.get_editor_property('skeleton')
    fixes = []
    if action == 'Strike':
        rig = name.removesuffix('Strike')
        wanted = f'/Game/Figures/{rig}_Skeleton.{rig}_Skeleton'
        length, bones = 30, CHARGE_BONES
    else:
        wanted = MANNEQUIN
        length, bones = CLIPS[action], mannequin_bones(fixes)
        if clip.get_editor_property('additive_anim_type') != ue.AdditiveAnimationType.AAT_NONE:
            fixes.append('needs a full, non-additive pose')
    if not skeleton or skeleton.get_path_name() != wanted:
        fixes.append(f"uses the skeleton {skeleton.get_path_name() if skeleton else 'nothing'} instead of {wanted}")
    frames, seconds = library.get_num_frames(clip), library.get_sequence_length(clip)
    markers = library.get_animation_sync_markers(clip)
    timed = math.isfinite(seconds) and abs(seconds - frames / 30) <= .001
    # Quinn and the relaxed sample cover two and four complete strides.
    if action == 'Walk':
        feet = [m for m in markers if str(m.marker_name).upper() in ('L', 'R')]
        sides = ''.join(str(m.marker_name).upper() for m in feet)
        strides = {length: 2, 123: 4}.get(frames)
        if (not strides or not timed or sides not in ('LR' * strides, 'RL' * strides)
                or not all(0 <= m.time <= seconds for m in feet)
                or not all(a.time < b.time for a, b in zip(feet, feet[1:]))):
            fixes.append('needs alternating L/R markers at distinct increasing times for every stride at 30 Hz')
        if frames == 123:
            curves = library.get_animation_curve_names(clip, ue.RawCurveTrackTypes.RCT_FLOAT)
            missing = absent(('contact_l', 'contact_r', 'movedata_speed', 'enable_warping', 'phase'), curves)
            if missing:
                fixes.append(f"lost sample curves {', '.join(missing)}")
    elif action == 'Idle':
        if frames not in (length, 300) or not timed:
            fixes.append('needs the Manny or relaxed idle at 30 Hz')
    elif frames != length or not timed:
        fixes.append(f'lasts {frames} frames and {seconds:.3f} s instead of {length} frames at 30 Hz')
    if action not in ('Guard', 'Idle'):
        cue = 'LeadHeel' if action == 'Walk' else 'Contact'
        times = [m.time for m in markers if str(m.marker_name).casefold() == cue.casefold()]
        if len(times) != 1 or not (0 <= times[0] < seconds) or (action != 'Walk' and times[0] == 0):
            fixes.append(f'needs one valid {cue} sync marker')
        elif action == 'Walk':
            left = [m.time for m in markers if str(m.marker_name).upper() == 'L']
            if left and not abs(times[0] - min(left)) <= .001:
                fixes.append('needs LeadHeel at the first L marker')
        elif action == 'Strike' and abs(times[0] - 12 / 30) > .001:
            fixes.append('needs Contact at the strike apex on frame 12')
        elif action != 'Strike':
            contact = 36 if action == 'Thrust' else 34
            if abs(times[0] - contact / 30) > .001:
                fixes.append(f'needs Contact on frame {contact}')
    if library.is_root_motion_enabled(clip):
        fixes.append('moves its root, which would add to the route')
    missing = absent(bones, library.get_animation_track_names(clip))
    if missing:
        fixes.append(f"has no track for {', '.join(missing)}")
    if fixes:
        yield f"{', '.join(fixes)}. Repair bake_motion.py and rebuild Motion"


def scene_errors(world):
    """Quest builds its scenes at runtime. These hold for a level that someone authors."""
    actors = ue.GameplayStatics.get_all_actors_of_class
    for light in actors(world, ue.Light):
        # r.AllowStaticLighting is off, so nothing would ever bake this light.
        if light.light_component.get_editor_property('mobility') == ue.ComponentMobility.STATIC:
            yield f'has a static light, {light.get_actor_label()}, that draws nothing. Make it movable'
    for volume in actors(world, ue.PostProcessVolume):
        settings = volume.get_editor_property('settings')
        if (settings.get_editor_property('override_dynamic_global_illumination_method')
                and settings.get_editor_property('dynamic_global_illumination_method')
                != ue.DynamicGlobalIlluminationMethod.LUMEN):
            yield f'turns Lumen off in {volume.get_actor_label()}. Use Lumen or clear the override'


def settle(rule, asset, errors, warnings=()):
    """Give each asset one result, with everything that needs a repair."""
    # The message log turns the package name into a link.
    path = asset.get_path_name().rsplit('.', 1)[0]
    for warning in warnings:
        rule.asset_warning(asset, f'{path} {warning}')
    errors = list(errors)
    if errors:
        rule.asset_fails(asset, f"{path} {'. It also '.join(errors)}")
        return ue.DataValidationResult.INVALID
    rule.asset_passes(asset)
    return ue.DataValidationResult.VALID


@ue.uclass()
class QuestSceneryValidator(ue.EditorValidatorBase):
    @ue.ufunction(override=True)
    def can_validate_asset(self, asset):
        path = asset.get_path_name()
        return ((isinstance(asset, ue.StaticMesh) and folder(asset) == '/Game/Deep')
                or (isinstance(asset, ue.Material) and (path in PARAMETERS or path in FINISHES))
                or (isinstance(asset, (ue.Texture2D, ue.Texture2DArray)) and path in TEXTURES))

    @ue.ufunction(override=True)
    def validate_loaded_asset(self, asset):
        check = (mesh_errors if isinstance(asset, ue.StaticMesh)
                 else material_errors if isinstance(asset, ue.Material) else texture_errors)
        return settle(self, asset, check(asset))


@ue.uclass()
class QuestEffectValidator(ue.EditorValidatorBase):
    @ue.ufunction(override=True)
    def can_validate_asset(self, asset):
        path = asset.get_path_name()
        return ((isinstance(asset, ue.Material) and path in USAGES and path not in FINISHES)
                or (isinstance(asset, (ue.StaticMesh, ue.NiagaraSystem)) and folder(asset) == '/Game/Impacts'))

    @ue.ufunction(override=True)
    def validate_loaded_asset(self, asset):
        check = (usage_errors if isinstance(asset, ue.Material)
                 else particle_errors if isinstance(asset, ue.StaticMesh) else system_errors)
        return settle(self, asset, check(asset))


@ue.uclass()
class QuestFigureValidator(ue.EditorValidatorBase):
    @ue.ufunction(override=True)
    def can_validate_asset(self, asset):
        return isinstance(asset, ue.SkeletalMesh) and (
            folder(asset) in ('/Game/Figures', '/Game/Legends') or asset.get_path_name().rsplit('.', 1)[0] in landmarks.HEADS)

    @ue.ufunction(override=True)
    def validate_loaded_asset(self, asset):
        body = landmarks.HEADS.get(asset.get_path_name().rsplit('.', 1)[0])
        if body:
            return settle(self, asset, head_errors(asset, body))
        return settle(self, asset, figure_errors(asset), figure_warnings(asset))


@ue.uclass()
class QuestMotionValidator(ue.EditorValidatorBase):
    @ue.ufunction(override=True)
    def can_validate_asset(self, asset):
        return isinstance(asset, ue.AnimSequence) and folder(asset) == '/Game/Motion'

    @ue.ufunction(override=True)
    def validate_loaded_asset(self, asset):
        return settle(self, asset, clip_errors(asset))


@ue.uclass()
class QuestSceneValidator(ue.EditorValidatorBase):
    @ue.ufunction(override=True)
    def can_validate_asset(self, asset):
        return isinstance(asset, ue.World) and asset.get_path_name().startswith('/Game/')

    @ue.ufunction(override=True)
    def validate_loaded_asset(self, asset):
        return settle(self, asset, scene_errors(asset))


# To disable a rule, remove it here and from RULES in check_assets.py.
RULES = (QuestSceneryValidator, QuestEffectValidator, QuestFigureValidator, QuestMotionValidator, QuestSceneValidator)
registered = []


def register(subsystem):
    # Unreal can already report a reference to a missing package, but leaves it off.
    ue.SystemLibrary.execute_console_command(None, 'AssetReferencingPolicy.CheckForMissingHardRefs 1')
    for rule in RULES:
        registered.append(rule())
        subsystem.add_validator(registered[-1])


def packages(root):
    content = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_content_dir()))
    names = ('/Game/' + file.relative_to(content).with_suffix('').as_posix()
             for file in content.rglob('*') if file.suffix in ('.uasset', '.umap'))
    return sorted(name for name in names if name.startswith(root + '/'))


def validate(names, root='/Game', *, batch=1, detailed=True):
    """Validate these packages. A full audit also names each asset's validators."""
    if not registered:
        raise RuntimeError("Quest's asset rules are not registered. Check init_unreal.py in the log")
    subsystem = ue.get_editor_subsystem(ue.EditorValidatorSubsystem)
    settings = ue.ValidateAssetsSettings()
    for key, value in dict(collect_per_asset_details=True, show_if_no_failures=False,
                           # Every checked model would stay in memory, and several editors import at once.
                           unload_assets_loaded_for_validation=True,
                           validation_usecase=ue.DataValidationUsecase.SCRIPT).items():
        settings.set_editor_property(key, value)
    registry = ue.AssetRegistryHelpers.get_asset_registry()
    # An importer saves and unloads packages after the first scan. Unreal forgets those until it looks again,
    # and would then leave out /Game/Maps unless it ignores its own filters.
    registry.search_all_assets(True)
    registry.scan_paths_synchronous([root], force_rescan=True, ignore_deny_list_scan_filters=True)
    # Start from the files, so that one Unreal skips or cannot read still counts as a failure.
    report = {name: dict(valid=False, errors=[], warnings=[], validators=[]) for name in names}
    results = {name: [] for name in names}
    groups = defaultdict(list)
    for data in registry.get_assets_by_path(root, recursive=True):
        if str(data.package_name) not in report:
            continue
        # A skeleton and its mesh share a folder but have different validators.
        group = (data.asset_class_path.asset_name, data.package_path) if detailed and batch > 1 else None
        groups[group].append(data)
    requests = deque(group[i:i + batch] for group in groups.values() for i in range(0, len(group), batch))
    while requests:
        request = requests.popleft()
        try:
            _, outcome = subsystem.validate_assets_with_settings(request, settings)
        except RuntimeError as error:
            if len(request) > 1:
                # Isolate an unreadable asset without losing the other results.
                # A batch failure must still stop the build if retries all pass.
                individual = validate(names, root)
                if all(entry['valid'] for entry in individual.values()):
                    raise
                return individual
            name = str(request[0].package_name)
            report[name]['errors'].append(str(error))
            results[name].append(None)
            continue
        details = dict(outcome.get_editor_property('assets_details').items())
        validators = set()
        if detailed:
            # Unreal counts each validator once per asset it actually checked.
            # Only unanimous counts identify the rules for every member. For
            # mixed requests keep all findings and ask again one at a time.
            counts = [(str(path.asset_name), count.get_editor_property('assets_validated'))
                      for path, count in outcome.get_editor_property('validator_statistics').items()]
            if len(request) > 1 and (
                    outcome.get_editor_property('num_external_objects')
                    or len(details) != len(request)
                    or any(n not in (0, len(request)) for _, n in counts)):
                requests.extend([data] for data in request)
            else:
                validators = {name for name, n in counts if n}
        for data in request:
            name = str(data.package_name)
            entry = report[name]
            item = details.get(f'{name}.{data.asset_name}')
            if item is None:
                results[name].append(None)
                continue
            results[name].append(item.get_editor_property('result'))
            for kind in ('errors', 'warnings'):
                # A single-asset retry can repeat the original diagnostic.
                lines = [str(line) for line in item.get_editor_property('validation_' + kind)]
                entry[kind] += [line for line in lines if line not in entry[kind]]
            if validators:
                entry['validators'] = sorted(validators.union(entry['validators']))
    for name, entry in report.items():
        entry['valid'] = bool(results[name]) and all(r == ue.DataValidationResult.VALID for r in results[name])
    return report


def require(root='/Game', models=None, *, batch=24):
    """Stop an import before the build can install what it made.

    Each editor validates the models it claimed before the build combines the projects.
    """
    start = time.monotonic()
    names = packages(root)
    if root == '/Game/Motion':
        required = {f'{root}/{name}' for name in MOTIONS}
        rules = dict.fromkeys(names, 'QuestMotionValidator')
    else:
        required = {name for name in landmarks.HEADS if name.rsplit('/', 1)[0] == root}
        rules = dict.fromkeys(required, 'QuestFigureValidator')
    lost = sorted(required - set(names))
    if lost:
        raise RuntimeError(f"No package for {', '.join(lost)}")
    if models is not None:
        made = {name: name.rsplit('/', 1)[1].removesuffix('_Skeleton') for name in names}
        lost = sorted(set(models) - set(made.values()))
        if lost:
            raise RuntimeError(f"No package for {', '.join(lost)}")
        names = [name for name in names if made[name] in models
                 or not name.startswith(('/Game/Deep/', '/Game/Figures/', '/Game/Legends/'))]
    if not names:
        raise RuntimeError(f'Nothing to validate in {root}')
    report = validate(names, root, batch=batch, detailed=bool(rules))
    faults = [' '.join(entry['errors']) or f'{name} returned no result'
              for name, entry in report.items() if not entry['valid']]
    faults.extend(f'{rule} did not check {name}' for name, rule in rules.items()
                  if report[name]['valid'] and rule not in report[name]['validators'])
    if faults:
        raise RuntimeError(f'{len(faults)} of {len(report)} imported assets failed validation\n' + '\n'.join(faults))
    ue.log(f'Quest validated {len(report)} imported assets in {time.monotonic() - start:.1f} s')
