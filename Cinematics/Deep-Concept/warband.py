"""Sculpt the warband with the game's own figure generator.

    blender -b --factory-startup --python-exit-code 1 -P warband.py -- cache/Warband.blend

Nothing in Unreal/Tools changes. The five classes use the shared biped builder,
so they keep the bestiary's skeleton, palette and paint. gear.py holds what they
wear. A mercenary is a class, a grade of trim and a face, which is all the game
already knows about them.
"""
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

import bpy

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE.parents[1] / "Unreal" / "Tools"), str(HERE)]
import gear  # noqa: E402
from bestiary import vanguard  # noqa: E402
from bestiary.skin import Skin, V  # noqa: E402

BRASS, IRON, SLATE = vanguard.BRASS, vanguard.IRON, vanguard.SLATE
OLIVE = (0x3b4f3f, .74, .2, .01)
CREAM = (0xb9a274, .7, .3, .01)
RUST = (0x7a4a2a, .66, .42, .01)
LILAC = (0xb9a2e0, .5, .5, .02)
AQUA = (0x4fd8c4, .3, 0., .42)
MINT = (0x4fe08c, .35, 0., .6)
VIOLET = (0xa46cff, .4, 0., .75)
EMBER = (0xff8a2a, .35, 0., .5)
TOPAZ = (0xffb420, .4, 0., .55)

# Skin, cloth, plate, edging, light, body style, weapon and build. The body
# style picks plate or leather. gear.py replaces the head and both hands.
WARBAND = {
    "Vanguard": (0xc08a62, 0xb02a2c, IRON, BRASS, TOPAZ, "helm", "maul", "broad"),
    "Scout": (0xc48e68, 0x2f7a4d, OLIVE, BRASS, AQUA, "kerchief", "bow", "lean"),
    "Arcanist": (0xd0a184, 0x5b3fa6, SLATE, LILAC, VIOLET, "hood", "focus", "mage"),
    "Medic": (0x9a6446, 0xe6d9b4, CREAM, BRASS, MINT, "hood", "crook", "mage"),
    "Saboteur": (0xd19a74, 0xc9682a, RUST, BRASS, EMBER, "kerchief", "spanner", "lean"),
}
HAIR = {"Vanguard": 0x7a3420, "Scout": 0xb5642c, "Arcanist": 0xb9bdd2, "Medic": 0x2c1f2a, "Saboteur": 0xc4472a}
CLASS = {name: name for name in WARBAND}
game = {k: getattr(vanguard, k) for k in ("skull", "weapons", "shield", "tails")}


def skull(m, h, skin, cloth, metal, rim, glow, style, kind):
    who = CLASS.get(kind)
    if not who:
        return game["skull"](m, h, skin, cloth, metal, rim, glow, style, kind)
    at = lambda x, y, z: h + V((x, y, z))
    head = m.bone("Head", h, at(-19, 0, 31), "Chest")
    m.bone("Jaw", at(-5, 0, 11), at(-31, 0, 2), head)
    hair = HAIR[kind]
    p = gear.human(m, h, skin, who in ("Scout", "Medic", "Saboteur"))
    if who == "Vanguard":
        gear.rampart(m, p, metal, rim, glow, cloth)
        gear.beard(m, p, hair, rim)
    elif who == "Scout":
        gear.hood(m, p, cloth, rim)
        gear.scalp(m, p, hair)
        gear.lens(m, p, -1, rim, glow)
        gear.lock(m, "Head", [p(-18, 1, 42), p(-25, 8, 38), p(-22, 17, 29), p(-15, 20, 14), p(-17, 18, 0)], [3, 5, 5, 4, .3], hair, gear.ACROSS, .9)
        gear.braid(m, "Head", [p(-12, 19, 6), p(-20, 21, -10), p(-26, 19, -28), p(-27, 15, -48)], 7.4, hair, rim, 9)
        gear.feather(m, "Head", p(-6, -26, 40), p(12, -40, 66), p(52, -34, 84), 8, 0xd8a24a, 0xfff0c8)
    elif who == "Arcanist":
        gear.hat(m, p, cloth, rim, glow, hair)
        gear.spectacles(m, p, BRASS, glow)
        gear.longbeard(m, p, hair, rim)
    elif who == "Medic":
        gear.coif(m, p, gear.LINEN, rim, glow, hair)
    else:
        gear.goggles(m, p, rim, glow, hair)


def weapons(m, palm, base, style, plate, rim, glow, kind):
    cloth = WARBAND[kind][1] if kind in WARBAND else 0
    if style == "bow":
        gear.longbow(m, palm, base, rim, glow, cloth)
    elif style == "crook":
        gear.crook(m, palm, base, rim, glow)
    elif style == "spanner":
        gear.spanner(m, palm, base, plate, rim, glow)
    else:
        game["weapons"](m, palm, base, style, plate, rim, glow, kind)


def tails(m, bone, origin, s, cloth, rim, long, cape, torn):
    # Whatever rides on the back takes the place of the cape.
    if not (cape and m.name in CLASS and CLASS[m.name] in ("Medic", "Saboteur")):
        game["tails"](m, bone, origin, s, cloth, rim, long, cape, torn)


def offhand(m, kind):
    """The far hand holds the class's second word."""
    skin, cloth, plate, rim, glow, style, weapon, build = vanguard.RANKS[kind]
    who = CLASS[kind]
    hand = m.bones["HandFar"][0]
    center = hand + V((-12, 15, 0))
    guard = m.bones and ("Guard" if "Guard" in m.bones else m.pivot("Guard", center, "HandFar"))
    if who == "Vanguard":
        gear.towershield(m, guard, center, plate, rim, cloth, glow)
    elif who == "Scout":
        gear.spyglass(m, guard, center, rim, glow)
        gear.quiver(m, cloth, rim)
    elif who == "Arcanist":
        gear.tome(m, guard, center, cloth, rim, glow)
        gear.orbit(m, rim, glow)
        gear.scrolls(m, rim)
    elif who == "Medic":
        gear.flask(m, guard, hand + V((-4, 0, 17)), 11, glow, trim=rim)
        gear.medicine(m, cloth, rim, glow)
        gear.apron(m, cloth, rim)
    else:
        gear.bomb(m, guard, hand + V((-3, 0, 18)), 12.5, rim, glow)
        gear.keg(m, cloth, rim, glow)
        gear.leatherapron(m, rim)
        gear.pouches(m, rim)


def build(target):
    vanguard.RANKS.update(WARBAND)
    vanguard.skull, vanguard.weapons, vanguard.tails = skull, weapons, tails
    vanguard.shield = lambda *a: None
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = .01
    with TemporaryDirectory() as folder:
        for i, name in enumerate(WARBAND):
            body = Skin(name)
            vanguard.fighter(body, name)
            offhand(body, name)
            body.export(Path(folder), i)
    bpy.ops.wm.save_as_mainfile(filepath=str(target), compress=True)


if __name__ == "__main__":
    build(Path(sys.argv[sys.argv.index("--") + 1]).resolve())
