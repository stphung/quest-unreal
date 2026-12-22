"""Capture the Blender modeling viewport in a dedicated preview instance."""
from pathlib import Path
import bpy
import sys
from mathutils import Vector
folder=Path(bpy.data.filepath).parent
def shot():
    bpy.ops.screen.screenshot(filepath=str(folder/'Rig-Viewport.png'))
    if '--quest-preview' in sys.argv:
        bpy.ops.wm.quit_blender()
def setup():
    for area in bpy.context.screen.areas:
        if area.type!='VIEW_3D': continue
        space=area.spaces.active
        space.overlay.show_outline_selected=False
        space.shading.type='SOLID'
        space.shading.color_type='VERTEX'
        space.shading.studio_light='paint.sl'
        space.shading.show_cavity=True
        space.shading.cavity_type='BOTH'
        space.shading.show_specular_highlight=False
        space.shading.show_shadows=True
        space.clip_end=3000
        view=space.region_3d
        view.view_location=Vector((310,0,103))
        view.view_distance=850
        view.view_rotation=Vector((.11,1,-.16)).to_track_quat('-Z','Y')
        area.tag_redraw()
    bpy.app.timers.register(shot,first_interval=2.5)
bpy.app.timers.register(setup,first_interval=1)
