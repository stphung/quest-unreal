"""Render the unmodified Rowan rig from Meadow.blend, without saving the scene.

    python3 -B Unreal/Tools/rowan_study.py --output Unreal/Saved/RowanStudy --film

The left bust is shaved on a disposable mesh copy. The right bust shows the
vertex paint. This studio study checks deformation before the Unreal fitting.
"""
import argparse
import math
import sys
from array import array
from pathlib import Path

try:
    import bpy
except ModuleNotFoundError:
    # Started outside Blender, so start it with the finished sculpt.
    import host
    sys.exit(host.blender(__file__, *sys.argv[1:], scene=Path(__file__).resolve().parents[1]
                          / "Saved/SourceBuild/Art/Sculpt/Meadow.blend"))
import bmesh
from mathutils import Matrix, Vector


if not bpy.app.background:
    raise RuntimeError("Use a separate background process for this unsaved scene.")
parser = argparse.ArgumentParser()
parser.add_argument("--output", type=Path, required=True)
parser.add_argument("--film", action="store_true")
args = parser.parse_args(sys.argv[sys.argv.index("--")+1:])
directory = args.output.resolve()
directory.mkdir(parents=True, exist_ok=True)
scene = bpy.context.scene
for obj in scene.objects:
    obj.hide_render = True

paint = bpy.data.objects["Rowan"]
artist = paint.parent
paint.hide_render = False
clay = paint.copy()
clay.data = paint.data.copy()
clay.name = "Rowan · clay"
cast = artist.copy()
cast.name = "Rowan · clay rig"
cast.data = artist.data.copy()
scene.collection.objects.link(cast)
scene.collection.objects.link(clay)
clay.modifiers["Deform"].object = cast
clay.parent = cast


def bust(obj, *, shave=False):
    data = obj.data
    hair = [a.value for a in data.attributes["hair_region"].data]
    part = [a.value for a in data.attributes["part_index"].data]
    bm = bmesh.new()
    bm.from_mesh(data)
    hidden = [v for v in bm.verts if (shave and hair[v.index]) or part[v.index] not in (0,5,6)]
    bmesh.ops.delete(bm, geom=hidden, context='VERTS')
    bm.to_mesh(data)
    bm.free()
    if shave:
        tint = array('f', (.303,.426,.507,1.))*len(data.vertices)
        data.color_attributes.active_color.data.foreach_set('color',tint)
    data.update()


bust(clay,shave=True)
bust(paint)
cam = bpy.data.objects.new("Turntable",bpy.data.cameras.new("Turntable"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type = 'ORTHO'
cam.data.clip_end = 2000.
cam.location = (0.,-260.,210.)
cam.rotation_euler = (math.pi/2, 0., 0.)
scene.render.engine = 'BLENDER_WORKBENCH'
scene.render.resolution_percentage = 100
scene.render.fps = 30
scene.render.image_settings.file_format = 'JPEG'
scene.render.image_settings.quality = 97
scene.render.image_settings.color_mode = 'RGB'
scene.display.render_aa = '16'
shade = scene.display.shading
shade.light = 'STUDIO'
shade.studio_light = 'paint.sl'
shade.color_type = 'VERTEX'
shade.background_type = 'WORLD'
shade.show_object_outline = False
shade.show_shadows = False
shade.show_cavity = True
shade.cavity_type = 'BOTH'
shade.curvature_ridge_factor = .26
shade.curvature_valley_factor = .53
shade.show_specular_highlight = False
scene.world.color = (.012,.026,.041)
scene.view_settings.view_transform = 'Standard'


def orient(rig, offset, degrees):
    rotation = Matrix.Rotation(-math.radians(degrees), 4, 'Z')
    rig.matrix_world = Matrix.Translation((offset,0.,0.)) @ rotation @ Matrix.Translation((-14.,0.,0.))


def still(name):
    scene.render.filepath = str(directory/(name+'.jpg'))
    bpy.ops.render.render(write_still=True)


def expression(rig, t):
    # Keep the same translation envelope as the three head controls in UE.
    blink = max(math.exp(-((t-b)/.056)**2) for b in (.66, 2.61, 8.45))
    def move(key, displacement):
        control = rig.pose.bones[key]
        control.location = control.bone.matrix_local.to_3x3().inverted() @ Vector(displacement)
        control.keyframe_insert("location")

    shift = (1.-blink)*math.sin(.2*math.pi*t)
    breath = .5-.5*math.cos(.6*math.pi*t)
    move('Blink',(.16*blink,0,-1.74*blink))
    move('Focus',(0.,.44*shift,-.19*shift))
    move('Jaw',(-.17*breath,0.,-.51*breath))


def paired(degrees):
    orient(cast,-35.5,degrees)
    orient(artist,35.5,degrees)


scene.render.resolution_x = scene.render.resolution_y = 960
cam.data.ortho_scale = 66.
for model, rig, name in ((clay,cast,'Clay'),(paint,artist,'Paint')):
    paint.hide_render = model != paint
    clay.hide_render = model != clay
    for angle, view in ((0.,'Right'),(42.,'ThreeQuarter'),(90.,'Front'),(180.,'Left')):
        orient(rig,0.,angle)
        still(f"Rowan-{name}-{view}")

paint.hide_render = clay.hide_render = False
scene.render.resolution_x = 1600
scene.render.resolution_y = 900
cam.data.ortho_scale = 137.
for angle, view in ((0.,'Profile'),(42.,'ThreeQuarter'),(90.,'Front')):
    paired(angle)
    still(f"Rowan-Pair-{view}")

if args.film:
    # Slower through the facial views, faster over the back of the head.
    scene.frame_start, scene.frame_end = 1, 300
    for frame in range(1,302):
        scene.frame_set(frame)
        t = (frame-1)/scene.render.fps
        angle = .2*math.pi*t
        degrees = 42.+36.*t-16.*(math.sin(angle-.83)+math.sin(.83))
        paired(degrees)
        for rig in (artist,cast):
            rig.rotation_mode = 'XYZ'
            rig.keyframe_insert("location")
            rig.keyframe_insert("rotation_euler")
            expression(rig,t)
    scene.frame_set(1)
    if hasattr(scene.render.image_settings, "media_type"):
        scene.render.image_settings.media_type = 'VIDEO'
    scene.render.image_settings.file_format = 'FFMPEG'
    scene.render.ffmpeg.format = 'MPEG4'
    scene.render.ffmpeg.codec = 'H264'
    scene.render.ffmpeg.constant_rate_factor = 'PERC_LOSSLESS'
    scene.render.use_file_extension = False
    scene.render.filepath = str(directory/'Rowan-Turntable.mp4')
    bpy.ops.render.render(animation=True)
