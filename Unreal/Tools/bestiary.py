"""Export Quest's monster meshes and armatures from a clean Blender process."""
from pathlib import Path
import os
import sys
from functools import partial

import bpy

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from bestiary.skin import Skin
from bestiary import wild
from bestiary import pack
from bestiary import flight
from bestiary import tide
from bestiary import carapace

models = {
    'ReefShark': partial(tide.shoal,kind='shark'),
    'VelvetRay': partial(tide.shoal,kind='ray'),
    'SeaLeviathan': partial(tide.shoal,kind='leviathan'),
    'FossilWhale': partial(tide.shoal,kind='calcified'),
    'PressureBeast': partial(tide.shoal,kind='pressure'),
    'NightLurker': partial(tide.shoal,kind='lurker'),
    'ScarletKraken': partial(tide.shoal,kind='kraken'),
    'StillMother': partial(tide.shoal,kind='mother'),
    'LakeHorror': partial(tide.shoal,kind='lake'),
    'FoamHydra': partial(tide.shoal,kind='hydra'),
    'CloudPegasus': partial(pack.animal,kind='pegasus'),
    'CliffGriffin': partial(pack.animal,kind='griffin'),
    'FlameManticore': partial(pack.animal,kind='manticore'),
    'PineEagle': partial(flight.raptor,kind='eagle'),
    'CaveBat': partial(flight.raptor,kind='bat'),
    'ScarCondor': partial(flight.raptor,kind='condor'),
    'WindRoc': partial(flight.raptor,kind='roc'),
    'StormHawk': partial(flight.raptor,kind='stormhawk'),
    'FirePhoenix': partial(flight.raptor,kind='phoenix'),
    'EmberDrake': partial(flight.raptor,kind='drake'),
    'FrostWyrm': partial(flight.raptor,kind='frost'),
    'ThunderDrake': partial(flight.raptor,kind='storm'),
    'CinderWyrm': partial(flight.raptor,kind='wyrm'),
    'SkyWyvern': partial(flight.raptor,kind='wyvern'),
    'RuinedGargoyle': partial(flight.raptor,kind='gargoyle'),
    'DuskWolf': partial(pack.animal,kind='wolf'),
    'WolfAlpha': partial(pack.animal,kind='alpha'),
    'DireWolf': partial(pack.animal,kind='frost'),
    'EmberHound': partial(pack.animal,kind='hound'),
    'PrismJackal': partial(pack.animal,kind='jackal'),
    'BriarLynx': partial(pack.animal,kind='lynx'),
    'FrostBear': partial(pack.animal,kind='bear'),
    'CragRam': partial(pack.animal,kind='ram'),
    'CliffGoat': partial(pack.animal,kind='goat'),
    'ReedMoose': partial(pack.animal,kind='moose'),
    'FrostMammoth': partial(pack.animal,kind='mammoth'),
    'LavaNewt': partial(pack.animal,kind='salamander'),
    'RiftRavager': partial(pack.animal,kind='ravager'),
    'GrassAdder': wild.adder,
    'EmberAdder': partial(wild.adder,kind='magma'),
    'BrineEel': partial(wild.adder,kind='eel'),
    'AmberGrub': wild.grub,
    'MarshToad': wild.toad,
    'BriarSprout': wild.thicket,
    'SporeQueen': partial(wild.thicket,kind='queen'),
    'BriarHorror': partial(wild.thicket,kind='thorn'),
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
