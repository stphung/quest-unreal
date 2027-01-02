"""The rock beside every hall. The camera slides along with a squad, and there the hall must not simply end.

One piece for each region stands on the right, and the game mirrors it for the left.
Seen from the camera it climbs away from the floor: boulders at the cut, a ledge
behind them, and a cliff that goes up past the ceiling.
"""
import numpy as np

from fabrics import Finish

from . import abyss, hollows, mason, reach, shell, void, warrens
from .kit import Model
from .mason import Stuff

TIERS = ("shallows", "warrens", "hollows", "reach", "abyss", "void")
EDGE, WALL, OUT = 1166., 1222., 1800.  # Where the floor ends, where the wall does, and what nobody sees any more.
FRONT = -246.


def ledge(model, rng, slab, rock, soil):
    """The ground goes on for a little, and its cut face with it."""
    mason.block(model, (250, (EDGE + OUT) / 2, -40), (500, (OUT - EDGE) / 2, 14), soil, rng, chips=0, bevel=0, inset=0, grain=90)
    mason.block(model, (-196, (EDGE + OUT) / 2, -98), (8, (OUT - EDGE) / 2, 62), soil, rng, chips=0, bevel=0, inset=0, grain=90, wonky=(0, 0, 0))
    for z, h in ((-46, 34), (-98, 26), (-134, 20)):
        y = EDGE - 24
        while y < 1420:
            w = rng.uniform(80, 150)
            mason.rock(model, (FRONT + rng.uniform(-6, 12), y + w / 2, z), (36, w * .62, h * 1.25), rock, rng, cuts=8, lean=(-.5, .25, .2), spin=rng.uniform(-9, 9), hide=((1, 0, 0),), light=1.05 + z * .0035)
            y += w
    # The last flagstones have slid.
    for x in np.arange(-210, 560, 96):
        mason.block(model, (x + rng.uniform(-14, 14), EDGE + rng.uniform(10, 42), -9 + rng.uniform(-5, 4)), (rng.uniform(34, 46), rng.uniform(36, 56), 12), slab, rng, spin=(rng.uniform(-16, 16), rng.uniform(-3, 3), rng.uniform(-9, 2)), hide=((0, 0, -1),), chips=1)


def steps(rng):
    """The cliff in rows from the front to the back: depth, where it begins, how high it stands there and further out."""
    return ((-196, 1238, 44, 150), (-60, 1262, 84, 260), (90, 1276, 120, 360), (250, 1284, 210, 520), (420, 1278, 380, 660), (610, WALL, 690, 690), (780, 1120, 700, 700))


def cliff(model, rng, rock, *, tall=118., wide=132., cuts=9, lean=(-.7, -.35, .3), light=1., flat=1.):
    """Boulders that lean on each other, larger towards the back."""
    for x, y0, low, high in steps(rng):
        y = y0
        while y < min(OUT, y0 + 520):
            w = wide * rng.uniform(.8, 1.3) * (1 + max(x, 0) * .0006)
            top = low + (high - low) * min(1., (y - y0) / 300.) ** .8
            z = -24.
            while z < top:
                h = min(tall * rng.uniform(.75, 1.25), top - z + 24)
                mason.rock(model, (x + rng.uniform(-22, 22), y + w * .5 + rng.uniform(-12, 12), z + h * .5), (rng.uniform(70, 96), w * .66, h * .66 * flat), rock, rng, cuts=cuts, lean=lean, spin=rng.uniform(-14, 14),
                           hide=((1, 0, 0), (0, 0, -1)), grain=46, light=light * rng.uniform(.9, 1.06) * (1.04 - .00018 * max(x, 0)))
                z += h * .86
            y += w * .98


def scatter(model, rng, stuff, spots, size):
    for x, y, z in spots:
        mason.rock(model, (x, y, z), rng.uniform(*size), stuff, rng, cuts=9, light=1.02)


def of_shallows(model, rng):
    """Bricks at first, and the hill that they were cut from."""
    ledge(model, rng, shell.SLAB, shell.ROCK, shell.SOIL)
    cliff(model, rng, Stuff(0x5b5862, 0x6a6466, vary=(6, .03, .05), line=.28, top=.30, finish=Finish('Rock')))
    # Dressed stones that never got as far as the wall.
    for x, y, z, w, turned in ((-150, 1222, 16, 40, 18), (-40, 1232, 18, 46, -11), (-46, 1244, 50, 34, 24), (128, 1236, 20, 48, 9), (300, 1230, 20, 52, -14), (306, 1240, 58, 40, 12)):
        mason.block(model, (x, y, z), (32, w, 18), shell.LIME, rng, spin=(turned, rng.uniform(-2, 2), rng.uniform(-3, 3)), chips=1, hide=((0, 0, -1),))


