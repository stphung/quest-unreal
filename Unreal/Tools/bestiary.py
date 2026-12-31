"""Export Quest's monster meshes and armatures from a clean Blender process."""
from pathlib import Path
import os
import sys
from functools import partial

import bpy

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from bestiary.skin import Skin
from bestiary import wild, bloom, marsh
from bestiary import pack
from bestiary import flight
from bestiary import tide
from bestiary import vanguard
from bestiary import elders
from bestiary import spirits
from bestiary import undying
from bestiary import rift
from bestiary import omens
from bestiary import court
from bestiary import silk
from bestiary import knots
from bestiary import atelier
from bestiary import carapace, scarab
from bestiary import finales

models = {
    'ShuttleCore': partial(atelier.builder,kind='engine'),
    'FrontierHeart': partial(atelier.builder,kind='frontier'),
    'HeartUnraveled': partial(atelier.builder,kind='break'),
    'EndWatcher': partial(atelier.builder,kind='witness'),
    'PoleStar': partial(atelier.builder,kind='north'),
    'OriginWatcher': partial(atelier.builder,kind='watch'),
    'LoomArchitect': partial(atelier.builder,kind='architect'),
    'TheOrigin': partial(atelier.builder,kind='origin'),
    'GrandArchitect': partial(atelier.builder,kind='master'),
    'DesignerShadow': partial(atelier.builder,kind='shadow'),
    'CoreArchitect': partial(atelier.builder,kind='core'),
    'TheUnmaker': partial(atelier.builder,kind='unmake'),
    'RealityBorn': partial(atelier.builder,kind='reality'),
    'Worldweaver': partial(atelier.builder,kind='weaver'),
    'WorldLoom': partial(atelier.builder,kind='world'),
    'DuneUnraveler': partial(knots.unweave,kind='dune'),
    'CliffUnraveler': partial(knots.unweave,kind='cliff'),
    'Threadbare': partial(knots.unweave,kind='bare'),
    'FrayedOne': partial(knots.unweave,kind='frayed'),
    'LooseEnd': partial(knots.unweave,kind='loose'),
    'Knotter': partial(knots.unweave,kind='knot'),
    'Raveler': partial(knots.unweave,kind='ravel'),
    'TangleFoe': partial(knots.unweave,kind='foe'),
    'ChaosWeaver': partial(knots.unweave,kind='chaos'),
    'Splicer': partial(knots.unweave,kind='cut'),
    'Unmaker': partial(knots.unweave,kind='unmaker'),
    'EmberThreader': partial(silk.spinner,kind='threader'),
    'GrottoSpinner': partial(silk.spinner,kind='spinner'),
    'LoomWeaver': partial(silk.spinner,kind='weaver'),
    'SpoolBobbin': partial(silk.spinner,kind='bobbin'),
    'TideShuttle': partial(silk.spinner,kind='shuttle'),
    'EndlessShuttle': partial(silk.spinner,kind='master'),
    'PhantomShuttle': partial(silk.spinner,kind='phantom'),
    'EternalSpindle': partial(silk.spinner,kind='eternal'),
    'CanyonSpinner': partial(silk.spinner,kind='canyon'),
    'PoolWatcher': partial(silk.spinner,kind='pool'),
    'TunnelWeaver': partial(silk.spinner,kind='tunnel'),
    'StormThreader': partial(silk.spinner,kind='storm'),
    'PrimalWeaver': partial(silk.spinner,kind='primal'),
    'RazorWeaver': partial(silk.spinner,kind='razor'),
    'ThreadSeeker': partial(silk.spinner,kind='seeker'),
    'TrapSpinner': partial(silk.spinner,kind='fate'),
    'LastShuttle': partial(silk.spinner,kind='final'),
    'WakeRider': partial(silk.spinner,kind='wake'),
    'Scarbound': partial(court.knight,kind='scar'),
    'RuptureRegent': partial(court.knight,kind='rupture'),
    'DoubledKing': partial(court.knight,kind='doubled'),
    'PrismHerald': partial(court.knight,kind='herald'),
    'NightForger': partial(court.knight,kind='night'),
    'ArchivistEternal': partial(court.knight,kind='archivist'),
    'EchoWarden': partial(court.knight,kind='echo'),
    'DustChancellor': partial(court.knight,kind='dust'),
    'HollowSovereign': partial(court.knight,kind='hollow'),
    'BrineWanderer': partial(court.knight,kind='wanderer'),
    'OnceSlain': partial(court.knight,kind='slain'),
    'FadeWalker': partial(court.knight,kind='fade'),
    'WeftKing': partial(court.knight,kind='weft'),
    'PatternLord': partial(court.knight,kind='patternlord'),
    'Threadborn': partial(court.knight,kind='threadguard'),
    'Fabricant': partial(court.knight,kind='fabricant'),
    'Tangler': partial(court.knight,kind='tangler'),
    'PlanExecutor': partial(court.knight,kind='executor'),
    'StarDesigner': partial(court.knight,kind='designer'),
    'TruthKeeper': partial(court.knight,kind='keeper'),
    'VoidStitcher': partial(court.knight,kind='stitch'),
    'AlphaSentinel': partial(court.knight,kind='alpha'),
    'OmegaWarden': partial(court.knight,kind='omega'),
    'GroveWisp': partial(omens.omen,kind='wisp'),
    'FrostSprite': partial(omens.omen,kind='sprite'),
    'AvalancheShard': partial(omens.omen,kind='shard'),
    'CavePrism': partial(omens.omen,kind='prism'),
    'ShardWatcher': partial(omens.omen,kind='watcher'),
    'SkyEcho': partial(omens.omen,kind='echo'),
    'CloudSylph': partial(omens.omen,kind='sylph'),
    'Zephyr': partial(omens.omen,kind='breeze'),
    'InfinityAvatar': partial(omens.omen,kind='infinity'),
    'Faceted': partial(omens.omen,kind='faceted'),
    'TwinSight': partial(omens.omen,kind='sight'),
    'GlassRepeater': partial(omens.omen,kind='repeat'),
    'ReflectionEngine': partial(omens.omen,kind='engine'),
    'FacelessChorus': partial(omens.omen,kind='chorus'),
    'ManyWitness': partial(omens.omen,kind='witness'),
    'ScrollCensor': partial(omens.omen,kind='censor'),
    'ParadoxEngine': partial(omens.omen,kind='paradox'),
    'NullResonance': partial(omens.omen,kind='null'),
    'UnheardChorus': partial(omens.omen,kind='unheard'),
    'UndefinedOne': partial(omens.omen,kind='undefined'),
    'FlickeringOne': partial(omens.omen,kind='flicker'),
    'EdgeVoice': partial(omens.omen,kind='voice'),
    'AncientNoise': partial(omens.omen,kind='noise'),
    'FrequencyEnd': partial(omens.omen,kind='silence'),
    'FirstAndFinal': partial(omens.omen,kind='scar'),
    'RuinRender': partial(rift.horror,kind='render'),
    'BoneMaw': partial(rift.horror,kind='maw'),
    'TempleHorror': partial(rift.horror,kind='horror'),
    'DuskyTerror': partial(rift.horror,kind='terror'),
    'VoidSentinel': partial(rift.horror,kind='void'),
    'RiftTear': partial(rift.horror,kind='rift'),
    'Amalgam': partial(rift.horror,kind='amalgam'),
    'CinderMaw': partial(rift.horror,kind='scar'),
    'MawOfSoot': partial(rift.horror,kind='soot'),
    'ShardCrawler': partial(rift.horror,kind='crystal'),
    'RimCrawler': partial(rift.horror,kind='rim'),
    'Gravewing': partial(rift.horror,kind='grave'),
    'FirstHunger': partial(rift.horror,kind='hunger'),
    'HorizonEater': partial(rift.horror,kind='horizon'),
    'CrawlFather': partial(rift.horror,kind='father'),
    'UnendingMouth': partial(rift.horror,kind='unending'),
    'ChoirBelow': partial(rift.horror,kind='choir'),
    'MemoryEater': partial(rift.horror,kind='memory'),
    'EntropyBloom': partial(rift.horror,kind='bloom'),
    'NestHorror': partial(rift.horror,kind='nest'),
    'HeartOfWound': partial(rift.horror,kind='vein'),
    'SnapTerror': partial(rift.horror,kind='dread'),
    'Dissolution': partial(rift.horror,kind='thread'),
    'FringeEater': partial(rift.horror,kind='fringe'),
    'IronBeast': partial(pack.animal,kind='beast'),
    'RazorFiend': partial(pack.animal,kind='fiend'),
    'AmberStalker': partial(pack.animal,kind='hunter'),
    'BorderStalker': partial(pack.animal,kind='border'),
    'ToothWarden': partial(pack.animal,kind='tooth'),
    'SableHerd': partial(pack.animal,kind='herd'),
    'Soundshadow': partial(pack.animal,kind='muted'),
    'RippleLion': partial(pack.animal,kind='ripple'),
    'LoomHound': partial(pack.animal,kind='loom'),
    'DarkLoomBeast': partial(pack.animal,kind='darkloom'),
    'ChaosBeast': partial(pack.animal,kind='entropy'),
    'PrimalHeart': partial(pack.animal,kind='heart'),
    'InfernoHeart': partial(spirits.storm,kind='fire'),
    'AuroraLord': partial(spirits.storm,kind='wind'),
    'PrismaticOne': partial(spirits.storm,kind='prism'),
    'BlueDjinn': partial(spirits.storm,kind='djinn'),
    'UndyingStorm': undying.storm,
    'TempestHeart': partial(spirits.storm,kind='tempest'),
    'LastPyre': partial(spirits.storm,kind='pyre'),
    'MidnightJudge': partial(spirits.storm,kind='night'),
    'BrinePhantom': partial(spirits.storm,kind='phantom'),
    'Dissonant': partial(spirits.storm,kind='dissonant'),
    'MutedOne': partial(spirits.storm,kind='muted'),
    'TimeEcho': partial(spirits.storm,kind='time'),
    'GroveTreant': partial(elders.giant,kind='treant'),
    'BlightTreant': partial(elders.giant,kind='blight'),
    'CreepingRoot': partial(elders.giant,kind='root'),
    'ScarWarden': partial(elders.giant,kind='taproot'),
    'HighGolem': partial(elders.giant,kind='stone'),
    'GlacialGolem': partial(elders.giant,kind='frost'),
    'VolcanicMagmite': partial(elders.giant,kind='magmite'),
    'GemGolem': partial(elders.giant,kind='gem'),
    'PrismTitan': partial(elders.giant,kind='prism'),
    'CrystalColossus': partial(elders.giant,kind='colossus'),
    'QuartzConstruct': partial(elders.giant,kind='construct'),
    'SparkColossus': partial(elders.giant,kind='spark'),
    'CoreWarden': partial(elders.giant,kind='core'),
    'ScarTitan': partial(elders.giant,kind='scar'),
    'ShardBrute': partial(elders.giant,kind='brute'),
    'RiftColossus': partial(elders.giant,kind='fault'),
    'TwinMirror': partial(elders.giant,kind='mirror'),
    'SunshardTitan': partial(elders.giant,kind='sun'),
    'UnlitColossus': partial(elders.giant,kind='night'),
    'Processional': partial(elders.giant,kind='dust'),
    'GateColossus': partial(elders.giant,kind='gate'),
    'ImpactGolem': partial(elders.giant,kind='impact'),
    'BriarBandit': partial(vanguard.fighter,kind='bandit'),
    'MountainKing': partial(vanguard.fighter,kind='king'),
    'DustOrc': partial(vanguard.fighter,kind='orc'),
    'StoneTroll': partial(vanguard.fighter,kind='troll'),
    'SnowYeti': partial(vanguard.fighter,kind='yeti'),
    'IceGiant': partial(vanguard.fighter,kind='ice'),
    'FeralWendigo': partial(vanguard.fighter,kind='wendigo'),
    'CinderImp': partial(vanguard.fighter,kind='imp'),
    'AshCaptain': partial(vanguard.fighter,kind='ash'),
    'InfernalTitan': partial(vanguard.fighter,kind='infernal'),
    'FireWarlord': partial(vanguard.fighter,kind='cinder'),
    'BoneGuard': partial(vanguard.fighter,kind='skeleton'),
    'SkeletonLord': partial(vanguard.fighter,kind='lord'),
    'TombWalker': partial(vanguard.fighter,kind='mummy'),
    'LostRevenant': partial(vanguard.fighter,kind='revenant'),
    'BogShambler': partial(vanguard.fighter,kind='walker'),
    'DrownedGuard': partial(vanguard.fighter,kind='drowned'),
    'DrownedAdmiral': partial(vanguard.fighter,kind='admiral'),
    'ReefWarlord': partial(vanguard.fighter,kind='merfolk'),
    'TideNaga': partial(vanguard.fighter,kind='naga'),
    'DeepSiren': partial(vanguard.fighter,kind='siren'),
    'PeakHarpy': partial(vanguard.fighter,kind='harpy'),
    'HarpyMatron': partial(vanguard.fighter,kind='matron'),
    'AshCultist': partial(vanguard.fighter,kind='cult'),
    'PaleLich': partial(vanguard.fighter,kind='lich'),
    'DrownedKing': partial(vanguard.fighter,kind='ferryman'),
    'NightShade': partial(vanguard.fighter,kind='shade'),
    'IceWraith': partial(vanguard.fighter,kind='wraith'),
    'LostBanshee': partial(vanguard.fighter,kind='banshee'),
    'GhostKnight': partial(vanguard.fighter,kind='specter'),
    'NorthChampion': partial(vanguard.fighter,kind='knight'),
    'StormKnight': partial(vanguard.fighter,kind='storm'),
    'StormKing': partial(vanguard.fighter,kind='regent'),
    'CrucibleKnight': partial(vanguard.fighter,kind='crucible'),
    'TempestLord': partial(vanguard.fighter,kind='tempest'),
    'SkyWeaver': partial(vanguard.fighter,kind='weaver'),
    'PatternGuard': partial(vanguard.fighter,kind='pattern'),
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
    'GrassAdder': bloom.viper,
    'EmberAdder': partial(bloom.viper,kind='magma'),
    'BrineEel': wild.brine_eel,
    'AmberGrub': wild.grub,
    'MarshToad': marsh.toad,
    'BriarSprout': wild.thicket,
    'SporeQueen': partial(wild.thicket,kind='queen'),
    'BriarHorror': partial(wild.thicket,kind='thorn'),
    'LeafMantis': carapace.mantis,
    'SunBeetle': scarab.beetle,
    'FieldGuardian': partial(scarab.beetle,royal=True),
    'AmberWasp': carapace.wasp,
    'NightMoth': partial(carapace.wasp,moth=True),
    'WoodWidow': carapace.widow,
    'PrismWidow': partial(carapace.widow,royal=True),
}

