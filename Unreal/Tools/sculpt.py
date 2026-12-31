"""Build the editable Sunny Fields actors in Blender background mode.

    blender -b --factory-startup --python-exit-code 1 -P Unreal/Tools/sculpt.py -- --heroes-only
    blender -b --factory-startup --python-exit-code 1 -P Unreal/Tools/sculpt.py -- --beasts-only

Either flag replaces only those meshes and rigs in Meadow.blend and exports
only their FBXs. Without a flag all five actors are generated from scratch.
Back up any hand edits to the selected characters first.
"""
import os
import runpy
import sys
from pathlib import Path

import bpy


root = Path(__file__).resolve().parents[1]
output = root / "Art" / "Sculpt"
output.mkdir(exist_ok=True, parents=True)
if not bpy.app.background:
    raise RuntimeError('Run in a separate Blender background process to protect open artwork.')
flags = sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
heroes_only, beasts_only = '--heroes-only' in flags, '--beasts-only' in flags
if heroes_only and beasts_only:
    raise ValueError("Select one group or omit both flags to regenerate the whole scene.")
actors = [('Rowan', 'Rowan', 'Rowan Rig'), ('Aspen', 'Aspen', 'Aspen Rig'),
          ('Field Boar', 'FieldBoar', 'Boar Rig'), ('Grass Hare', 'GrassHare', 'Hare Rig'),
          ('Captain', 'Captain', 'Captain Rig')]
wanted = {actor for _, actor, _ in actors}
if heroes_only:
    wanted = {'Aspen', 'Rowan'}
elif beasts_only:
    wanted = {'FieldBoar', 'GrassHare'}
elif os.environ.get('QUEST_SCULPT_MODE') == 'update':
    wanted = set(os.environ['QUEST_FIGURE'].split(','))
refresh = len(wanted) < len(actors)
if refresh:
    # Load as an untitled scene. Otherwise Blender embeds the random staging path in every FBX.
    bpy.context.preferences.filepaths.use_scripts_auto_execute = False
    bpy.ops.wm.read_homefile(filepath=str(output / 'Meadow.blend'), load_ui=False)
    scene = bpy.context.scene
    for label, actor, skeleton in actors:
        if actor not in wanted:
            continue
        target = bpy.data.collections[label]
        prior = [target.objects[k] for k in (actor, skeleton)]
        if set(target.objects) != set(prior) or any(len(o.users_collection) > 1 for o in prior):
            raise RuntimeError(f"Custom objects in {label}. Preserve these by hand before replacing {actor}.")
        for obj in prior:
            source = obj.data
            finishes = list(source.materials) if obj.type == 'MESH' else []
            owner = bpy.data.meshes if obj.type == 'MESH' else bpy.data.armatures
            bpy.data.objects.remove(obj, do_unlink=True)
            if not source.users:
                owner.remove(source)
            for material in finishes:
                if material and not material.users:
                    bpy.data.materials.remove(material)
else:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    scene.render.resolution_x = 1600
    scene.render.resolution_y = 990
    scene.render.resolution_percentage = 100
    scene.render.engine = 'BLENDER_WORKBENCH'
    shade = scene.display.shading
    shade.light = 'STUDIO'
    shade.studio_light = 'paint.sl'
    shade.color_type = 'VERTEX'
    shade.show_cavity = True
    shade.cavity_type = 'BOTH'
    shade.show_shadows = True
    shade.show_specular_highlight = False
    shade.curvature_ridge_factor = 1.35
    shade.curvature_valley_factor = 1.6
    shade.background_type = 'WORLD'
    scene.world = bpy.data.worlds.new('Meadow sculpt studio')
    scene.world.color = (.035,.046,.067)
    scene.view_settings.view_transform = 'Standard'


def collection(name):
    global group
    if refresh:
        group = bpy.data.collections[name]
    else:
        group = bpy.data.collections.new(name)
        scene.collection.children.link(group)


def mesh(name, verts, faces):
    data = bpy.data.meshes.new(name)
    data.from_pydata(verts, [], faces)
    data.update()
    if data.validate():
        raise ValueError(f"Invalid mesh in {name}")
    data.polygons.foreach_set('use_smooth', [True]*len(data.polygons))
    obj = bpy.data.objects.new(name, data)
    group.objects.link(obj)
    return obj


def active(o):
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active=o