def of_warrens(model, rng):
    """The hill of the houses, with what grows at the foot of it."""
    ledge(model, rng, warrens.FLAG, warrens.EARTH, warrens.SOIL)
    cliff(model, rng, warrens.EARTH, tall=104., wide=150., cuts=7, lean=(-1.1, -.3, .35))
    scatter(model, rng, warrens.FIELD, ((-160, 1224, 14), (20, 1238, 20), (178, 1230, 22), (330, 1236, 26), (-90, 1290, 118)), (24, 40))
    for at, r, high, lean in (((-108, 1206, 4), 34, 66, (-.1, -.2)), ((-70, 1250, 60), 22, 44, (-.1, .2)), ((182, 1216, 6), 46, 104, (-.05, -.16)), ((60, 1300, 176), 26, 46, (-.2, -.2)), ((300, 1296, 300), 34, 60, (-.2, -.3))):
        warrens.toadstool(model, rng, at, r, high, lean=lean, glow=.8)


def of_hollows(model, rng):
    """The pipes of basalt step up into the dark."""
    ledge(model, rng, hollows.SLAB, hollows.BASALT, hollows.SOIL)
    for x, y0, low, high in steps(rng):
        hollows.pipes(model, rng, y0 - 26, min(OUT, y0 + 480), x, lambda y, row, a=y0, b=low, c=high: b + (c - b) * np.clip((y - a) / 300, 0, 1) ** .8 + 18 * row, rows=2, r=44, light=1.03 - .0002 * max(x, 0))
    hollows.cluster(model, rng, (-120, 1214, 0), 17, 86, count=5, lean=(-.2, -.35))
    hollows.cluster(model, rng, (150, 1222, 0), 23, 128, count=6, colors=hollows.VIOLET, lean=(-.15, -.4))
    hollows.cluster(model, rng, (196, 1330, 214), 15, 78, count=4, lean=(-.4, -.5))


def of_reach(model, rng):
    """A reef. The tide has left its colors on the lower stones."""
    ledge(model, rng, reach.SLAB, reach.ROCK, reach.SOIL)
    cliff(model, rng, Stuff(0x435458, 0x50605a, vary=(7, .03, .05), line=.32, top=.30, finish=Finish('Rock'), polished=.62), tall=96., flat=1.05)
    for at, size in (((-150, 1216, 0), 40), ((30, 1226, 4), 56), ((-64, 1284, 108), 34), ((236, 1232, 6), 62), ((250, 1318, 236), 44)):
        reach.coral(model, rng, at, size)
    for foot, long in (((-186, 1240, 10), 118), ((-20, 1262, 90), 150), ((-8, 1282, 96), 120), ((120, 1240, 4), 190), ((132, 1262, 20), 150), ((330, 1270, 180), 210)):
        reach.kelp(model, rng, foot, long)


def of_abyss(model, rng):
    """Blocks as large as carts, left where the last of the builders let go."""
    ledge(model, rng, abyss.SLAB, abyss.ROCK, abyss.SOIL)
    cliff(model, rng, Stuff(0x465066, 0x50525f, vary=(6, .02, .04), line=.32, top=.28, finish=Finish('Rock')), tall=140., wide=150., cuts=6, lean=(-.5, -.2, .2))
    for x, y, z, half, turned in ((-150, 1236, 30, (40, 56, 32), 12), (30, 1246, 42, (48, 62, 44), -9), (34, 1262, 118, (40, 48, 34), 17), (220, 1240, 48, (54, 60, 50), 6), (226, 1268, 146, (46, 56, 50), -13)):
        mason.block(model, (x, y, z), half, abyss.WALL, rng, spin=(turned, rng.uniform(-3, 3), rng.uniform(-4, 4)), chips=2, hide=((0, 0, -1), (1, 0, 0)))


def of_void(model, rng):
    """Here the ground does end. It drifts away in pieces, each a little higher than the last."""
    for x, y, z, wide, high, tilt in ((-150, 1262, -26, 96, 120, 5), (40, 1296, 4, 132, 170, -4), (250, 1330, 40, 168, 230, 6), (430, 1420, 120, 180, 260, -7), (-60, 1470, 70, 120, 160, 9), (640, 1330, 260, 170, 240, 5), (560, 1560, 330, 190, 260, -8), (700, 1440, 470, 120, 170, 11)):
        void.island(model, rng, (x, y, z), wide, high, tilt=tilt, caps=3, dust=6)
    for at, long, wide in (((-120, 1230, 96), 92, 15), ((60, 1330, 214), 130, 20), ((330, 1290, 356), 170, 25), ((520, 1400, 540), 150, 22)):
        void.splinter(model, rng, at, (-.7, 1.), long, wide)


def piece(name, tier):
    model = Model(name)
    globals()["of_" + TIERS[tier]](model, np.random.default_rng(7400 + tier))
    return model