finales.register(models)

if not bpy.app.background:
    raise RuntimeError("Run Blender in a dedicated background process.")
folder=Path(__file__).resolve().parents[1]/'Art'/'Sculpt'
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
if not names or len(names)!=len(set(names)) or set(names)-models.keys():
    raise RuntimeError(f"Invalid monster selection {names}")
# During look development only the listed FBX files need to change. On
# approval refresh those exact collections in the editable source. Opening
# the existing file keeps the layout and unrelated hand-authored work.
mode=os.environ.get("QUEST_SCULPT_MODE","study" if selection else "all")
if mode=="update" and selection:
    source=folder/"Bestiary.blend"
    # An untitled scene keeps the temporary gallery path out of the FBX.
    bpy.context.preferences.filepaths.use_scripts_auto_execute=False
    bpy.ops.wm.read_homefile(filepath=str(source),load_ui=False)
    slots={}
    for name in names:
        group=bpy.data.collections.get(name)
        if group is None or group.children or len(group.objects)!=2:
            raise RuntimeError(f"Review custom collection before refresh: {name}")
        rig,mesh=sorted(group.objects,key=lambda o:o.type)
        if rig.type!="ARMATURE" or mesh.type!="MESH" or mesh.parent!=rig:
            raise RuntimeError(f"Unexpected rig in {name}")
        slots[name]=rig.matrix_world.copy()
        for obj in (mesh,rig):
            data=obj.data
            bpy.data.objects.remove(obj,do_unlink=True)
            if not data.users:
                (bpy.data.meshes if isinstance(data,bpy.types.Mesh) else bpy.data.armatures).remove(data)
        bpy.data.collections.remove(group)
    bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection
