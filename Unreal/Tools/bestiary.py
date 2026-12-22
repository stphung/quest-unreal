"""Export Quest's monster meshes and armatures from a clean Blender process."""
from pathlib import Path
import os
import sys
from functools import partial

import bpy

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from bestiary.skin import Skin
from bestiary import carapace

models = {
    'LeafMantis': carapace.mantis,
    'SunBeetle': carapace.beetle,
    'FieldGuardian': partial(carapace.beetle,royal=True),
    'AmberWasp': carapace.wasp,
    'NightMoth': partial(carapace.wasp,moth=True),
    'WoodWidow': carapace.widow,
    'PrismWidow': partial(carapace.widow,royal=True),
}

if not bpy.app.background:
    raise RuntimeError("Run Blender in a dedicated background process.")
folder=Path(__file__).resolve().parents[1]/'Saved'/'Sculpt'
folder.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
scene.view_settings.view_transform='Standard'
scene.render.engine='BLENDER_WORKBENCH'
shade=scene.display.shading
shade.color_type='VERTEX'
shade.light='STUDIO'
shade.studio_light='paint.sl'
shade.show_specular_highlight=False
shade.show_cavity=True
shade.cavity_type='BOTH'
shade.show_shadows=True
selection=os.environ.get("QUEST_FIGURE","")
names=selection.split(',') if selection else list(models)
for i,name in enumerate(names):
    body=Skin(name)
    models[name](body)
    body.export(folder,i)
bpy.ops.wm.save_as_mainfile(filepath=str(folder/("Study.blend" if selection else "Bestiary.blend")),compress=True)
