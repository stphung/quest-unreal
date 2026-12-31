"""Export the mercenaries of the Deep: five classes, four grades, four people of each.

Quest knows five classes and four grades. company/ sculpts each class on both heroes of
the overworld, so there are ten casts. A grade has an outline of its own: other shoulders,
other headgear and a larger tool. Its metal is iron, copper, blue steel or, for an Elite
alone, gold. A face changes who wears it. Descent.h picks the face by a mercenary's name,
so a promotion never turns them into somebody else.
"""
import os
from pathlib import Path
import sys

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from company.arcanist import Arcanist  # noqa: E402
from company.medic import Medic  # noqa: E402
from company.saboteur import Saboteur  # noqa: E402
from company.scout import Scout  # noqa: E402
from company.vanguard import Vanguard  # noqa: E402

WARBAND = {
    "Vanguard": Vanguard,
    "Scout": Scout,
    "Arcanist": Arcanist,
    "Medic": Medic,
    "Saboteur": Saboteur,
}
# Which points a model spends, and how large the steps of its first cast are.
POINTS, FINE = 48000, 1.
# How many holes may go through a part. A plate thinner than about 2.5 steps comes out like a
# sieve. A trim is a net of lines and is not counted. A rope is a coil and a helm has slits.
HOLES, MANY = 8, {"rope": 24, "helm": 14}
GRADES = {"Common": 0, "Uncommon": 1, "Rare": 2, "Elite": 3}
UP, DOWN = ("goggles down",), ("goggles up",)  # What a Saboteur is not wearing.
SCAR = ("scar", 0xb8584c)
# The first two people of a class are Aspen, the other two are Rowan. They differ in skin, eyes,
# paint and beards. The game picks hair and cloth for everybody by their name, so what is here
# is only for a picture in Blender.
FACES = {
    "One": {
        "Vanguard": dict(skin=0xd8a47e, hair=0xb8481f, eyes=0x5f9a52, cloth=0xa52a2b),
        "Scout": dict(skin=0xe0b08c, hair=0xd07a30, eyes=0x6f9a4a, cloth=0xc9b58b),
        "Arcanist": dict(skin=0xe2bda2, hair=0xdcd9ea, eyes=0x7a8fe8, cloth=0x6d49ac),
        "Medic": dict(skin=0x9a6446, hair=0x2c1f2a, eyes=0x4fb878, cloth=0x4d7a5d),
        "Saboteur": dict(skin=0xdaa57e, hair=0xc4472a, eyes=0x5f8fae, without=UP, mark=("soot", 0x2a2024), cloth=0x7d4a2c),
    },
    "Two": {
        "Vanguard": dict(skin=0x8a5a3c, hair=0x2b2024, eyes=0xc88a3a, mark=("stripe", 0x9c2a2c), cloth=0x2f4a78),
        "Scout": dict(skin=0x7a4a32, hair=0x31232a, eyes=0xc79a3f, mark=("stripe", 0x6fae5a), cloth=0x7a3038),
        "Arcanist": dict(skin=0x7a5038, hair=0x3a2430, eyes=0x4fc4dc, mark=("tear", 0x5fd4ec), cloth=0x7a2f5e),
        "Medic": dict(skin=0xe0b08a, hair=0xe0b050, eyes=0x4f8fc8, mark=("stripe", 0x3f9a63), cloth=0x4f74a3),
        "Saboteur": dict(skin=0x6e4631, hair=0x2a2430, eyes=0xc8803a, without=DOWN, cloth=0x5f6a38),
    },
    "Three": {
        "Vanguard": dict(skin=0xd09c74, hair=0x9a4a24, eyes=0x6f9ab8, mark=SCAR, cloth=0x1f6068),
        "Scout": dict(skin=0xb97f58, hair=0x5a3826, eyes=0x8a9a4a, cloth=0x54402f),
        "Arcanist": dict(skin=0xd8ab8c, hair=0xb9bdd2, eyes=0x9a7ae0, cloth=0x2c3a7c),
        "Medic": dict(skin=0xd2a07a, hair=0x74452a, eyes=0x4fb878, cloth=0x2a6a72),
        "Saboteur": dict(skin=0xcb8f66, hair=0xd07a2c, eyes=0x9a6a3a, without=UP, mark=("soot", 0x2a2024), cloth=0x4f6675),
    },
    "Four": {
        "Vanguard": dict(skin=0x7d5036, hair=0x2a2026, eyes=0xc88a3a, beard=False, cloth=0xc9bda2),
        "Scout": dict(skin=0xd6a880, hair=0xd8b068, eyes=0x5f9a9a, beard=False, mark=("stripe", 0x2a5a3c), cloth=0x4f6a82),
        "Arcanist": dict(skin=0x7a5038, hair=0x2c2430, eyes=0x4fc4dc, beard=False, mark=("tear", 0x5fd4ec), cloth=0x1f6a70),
        "Medic": dict(skin=0x75492f, hair=0x241c24, eyes=0x6fae7a, beard=False, cloth=0xb56a52),
        "Saboteur": dict(skin=0x6e4631, hair=0x2a2430, eyes=0xb08a4a, without=DOWN, beard=False, cloth=0x9a9080),
    },
}
# Rowan's casts take longer. Start those first and finish with the shorter ones.
CASTS = {"Rowan": ("Three", "Four"), "Aspen": ("One", "Two")}