elif mode=="update" or (mode=="all" and selection) or mode not in ("study","fbx","all"):
    raise RuntimeError(f"Invalid sculpt mode for this selection: {mode}")
# The build shares the whole library between processes. Each takes the next
# figure that nobody has claimed, so none runs out of work before the rest. A
# final run joins their scenes. A figure keeps its own place in the gallery.
share=os.environ.get("QUEST_SHARE","")
if share and (selection or mode!="all"):
    raise RuntimeError("Only a complete library can be shared between processes")
claims=folder.parent/'Claims'
def mine(i):
    if not share: return True
    if share=="join": return False
    try: (claims/str(i)).mkdir(parents=True)
    except FileExistsError: return False
    return True
if share=="join":
    for source in sorted(folder.glob("Bestiary-*.blend")):
        with bpy.data.libraries.load(str(source),link=False) as (found,wanted):
            wanted.collections=found.collections
        source.unlink()
    if set(bpy.data.collections.keys())!=set(names):
        raise RuntimeError("The shared monster scenes are incomplete")
    for name in names:
        scene.collection.children.link(bpy.data.collections[name])
# Start the largest sculpt early without moving it in the gallery.
order=enumerate(names)
if share:
    order=sorted(order,key=lambda entry: entry[1]!="UndyingStorm")
for i,name in order:
    if not mine(i): continue
    body=Skin(name)
    models[name](body)
    body.export(folder,i)
    if mode=="update":
        bpy.data.objects[name+' rig'].matrix_world=slots[name]
if mode!="fbx":
    out="Study.blend" if mode=="study" else "Bestiary.blend"
    partial=share not in ("","join")
    if partial: out=f"Bestiary-{share}.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(folder/out),compress=not partial)
