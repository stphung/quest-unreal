"""The well: one shaft, one root, six tiers, cut open. The descent and the last awakening share it."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from stage import *  # noqa

s = reset(fog=(.014, 0x7f8fc4, 4, 60), sky=0x070a14, glow=.42)
H = 11.                         # Height of one tier in this compressed cutaway.
TIERS = [("THE SHALLOWS", "1"), ("THE WARRENS", "4"), ("THE HOLLOWS", "8"), ("THE SUNKEN REACH", "13"), ("THE ABYSS", "19"), ("THE VOID", "26")]
FLOOR = [-H * i for i in range(6)]
rng = random.Random(4)
groups = [[] for _ in TIERS]


class Tier:
    """Remember what belongs to a tier so distant ones can be skipped."""
    def __init__(self, i):
        self.i = i

    def __enter__(self):
        self.before = set(bpy.context.scene.collection.objects)
        return FLOOR[self.i]

    def __exit__(self, *_):
        groups[self.i] = [o for o in bpy.context.scene.collection.objects if o not in self.before]


def slab(mat, z, seed, name, number, trim):
    """The rock between two tiers, cut open, with the tier name on its face."""
    r = random.Random(seed)
    for side in (-1, 1):
        x = 3.5
        while x < 19:
            for k, (dz, y, w) in enumerate(((-.85, .1, 1.5), (-2.1, .5, 1.7), (-.7, 2.6, 1.6), (-1.6, 3.8, 1.7))):
                q = w * r.uniform(.8, 1.15)
                place(boulder(r.randrange(9), mat, level=3), (side * (x + r.uniform(-.2, .2)), y, z + dz + r.uniform(-.15, .15)),
                      (r.uniform(0, tau), r.uniform(0, tau), 0), (q, q * .8, q * .72))
            x += 1.5
        for i in range(4):
            block((.8, .7, .62), trim, .06, (side * 3.0, .2 + i * .72, z - .32 - .02 * i), (0, 0, r.uniform(-.05, .05)))
    if name:
        gold = own(emit(0xf2c26b, .55, "tier"))
        plate = block((5.6, .3, 1.05), trim, .07, (5.95, -1.25, z - 1.25))
        carve(name, (5.95, -1.43, z - 1.27), .52, gold)
        carve(number, (-6.2, -1.35, z - 1.25), 1.1, gold)
        block((1.7, .3, 1.5), trim, .07, (-6.2, -1.15, z - 1.25))


# 1 ── A garrison older than any war we know.
with Tier(0) as z:
    ST, DK = paint(0x4c5472, .88, top=0x7480a0, under=0x141826), paint(0x363d58, .9, top=0x566084)
    slab(paint(0x2c3044, .95, top=0x3f4763, under=0x0b0d16), z, 1, *TIERS[0], ST)
    flags(ST, -17, -2.9, -.4, 8.5, z, 2, 1.2)
    flags(ST, 2.9, 17, -.4, 8.5, z, 3, 1.2)
    masonry(DK, -18, 18, z, z + 8.4, 9, 4, .8, 1.6, hole=lambda x, q: any(hypot(x - c, max(0, q - z - 3)) < 2 for c in (-10.5, 10.5)))
    for c in (-10.5, 10.5):
        arch(ST, (c, 8.8, z), 4, 5, 1, 9, .8)
        light((c, 11.5, z + 2.5), 0x6f97ff, 700, 1, shadow=False)
    for c in (-5.6, 5.8, -15, 15):
        lathe([(0, .85), (.4, .85), (.5, .62), (7.2, .55), (7.5, .8), (8.2, .95)], ST, 12, (c, 7.2, z))
    t1 = [Torch((c, 6.1, z + 3.3), 420, size=1.05, seed=c) for c in (-5.6, 5.8)]
    banner((-7.9, 8.5, z + 6.8), 1.3, 3.1)
    banner((7.9, 8.5, z + 6.8), 1.3, 3.1)
    o1 = Outpost((-10.2, 3.6, z), 1.05)
    o1.grow(1)
    crate((7, 3, z), .9, .4), crate((7.9, 3.6, z), .8, 0), crate((7.4, 3.2, z + .9), .7, .9), barrel((9.2, 3.2, z), 1.2), sack((6.2, 2.4, z + .3), 1)
    g1 = Figure("Saboteur", (10.6, 2.2, z), 160, lift=.03)
    # They locked themselves in. Every bar is on this side.
    oak, bar = paint(0x4a3224, .88, top=0x6b4a30), paint(0x343845, .5, .7)
    for c in (-10.5, 10.5):
        for i in range(6):
            block((.62, .16, 5), oak, .04, (c - 1.6 + i * .64, 9.0, z + 2.3), seed=i % 4, wobble=.02)
        for q in (1.2, 2.7):
            block((4.6, .3, .42), bar, .06, (c, 8.5, z + q))
            for sx in (-1, 1):
                block((.36, .5, .8), bar, .05, (c + sx * 2.15, 8.45, z + q))
    for i in range(5):
        tube([(3.6 + i * .34, 7.9, z + .1), (3.75 + i * .34, 8.3, z + 3.2 + .12 * (i % 2))], .045, oak, 6)
        lathe([(0, .02), (.08, .11), (.5, .01)], bar, 4, (3.75 + i * .34, 8.3, z + 3.15 + .12 * (i % 2)))
    block((2.1, .2, .16), oak, .03, (4.4, 8.15, z + 2.1))
    light((-6, -3, z + 6), 0xffc490, 760, 4, "AREA", look=(-9, 4, z + 1), shadow=False)
    light((7, -3, z + 6), 0xa9c0ff, 640, 4, "AREA", look=(9, 4, z + 1), shadow=False)

# 2 ── Families lived in these tunnels. Something organic took hold.
with Tier(1) as z:
    EARTH, MOSS = paint(0x5a4338, .95, top=0x6f7a45, under=0x1a1014), paint(0x6a5138, .95, top=0x7e8c4b)
    slab(paint(0x35261f, .95, top=0x54502f, under=0x0d0808), z, 5, *TIERS[1], paint(0x665040, .9, top=0x86774e))
    cave(EARTH, -18, 18, z - .4, z + 8.5, 9.4, 6, 1.9, 1.6)
    flags(MOSS, -17, -2.9, -.4, 9, z, 7, 1.5)
    flags(MOSS, 2.9, 17, -.4, 9, z, 8, 1.5)
    pale = paint(0xb39a80, .85, top=0xd6c3a0)
    for i in range(17):
        x = rng.choice((-1, 1)) * rng.uniform(3.6, 16)
        y = rng.uniform(2, 8.5)
        a, b = V((x, y, z + 8.6)), V((x + rng.uniform(-2.4, 2.4), y + rng.uniform(-1, 1), z + rng.choice((-.2, 2.6, 4.4))))
        m = a.lerp(b, .5) + V((rng.uniform(-1.5, 1.5), 0, rng.uniform(-.5, .5)))
        pts = curve([a, a.lerp(m, .6) + V((.3, 0, 0)), m, b], 5)
        tube(pts, [rng.uniform(.1, .2) * (1.3 - .95 * k / len(pts)) for k in range(len(pts))], pale, 8)
    for i, (x, y, h) in enumerate(((-6, 3, 1.7), (-7.1, 4.4, 2.8), (-12.6, 3, 2.1), (-14, 5, 3.6), (6.2, 5.3, 2.4), (13, 4.6, 3.8), (14.4, 3, 1.9), (5.2, 2.2, 1.1), (-4.6, 1.8, .9))):
        toadstool((x, y, z), h, (0x2c9d8d, 0xb7446b, 0x3a7fae)[i % 3], (0x6bffdc, 0xffa0c4, 0x7ad9ff)[i % 3], i)
    for x, y, q, c in ((-7, 2.6, 1.6, 0x57ffd0), (-13.4, 3, 2.4, 0xff8fbb), (6, 3.6, 1.6, 0x57ffd0), (13.4, 3, 2.6, 0x7ad9ff)):
        light((x, y, z + q), c, 260, .5, shadow=False)
    # Homes first, burrow second. The dolls are still set out around the fire.
    door, frame_ = paint(0x6a7f55, .85, top=0x8ea06a), paint(0x5a3b28, .88, top=0x8a6040)
    for c, w in ((-9.8, 1.05), (-6.9, .8)):
        lathe([(0, w), (.06, w), (.1, w * .94)], door, 24, (c, 7.35, z + w + .15), (pi / 2, 0, 0))
        tube([(c + w * 1.06 * cos(a), 7.25, z + w + .15 + w * 1.06 * sin(a)) for a in np.linspace(0, tau, 33)], .12, frame_, 8, closed=False)
        place(boulder(2, paint(0xd7a03f, .4, .7, bump=0), level=2), (c + w * .55, 7.15, z + w + .1), size=.08)
    for c, q in ((-8.3, 2.5), (-11.6, 2.9)):
        block((.9, .1, .9), own(emit(0x2b1a10, .02, "dark window")), .02, (c, 7.35, z + q))
        for v in ((.95, .16, .1, 0), (.1, .16, .95, 0)):
            block(v[:3], frame_, .02, (c, 7.25, z + q))
    pit = V((-9.2, 1.7, z))
    for i in range(9):
        a = tau * i / 9
        place(boulder(i, paint(0x3a3230, .95, top=0x5c5048), level=2), pit + V((.62 * cos(a), .5 * sin(a), .06)), (i, i, 0), .17)
    rag = [paint(c, .9, bump=0) for c in (0xb7583f, 0x4f7f8a, 0xc79a4a, 0x7a5a8a)]
    straw = paint(0xcdb079, .9, bump=0)
    for i in range(7):
        a = tau * i / 7 + .2
        d = empty(pit + V((1.35 * cos(a), 1.05 * sin(a), 0)))
        lathe([(0, .13), (.05, .15), (.26, .06)], rag[i % 4], 8, parent=d)
        place(boulder(1, straw, level=2), (0, 0, .33), size=.095, parent=d)
        tube([(-.15, 0, .2), (.15, 0, .2)], .025, straw, 5, parent=d)
    o2 = Outpost((9.3, 4, z), 1.)
    o2.grow(1)
    light((0, -4, z + 6.5), 0xffd2a0, 900, 7, "AREA", look=(0, 5, z + 1), shadow=False)

# 3 ── Crystal, blackwater, and walls that pulse when blades are drawn.
with Tier(2) as z:
    COLD = paint(0x34405f, .8, top=0x55709a, under=0x0a0d18)
    slab(paint(0x1f2740, .9, top=0x354b70, under=0x070910), z, 9, *TIERS[2], paint(0x445174, .85, top=0x6a80ac))
    cave(COLD, -18, 18, z - .4, z + 8.5, 9.6, 10, 2., 1.8)
    flags(COLD, -17, -11.5, -.4, 9, z, 11, 1.4)
    flags(COLD, -5.6, -2.9, -.4, 9, z, 12, 1.4)
    flags(COLD, 2.9, 17, -.4, 9, z, 13, 1.4)
    pool = water(-11.7, -5.4, -1, 9.6, z - .45, 0x06212c)
    wood3 = paint(0x74492c, .84, top=0xa8774a)
    for i in range(15):
        u = i / 14
        block((.42, 1.7, .11), wood3, .025, (-11.7 + 6.3 * u, 2.6, z + .12 - .38 * sin(pi * u)), (0, .16 * cos(pi * u), 0), seed=i % 4, wobble=.02)
    for y in (1.75, 3.45):
        rope((-11.8, y, z + 1.2), (-5.3, y, z + 1.2), .42)
        for x in (-11.8, -5.3):
            tube([(x, y, z - .2), (x, y, z + 1.4)], .1, wood3, 8)
    violet, cyan = own(gemstone(0x7d58ff, .5)), own(gemstone(0x2fc4f5, .5))
    for i, (x, y, h, m, d) in enumerate(((5.6, 5, 2.4, cyan, 0), (7.4, 6.4, 4.3, violet, 0), (12.9, 4.4, 3.2, cyan, 0), (15, 6, 4.6, violet, 0), (-14, 6, 3.6, violet, 0), (-15.8, 3, 2.1, cyan, 0),
                                        (-7.6, 7.8, 2.8, cyan, 0), (4.8, 1.6, 1., violet, 0), (-9, 5, 2.6, violet, 1), (9.8, 5, 3., cyan, 1), (-13.4, 4, 2., cyan, 1))):
        spire((x, y, z + (8.4 if d else 0)), m, h, 6, i, down=bool(d))
    c3 = [light((x, y, z + q), c, 520, .6, shadow=False) for x, y, q, c in ((6.6, 3.4, 2.4, 0x59c8ff), (14, 3.4, 2.6, 0x9a7bff), (-14, 4, 2.6, 0x9a7bff), (-7.6, 5.4, 2.2, 0x59d8ff))]
    e3 = Figure("Scout", (11.2, 2.6, z), 180, ghost=0x6fe0ff)
    light((0, -4, z + 6), 0x9ec0ff, 620, 7, "AREA", look=(0, 5, z + 1), shadow=False)

# 4 ── A drowned court, still at its posts.
with Tier(3) as z:
    SEA = paint(0x2f5a5c, .7, top=0x55898a, under=0x071416, wet=.3)
    slab(paint(0x1b3437, .85, top=0x33595a, under=0x050c0d), z, 14, *TIERS[3], paint(0x47706c, .8, top=0x74a198))
    # The rust line marks how high the water comes.
    masonry(paint(0x274a4a, .7, top=0x4a7472, under=0x071416, wet=.3), -18, 18, z - .5, z + 2.5, 9.6, 15, 1., 2.1)
    masonry(paint(0x7a4a30, .85, top=0x9a6440, under=0x1a0e0a), -18, 18, z + 2.5, z + 3., 9.5, 16, .5, 2.1)
    masonry(SEA, -18, 18, z + 3., z + 8.4, 9.6, 17, 1., 2.1)
    for x in (-13, -4.4, 11.8):
        tube([(x + 1.1 * cos(a), 9.1, z + 5.6 + 1.1 * sin(a)) for a in np.linspace(0, tau, 41)], .06, emit(0x59f0d8, 1.6, "glyph"), 6, closed=False)
        tube([(x, 9.1, z + 6.7), (x, 9.1, z + 4.5), (x - .4, 9.1, z + 5.0), (x, 9.1, z + 4.5), (x + .4, 9.1, z + 5.0)], .06, emit(0x59f0d8, 1.6, "glyph"), 6)
    light((9.8, 7.5, z + 6.), 0x5affe4, 700, 1.2, shadow=False)
    for x in (-15.6, -10.6, -6.2, 5.2, 15.4):
        broken = x in (-10.6, 15.4)
        lathe([(-.6, 1.05), (0, 1.05), (.15, .78), (3.4 if broken else 7.4, .68), (3.5 if broken else 7.7, .5 if broken else .95), (3.55 if broken else 8.4, .3 if broken else 1.1)], SEA, 12, (x, 6.4, z - .3))
    pond = water(-18, 18, -1.6, 9.8, z + .95, 0x0a5a5c, .05, .4)
    for i, (x, y, a) in enumerate(((-13, 3.6, 0), (-10.4, 3.9, 0), (-7.8, 3.6, 0), (12.8, 4., 180))):
        d = Figure("DrownedGuard", (x, y, z - .1), a, 1.05, lift=.05)
        d.stand(1, i, 0)
        d.pitch("Head", 27).pitch("Chest", 9)
        d.apply()
    # The throne faces the drop, and so does everyone who guards it.
    Throne((10.6, 5.6, z - .1), 180, 1.28)
    king = Figure("DrownedKing", (10.3, 5.6, z + .1), 180, 1.4, lift=.08)
    king.stand(0, 0, 0)
    king.pitch("Body", 5).pitch("Chest", 13).pitch("Head", 31).pitch("BicepFar", 26).pitch("ElbowFar", 10)
    king.apply()
    o4 = light((-9, 0, z + 5.5), 0x7dffe6, 520, 2, "SPOT", look=(-10, 5, z), spot=80)
    light((4, -4, z + 6.5), 0x9ff0e6, 720, 7, "AREA", look=(2, 5, z + 1), shadow=False)

# 5 ── The stone knows you are coming. It built your outpost first.
with Tier(4) as z:
    NIGHT = paint(0x322a4e, .85, top=0x5b4b88, under=0x08060f)
    slab(paint(0x1d1830, .92, top=0x3a3060, under=0x05040a), z, 16, *TIERS[4], paint(0x4a3f70, .85, top=0x7a69ac))
    cave(NIGHT, -18, 18, z - .4, z + 8.5, 11.5, 17, 2.2, 2.)
    flags(NIGHT, -17, -2.9, -.4, 9, z, 18, 1.5, missing=.16)
    flags(NIGHT, 2.9, 17, -.4, 9, z, 19, 1.5, missing=.16)
    o5 = Outpost((-10, 4, z), 1.05)
    o5.grow(1)
    twin = Outpost((-10, 4, z + 8.6), 1.05)
    twin.grow(1)
    twin.root.rotation_euler = (pi, 0, 0)
    floaters = []
    for i in range(20):
        x, y, q = rng.choice((-1, 1)) * rng.uniform(4, 16), rng.uniform(1, 9), rng.uniform(2, 7.6)
        b = block((rng.uniform(.5, 1.5), rng.uniform(.5, 1.), rng.uniform(.4, .9)), NIGHT, .06, (x, y, z + q), (rng.uniform(-.5, .5), rng.uniform(-.5, .5), rng.uniform(0, 3)), seed=i % 5)
        floaters.append((b, z + q, i))
    arch(NIGHT, (10, 7, z), 4.6, 6, 1.1, 11, .9)
    slit = solid("Slit", [(8.2, 7.4, z), (11.8, 7.4, z), (11.8, 7.4, z + 4), (10, 7.4, z + 5.8), (8.2, 7.4, z + 4)], [(0, 1, 2, 3, 4)], own(emit(0x7a45ff, .42, "slit")), smooth=False)
    slit.data.materials[0].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0, 0, 0, 1)
    light((10, 5, z + 3), 0xa77dff, 900, 1, shadow=False)
    light((-4, 3, z + 5), 0x7b63ff, 420, 1, shadow=False)
    light((0, -4, z + 6.5), 0xb7a6ff, 640, 7, "AREA", look=(0, 5, z + 1), shadow=False)

# 6 ── No ground here in any physical sense.
with Tier(5) as z:
    STAR = paint(0x3a2f55, .8, top=0x8a6fb8, under=0x0a0714)
    isles = []
    for i, (x, y, q, k) in enumerate(((-9.5, 5, 0, 2.6), (-14.5, 9, 3, 1.7), (9.8, 6, -.8, 2.9), (15.5, 10, 2.8, 1.9), (-5.5, 11, 4.6, 1.1), (6.2, 12, 4.9, 1.3), (-12.5, 4, -4.4, 1.4), (12, 5, -5, 1.6))):
        g = empty((x, y, z + q))
        place(boulder(i % 9, STAR, squash=(1, .8, .62), level=4), (0, 0, -.55 * k), (0, 0, i), k, g)
        for j in range(5):
            place(boulder(j, STAR, level=2), (rng.uniform(-1, 1) * k, rng.uniform(-.6, .6) * k, -k * rng.uniform(1., 1.9)), (i, j, 0), k * rng.uniform(.1, .26), g)
        isles.append((g, z + q, i))
    o6 = Outpost((0, 0, 0), .95)
    o6.root.parent = isles[0][0]
    o6.root.location = (0, 0, .2)
    o6.grow(1)
    halo = own(emit(0xffb8f2, 5., "gate"))
    for r, w in ((5.4, .16), (4.6, .07), (6.3, .05)):
        tube([(r * cos(a) + .4, 26, z - 1.5 + r * sin(a)) for a in np.linspace(0, tau, 97)], w, halo, 8, closed=False)
    light((.4, 20, z - 1.5), 0xff9cf0, 9000, 4, shadow=False)
    light((-6, -2, z + 5), 0xc9a4ff, 500, 3, shadow=False)
    light((7, -2, z + 4), 0xff9ce4, 420, 3, shadow=False)
    stars = Motes(650, ((-42, 14, z - 26), (42, 48, z + 9)), 0xfff0ff, .045, 5., (0, 0, 0), 3, .02)

# The one thing that never changes.
BARK = bark(0x54423f, 0xff5a2c)
pts = [(3.9 + .75 * sin(k * 1.05), 5.6 + .5 * cos(k * .8), 13 - k * 4.4) for k in range(20)]
root(pts, [1.45, 1.35, 1.25, 1.2, 1.1, .95, .8], BARK, 5, 6.5, 2, 9, 64)
for i, k in enumerate((2, 4, 6, 9, 11, 14)):
    p = V(pts[k])
    d = -1 if i % 2 else 1
    root([p, p + V((1.6 * d, .8, -.9)), p + V((3.4 * d, 1.7, -.7)), p + V((5.6 * d, 2.4, -2.4))], [.55, .4, .27, .08], BARK, 3, .6, i, 8, 30)



def along(z):
    """Centre of the root at a height."""
    for a, b in zip(pts, pts[1:]):
        if b[2] <= z <= a[2]:
            return V(a).lerp(V(b), (a[2] - z) / (a[2] - b[2]))
    return V(pts[0] if z > pts[0][2] else pts[-1])


veil = s.world.node_tree.nodes["Volume Scatter"]
FOG = [(0x7f8fc4, .013), (0x8ab08a, .016), (0x6a93d6, .017), (0x4fc0b8, .021), (0x7d63d0, .018), (0x9a6fc0, .008)]
AIR = [0xffdcb0, 0xb8ffd8, 0xa8d8ff, 0xbffff2, 0xcbb4ff, 0xffd8ff]
dust = Motes(210, ((-13, -5, -9), (13, 9, 9)), 0xffdcb0, .013, 2.6, (0, 0, .16), 6)


def live(t, z):
    """Everything in the well that moves by itself, plus the air at height z."""
    for i, tier in enumerate(groups):
        off = not (FLOOR[i] - 12 < z < FLOOR[i] + 19)
        for o in tier:
            if o.hide_render != off:
                o.hide_render = off
    level = clamp(-(z - 5) / H, 0, 4.999)
    a, b, w = int(level), int(level) + 1, ease(.25, .85, level % 1)
    veil.inputs["Color"].default_value = (*V(rgb(FOG[a][0])).lerp(V(rgb(FOG[b][0])), w), 1)
    veil.inputs["Density"].default_value = lerp(FOG[a][1], FOG[b][1], w)
    dust.mat.node_tree.nodes["Principled BSDF"].inputs["Emission Color"].default_value = (*V(rgb(AIR[a])).lerp(V(rgb(AIR[b])), w), 1)
    dust.obj.location.z = z
    dust.update(t)
    stars.update(t)
    for x in t1:
        x.update(t)
    g1.stand(t, 3).apply()
    # An Echo keeps to its round.
    u = (t / 7) % 1
    way = 1 - abs(2 * u - 1)
    e3.root.location.x = lerp(9.2, 13.6, way)
    e3.face(0 if u < .5 else 180)
    e3.walk(t, .85, 20).apply()
    tide(pool, t)
    tide(pond, t)
    for m, c in ((violet, 0.), (cyan, 1.3)):
        power(m, .55 + .3 * sin(t * 2.6 + c))
    for i, l in enumerate(c3):
        l.data.energy = 520 * (1 + .3 * sin(t * 2.6 + i))
    for b, h, i in floaters:
        b.location.z = h + .22 * sin(t * .7 + i)
        b.rotation_euler.z = i + t * .12
    for g, h, i in isles:
        g.location.z = h + .25 * sin(t * .55 + i * 1.3)
        g.rotation_euler.z = .06 * sin(t * .3 + i)