def names():
    return [f"Merc{who}{grade}{face}" for who in WARBAND for grade in GRADES for face in FACES]


def muster(who, hero, wanted, output):
    """Cast one class on one hero and send out every grade and face of it."""
    figure, scene = None, bpy.context.scene.collection
    for grade in GRADES:
        for face in CASTS[hero]:
            name = f"Merc{who}{grade}{face}"
            if name not in wanted:
                continue
            if figure is None:
                fine = float(os.environ.get("QUEST_FINE", FINE))
                figure = WARBAND[who](hero, fine)
                torn = {part: n for part, n in figure.handles.items() if n > MANY.get(part, HOLES) and "trim" not in part}
                if torn and fine <= FINE:
                    raise RuntimeError(f"{who} on {hero} has holes in {torn}")
                if any(figure.turned.values()):
                    raise RuntimeError(f"{who} on {hero} shows the back of faces in { {part: n for part, n in figure.turned.items() if n} }")
                figure.spend(POINTS)
            figure.dress(grade, bare=True, **FACES[face][who])
            figure.m.name = name
            mesh = figure.m.mesh(without=figure.without)
            rig = figure.m.rig(mesh, scene)
            figure.m.export(output, mesh, rig)
            print(f"::{name} {len(mesh.data.vertices)} points {len(mesh.data.polygons)} faces", flush=True)
            # The Blender file keeps the skeletons, for check_bindings.py. The shapes are in the exports.
            whole, mesh.data = mesh.data, bpy.data.meshes.new(name)
            bpy.data.meshes.remove(whole)
            rig.name = name + " rig"


def export():
    if not bpy.app.background:
        raise RuntimeError("Run Blender in a dedicated background process.")
    output = Path(__file__).resolve().parents[1] / "Art" / "Sculpt"
    output.mkdir(parents=True, exist_ok=True)
    wanted = set(os.environ.get("QUEST_FIGURE", ",".join(names())).split(","))
    if not wanted <= set(names()):
        raise ValueError(f"Unknown mercenaries {sorted(wanted - set(names()))}")
    if os.environ.get("QUEST_SCULPT_MODE") == "update":
        # Keep the source filename out of the FBX, as in a clean export.
        bpy.context.preferences.filepaths.use_scripts_auto_execute = False
        bpy.ops.wm.read_homefile(filepath=str(output / "Warband.blend"), load_ui=False)
        for name in wanted:
            mesh, rig = bpy.data.objects[name], bpy.data.objects[name + " rig"]
            if mesh.parent != rig or mesh.type != "MESH" or rig.type != "ARMATURE":
                raise RuntimeError(f"Unexpected pair in the staged Warband for {name}")
            for obj, owner in ((mesh, bpy.data.meshes), (rig, bpy.data.armatures)):
                data = obj.data
                bpy.data.objects.remove(obj, do_unlink=True)
                if not data.users:
                    owner.remove(data)
    else:
        bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = .01
    # Processes that share the work each take the next cast that nobody has. A last one joins their files.
    share = os.environ.get("QUEST_SHARE", "")
    if share == "join":
        for source in sorted(output.glob("Warband-*.blend")):
            with bpy.data.libraries.load(str(source), link=False) as (found, taken):
                taken.objects = found.objects
            source.unlink()
        for thing in bpy.data.objects:
            bpy.context.scene.collection.objects.link(thing)
        if {o.name for o in bpy.data.objects if o.type == "MESH"} != wanted:
            raise RuntimeError("The shared mercenaries are incomplete")
    else:
        for hero in CASTS:
            for who in WARBAND:
                if share:
                    try:
                        (output.parent / "Claims" / f"{who}{hero}").mkdir(parents=True)
                    except FileExistsError:
                        continue
                muster(who, hero, wanted, output)
    partial = share not in ("", "join")
    bpy.ops.wm.save_as_mainfile(filepath=str(output / (f"Warband-{share}.blend" if partial else "Warband.blend")), compress=not partial)


if __name__ == "__main__":
    export()