def bind(name,bones,weights,finishes):
    # Both generators produce a single mesh with explicit local regions.
    # Resolve weight ownership before creating the exported armature.
    body, = group.objects
    active(body)
    body.name=name
    data=bpy.data.armatures.new(name+' bones')
    rig=bpy.data.objects.new('Armature',data)
    group.objects.link(rig)
    rig.show_in_front=True
    data.display_type='OCTAHEDRAL'
    active(rig)
    bpy.ops.object.mode_set(mode='EDIT')
    for key,head,tail,parent in bones:
        bone=data.edit_bones.new(key)
        bone.head=head
        bone.tail=tail
        if parent: bone.parent=data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    groups={b[0]:body.vertex_groups.new(name=b[0]) for b in bones}
    for v in body.data.vertices:
        region=body.data.attributes["part_index"].data[v.index].value
        influences=weights(*v.co,region,v.index)
        total=sum(influences.values())
        for bone,weight in influences.items():
            if weight>0: groups[bone].add([v.index],weight/total,'REPLACE')
    mod=body.modifiers.new('Deform','ARMATURE')
    mod.object=rig
    body.parent=rig
    m=body.data
    # Supply the same finish channels as the procedural gear in Unreal.
    if name == 'Aspen':
        from company.physique.surface import SKIN_REPEAT, skin_height
    # A short sleeve follows its upper arm. Nothing here moves the vertices.
    pattern = cloth_pattern(bones) if name in ('Aspen', 'Rowan') else None
    finish_data = m.attributes.get('finish_index')
    rows = []
    for v in m.vertices:
        x,y,z = v.co
        finish = finish_data.data[v.index].value
        rough,metal,glow,spec,wear = finishes[finish]
        if pattern and finish == CLOTH:
            region = m.attributes["part_index"].data[v.index].value
            (x,y,z), width, rough = pattern(v.co, region)
            spec = -width
        elif name == 'Aspen' and spec == -SKIN_REPEAT:
            z = skin_height(z)
        rows.append(((rough,metal),(glow,spec),(y,x),(z,wear)))
    for idx,title in enumerate(['Finish','Light','LocalXY','LocalZ']):
        uv=m.uv_layers.new(name=title)
        values=[]
        for loop in m.loops:
            a,b=rows[loop.vertex_index][idx]
            values.extend([a,1-b])
        uv.data.foreach_set('uv',values)
    active(rig)
    body.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(output/(name+'.fbx')),use_selection=True,
        object_types={'ARMATURE','MESH'},add_leaf_bones=False,bake_anim=False,
        mesh_smooth_type='FACE',apply_unit_scale=True,colors_type='LINEAR',axis_forward='-Y',axis_up='Z')
    return rig,body


def beast_rig(name,is_hare=False):
    neck_z=110 if is_hare else 71
    bones=[
        ('Root',(0,0,0),(0,0,30),None),
        ('Forward',(-100,0,0),(-115,0,0),'Root'),
        ('Body',(40,0,65),(-9,0,66),'Root'),
        ('Spine',(8,0,68),(-44,0,81),'Body'),
        ('Head',(-50,0,neck_z),(-103,0,neck_z-11),'Spine'),
        ('Tail',(62,0,78),(90,0,94),'Body'),
        ('Impact',(-112,0,103) if is_hare else (-134,-37,76),(-123,0,110) if is_hare else (-144,-37,82),'Head')]
    if is_hare:
        bones.append(('Cottontail',(72,0,80),(83,0,82),'Tail'))
    for s,suffix in [(-1,'Near'),(1,'Far')]:
        bones.append(('Ear'+suffix,(-63,16*s,neck_z+18),(-40,28*s,neck_z+(79 if is_hare else 52)),'Head'))
        for k,limb in [(-1,'Front'),(1,'Hind')]:
            segment=limb+suffix
            x=43*k+s*(7 if k==-1 else -11)
            hip=(39*k,22*s,69)
            knee=(x-7*k,22*s,40)
            ankle=(x+9,22*s,19)
            bones.extend([(segment,hip,knee,'Spine' if k<0 else 'Body'),(segment+'Shin',knee,ankle,segment),
                          (segment+'Foot',ankle,(x-9,22*s,4),segment+'Shin')])

    from meadow_beasts import build
    weights, finishes = build(mesh, name, is_hare)
    return bind(name, bones, weights, finishes)


def traveler(name):
    collection(name)
    build = runpy.run_path(str(Path(__file__).with_name(name.lower()+'.py')))['build']
    bones, weights, finishes = build(mesh)
    # Bare forearms and hands are a surface of their own. Meadow.cpp hides it under gloves.
    body, = group.objects
    region = body.data.attributes['part_index'].data
    for title in ('Clothes', 'Hands'):
        body.data.materials.append(bpy.data.materials.new(title))
    body.data.polygons.foreach_set('material_index', [
        int(region[p.vertices[0]].value in (HAND_R, HAND_L)) for p in body.data.polygons])
    rig, _ = bind(name, bones, weights, finishes)
    rig.name = name+' Rig'
    return rig


sys.path.insert(0, str(Path(__file__).resolve().parent))
from figure import CLOTH, HAND_L, HAND_R, cloth_pattern
if 'FieldBoar' in wanted:
    collection('Field Boar')
    boar_rig, boar_body = beast_rig('FieldBoar')
    boar_rig.location.x = 330
    boar_rig.name = 'Boar Rig'
if 'GrassHare' in wanted:
    collection('Grass Hare')
    hare_rig, hare_body = beast_rig('GrassHare', True)
    hare_rig.location.x = 630
    hare_rig.name = 'Hare Rig'
if 'Aspen' in wanted:
    traveler('Aspen').location.x = -300
if 'Rowan' in wanted:
    traveler('Rowan')
if 'Captain' in wanted:
    # Somebody who only plays in scenes. See DeepFound.cpp.
    traveler('Captain').location.x = -600
active(bpy.data.objects['Rowan Rig'])
bpy.ops.wm.save_as_mainfile(filepath=str(output/'Meadow.blend'), compress=True)
