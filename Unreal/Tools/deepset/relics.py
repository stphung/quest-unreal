"""What the company breaks and what it finds: seals, cores, and the uncut rock below."""
import numpy as np

from fabrics import Fabric, Finish

from . import mason, noise, root, works
from .kit import Clay, Model, linear, mix
from .mason import Stuff, Textile

BORE, DEEP = 128., 90.   # A seal fills the shaft.
WEDGES, HUB, REACH = 7, 46., 84.
TIERS = ("shallows", "warrens", "hollows", "reach", "abyss", "void")


def _light(color, dark=.16):
    """Something with fire in it. The game says what color it has and how hot it is."""
    c = mason.srgb(color) * dark + np.array((.05, .03, .05))
    return Stuff(int(round(c[0] * 255)) << 16 | int(round(c[1] * 255)) << 8 | int(round(c[2] * 255)), rough=.35, wear=.3, line=.2, top=.1, mottle=.02, vary=(2, .02, .02), ember=1.)


def home(index):
    """The middle of a shard, seen from the middle of the shaft at floor level. Descent.cpp knows the same places."""
    if not index:
        return np.array([0., 0., -50.])
    a = np.pi + 2 * np.pi * (index - 1) / WEDGES
    return np.array([np.cos(a) * REACH, np.sin(a) * REACH, -50.])


class _Lid:
    """The eight stones of a seal. Whatever lies on one of them breaks away with it."""
    def __init__(self, tier):
        self.rng = rng = np.random.default_rng(3100 + tier)
        self.parts = [Model(str(i)) for i in range(WEDGES + 1)]
        # The front stone looks straight at the viewer. The joints between the others wander.
        half = np.pi / WEDGES
        self.cuts = [np.pi - half + 2 * half * i + (rng.uniform(-.11, .11) if i > 1 else 0) for i in range(WEDGES)]
        self.cuts.append(self.cuts[0] + 2 * np.pi)

    def at(self, angle):
        a = (angle - self.cuts[0]) % (2 * np.pi) + self.cuts[0]
        for i in range(WEDGES):
            if a <= self.cuts[i + 1]:
                return self.parts[i + 1]
        return self.parts[1]

    def stones(self, stuff, *, low=-DEEP - 5, high=-6, gap=.022, r=BORE, hub=None, hub_high=0., courses=1, **how):
        rng = self.rng
        n = WEDGES
        for i in range(n):
            a0, a1 = self.cuts[i] + gap, self.cuts[i + 1] - gap
            tall = np.linspace(low, high, courses + 1)
            for z0, z1 in zip(tall, tall[1:]):
                lift = rng.uniform(-2, 2) if z1 == tall[-1] else 0
                push = rng.uniform(-3, 0) if courses > 1 else 0
                outer = [(np.cos(a) * (r + push), np.sin(a) * (r + push)) for a in np.linspace(a0, a1, 5)]
                inner = [(np.cos(a) * (HUB + 3), np.sin(a) * (HUB + 3)) for a in (a0 + .03, a1 - .03)]
                corners = [(x, y, z) for x, y in outer + inner for z in (z0 + (1.3 if z0 > low else 0), z1 + lift)]
                mason.hull(self.parts[i + 1], corners, stuff, rng, hide=((0, 0, -1),), **how)
        corners = [(np.cos(a) * HUB, np.sin(a) * HUB, z) for a in self.cuts[:-1] for z in (low, high + hub_high)]
        mason.hull(self.parts[0], corners, hub or stuff, rng, hide=((0, 0, -1),), **how)

    def hoop(self, z, tall, thick, stuff, *, r=BORE, pins=None, top=False, ember=False):
        """A band around the lid. Each stone keeps its piece of it."""
        rng = self.rng
        for i in range(WEDGES):
            a0, a1 = self.cuts[i] + .012, self.cuts[i + 1] - .012
            steps = np.linspace(a0, a1, 6)
            for b0, b1 in zip(steps, steps[1:]):
                q = (r - 1.5, r + thick)
                corners = [(np.cos(a) * k, np.sin(a) * k, zz) for a in (b0, b1) for k in q for zz in (z - tall / 2, z + tall / 2)]
                mason.hull(self.parts[i + 1], corners, stuff, rng, bevel=1.3, inset=0, grain=0, chips=0, hide=(), wonky=(0, 0, 0), tone=mason.srgb(stuff.base) * rng.uniform(.96, 1.04))
            if pins is not None:
                for a in (steps[1], (steps[2] + steps[3]) / 2, steps[4]):
                    self.boss((np.cos(a) * (r + thick), np.sin(a) * (r + thick), z), a, min(6., tall * .32), pins)

    def boss(self, at, angle, size, stuff, sides=8):
        """A round nail head that looks out of the side."""
        way = np.array([np.cos(angle), np.sin(angle), 0.])
        made = Model('')
        mason.lathe(made, (0, 0, 0), [(size, -1.5, 0), (size, size * .18, .5), (size * .62, size * .52, 1), (0, size * .62, 0)], stuff, self.rng, sides=sides)
        side = np.array([-way[1], way[0], 0])
        turn = np.stack([side, np.array([0, 0, 1.]), way], 1).astype(np.float32)
        self.at(angle).merge(made, lambda p, n: (p @ turn.T + np.asarray(at, np.float32), n @ turn.T))

    def seams(self, stuff, *, z=-8., wide=3.2, r=BORE, front=True):
        """What burns in the joints. It shows more and more while the seal gives way."""
        rng = self.rng
        for i in range(WEDGES):
            a = self.cuts[i]
            part = self.parts[i + 1]
            way = np.array([np.cos(a), np.sin(a)])
            part_line = [(*(way * q), z + (0 if q < r - 4 else -2)) for q in np.linspace(HUB, r - 3, 6)]
            works.tube(part, part_line, wide, stuff, rng, sides=5)
            if front:
                works.tube(part, [(*(way * (r - 4)), zz) for zz in np.linspace(z, -DEEP - 4, 6)], wide, stuff, rng, sides=5)

    def finish(self, name):
        out = []
        for i, part in enumerate(self.parts):
            part.name = f'{name}{i}'
            part.parts['point'] = [q - home(i).astype(np.float32) for q in part.parts['point']]
            out.append(part)
        return out


def _on_side(lid, angle, z, r=BORE):
    return np.array([np.cos(angle) * r, np.sin(angle) * r, z])


def _shallows(lid, rng):
    stone = Stuff(0x7d7466, 0x8d7a62, vary=(6, .03, .05), line=.34, top=.32, finish=Finish('Stone'))
    iron = Stuff(0x3d404c, line=.7, vary=(3, .02, .02), finish=Finish('Iron'))
    brass = Stuff(0xb08038, line=.6, vary=(2, .02, .02), finish=Finish('Bronze'))
    lid.stones(stone, high=-8, courses=2, bevel=4.5, chips=1, hub_high=5)
    lid.hoop(-24, 13, 4, iron, pins=brass)
    lid.hoop(-74, 13, 4, iron, pins=brass)
    lid.seams(_light(0xffa050))
    # The company's own sign: down.
    front = lid.parts[1]
    _medal(front, (-BORE - 3, 0, -49), 25, brass, Stuff(0x34384a, line=.5, finish=Finish('Stone')), rng)


def _medal(model, at, size, metal, back, rng):
    """A disc on the front, with an arrow that points down."""
    made = Model('')
    mason.lathe(made, (0, 0, 0), [(size, -3, 0), (size * 1.02, 1.5, .4), (size * .96, 5, 1), (size * .80, 5, .8), (size * .76, 2.2, 0), (0, 2.2, 0)], back, rng, sides=22)
    turn = np.array([[0, 0, -1.], [-1, 0, 0], [0, 1, 0]], np.float32)  # Its top looks at the viewer.
    model.merge(made, lambda p, n: (p @ turn.T + np.asarray(at, np.float32), n @ turn.T))
    x, y, z = at
    s = size
    mason.hull(model, [(x - q, y + u * s * .13, z + v * s) for q in (0, 7) for u in (-1, 1) for v in (-.05, .60)], metal, rng, bevel=1.6, inset=0, grain=0, chips=0, hide=((1, 0, 0),), wonky=(0, 0, 0))
    mason.hull(model, [(x - q, y + u * s, z + v * s) for q in (0, 7) for u, v in ((-.44, .06), (.44, .06), (0, -.60), (-.40, -.04), (.40, -.04))], metal, rng, bevel=1.6, inset=0, grain=0, chips=0,
               hide=((1, 0, 0),), wonky=(0, 0, 0))


def _warrens(lid, rng):
    """A round door that somebody laid flat and shut."""
    green = Stuff(0x5d7a3a, 0x6f8a44, vary=(7, .05, .06), line=.38, top=.24, finish=Finish('Wood'))
    rim = Stuff(0x7a5636, vary=(4, .04, .05), line=.4, finish=Finish('Wood'))
    brass = Stuff(0xc08a3c, line=.6, vary=(2, .02, .02), finish=Finish('Bronze'))
    iron = Stuff(0x43404a, line=.6, vary=(3, .02, .02), finish=Finish('Iron'))
    lid.stones(rim.along('y'), high=-16, r=BORE - 9, bevel=3.4, chips=0, hub=brass, hub_high=12)
    # Staves on its side, planks on its face.
    n = 42
    for i in range(n):
        a = 2 * np.pi * (i + .5) / n
        w = np.pi / n * .93
        high = -8 + rng.uniform(-2.5, 1.5)
        corners = [(np.cos(b) * q, np.sin(b) * q, z) for b in (a - w, a + w) for q in (BORE - 12, BORE - 2 + rng.uniform(-1.5, 1.5)) for z in (-DEEP - 4, high)]
        mason.hull(lid.at(a), corners, green if i % 3 else rim, rng, bevel=1.7, inset=0, grain=24, chips=0, hide=((0, 0, -1),), wonky=(0, 0, .01))
    lid.hoop(-26, 12, 3.4, iron, pins=brass)
    lid.hoop(-78, 12, 3.4, iron, pins=brass)
    lid.seams(_light(0xffb84a), z=-14)
    front = lid.parts[1]
    # A knob in the middle, as on every door down here, and a heart cut into the wood.
    made = Model('')
    mason.lathe(made, (0, 0, 0), [(15, 0, 0), (16, 3, 1), (7, 5, .2), (6, 10, 0), (12, 14, .3), (13.5, 20, .4), (10, 25, 1), (0, 27, 0)], brass, rng, sides=16)
    turn = np.array([[0, 0, -1.], [-1, 0, 0], [0, 1, 0]], np.float32)
    front.merge(made, lambda p, m: (p @ turn.T + np.array([-BORE + 1, 0, -50], np.float32), m @ turn.T))
    for i in range(11):
        a = rng.uniform(0, 2 * np.pi)
        moss = Stuff(0x7d8c40, 0x93a04c, vary=(9, .05, .06), line=.1, finish=Finish('Grass'))
        mason.rock(lid.at(a), (*(np.array([np.cos(a), np.sin(a)]) * rng.uniform(88, 118)), -7), (rng.uniform(9, 19), rng.uniform(9, 19), 5), moss, rng, cuts=9, bevel=2)


def _hollows(lid, rng):
    stone = Stuff(0x5f5a86, 0x7a6aa8, vary=(8, .05, .05), line=.36, top=.24, finish=Finish('Stone'))
    gem = Stuff(0x8a6ae0, 0x5fb0e8, wear=.25, vary=(14, .07, .07), line=.55, top=.22, ember=.42, finish=Finish('Crystal'))
    lid.stones(stone, high=-10, bevel=7, chips=2, hub_high=3, courses=1)
    lid.seams(_light(0xa080ff), wide=4)
    # It grew shut. Crystals hold the stones together.
    for i in range(30):
        a = np.pi + (i - 14.5) / 15 * np.pi * .98 + rng.uniform(-.05, .05)
        near = abs(a - np.pi) / np.pi
        long = rng.uniform(24, 52) * (1.12 - .5 * near)
        foot = np.array([np.cos(a), np.sin(a), 0]) * (BORE - 13) + (0, 0, rng.uniform(-80, -12))
        way = np.array([np.cos(a) * 1.0, np.sin(a) * 1.0, (foot[2] + 52) / 46 + rng.uniform(-.3, .5)])
        mason.crystal(lid.at(a), foot, way, long * rng.uniform(.19, .27), long, gem, rng, sides=int(rng.integers(5, 7)))
    for i in range(12):
        a, q = rng.uniform(0, 2 * np.pi), rng.uniform(20, 112)
        mason.crystal(lid.at(a) if q > HUB else lid.parts[0], (np.cos(a) * q, np.sin(a) * q, -14), (np.cos(a) * .4, np.sin(a) * .4, 1), rng.uniform(4, 8), rng.uniform(14, 30), gem, rng, sides=5)


def _reach(lid, rng):
    stone = Stuff(0x5b7d76, 0x6d9184, vary=(6, .04, .05), line=.36, top=.28, finish=Finish('Stone'))
    bronze = Stuff(0x9a7a3e, 0x4f9a86, line=.6, vary=(3, .03, .03), often=.25, finish=Finish('Bronze'))
    lid.stones(stone, high=-10, bevel=4, chips=1, hub=bronze, hub_high=6)
    # Fluted like the columns of the kingdom.
    n = 32
    for i in range(n):
        a = 2 * np.pi * (i + .5) / n
        works.tube(lid.at(a), [(np.cos(a) * (BORE - 1), np.sin(a) * (BORE - 1), z) for z in (-80, -68, -36, -24)], [4.5, 6.6, 6.6, 4.5], stone, rng, sides=7)
    lid.hoop(-15, 12, 7, bronze)
    lid.hoop(-86, 10, 7, bronze)
    lid.seams(_light(0x60ffe0))
    front = lid.parts[1]
    _medal(front, (-BORE - 6, 0, -51), 29, bronze, Stuff(0x2f5a58, line=.4, finish=Finish('Stone')), rng)
    for k in range(12):
        a = 2 * np.pi * k / 12
        u, v = np.cos(a), np.sin(a)
        mason.hull(front, [(-BORE - q, u * r + s * v * w, -51 + v * r - s * u * w) for q in (4, 10) for r, w in ((31, 3.4), (43, .6)) for s in (-1, 1)], bronze, rng, bevel=.8, inset=0, grain=0, chips=0, hide=((1, 0, 0),), wonky=(0, 0, 0))
    coral = Stuff(0xd07a5c, 0xe0a070, vary=(8, .06, .06), finish=Finish('Bone'))
    for i in range(16):
        a = np.pi + rng.uniform(-1.3, 1.3)
        mason.lathe(lid.at(a), _on_side(lid, a, rng.uniform(-88, -58), BORE + 2), [(5, -2, 0), (5.4, 1, .3), (3, 5, 1), (1.6, 3, 0)], coral if i % 4 == 0 else Stuff(0xb8c4b0, finish=Finish('Bone')), rng, sides=7)


def _abyss(lid, rng):
    """A vault. Whoever closed it meant it."""
    iron = Stuff(0x3a4258, 0x4a5570, line=.75, vary=(5, .03, .035), top=.3, finish=Finish('Iron'))
    edge = Stuff(0x59637c, line=.7, vary=(3, .02, .03), finish=Finish('Iron'))
    bone = Stuff(0xc8c0a8, line=.4, vary=(4, .03, .04), finish=Finish('Bone'))
    lid.stones(iron, high=-10, bevel=3, chips=0, hub=edge, hub_high=8, courses=3)
    for z in (-13, -50, -88):
        lid.hoop(z, 9, 6, edge, pins=bone if z == -50 else edge)
    lid.seams(_light(0x90d0ff), wide=2.6)
    front = lid.parts[1]
    # The wheel that nobody turned again.
    x, z = -BORE - 24, -50
    ring = [(x, np.cos(a) * 29, z + np.sin(a) * 29) for a in np.linspace(0, 2 * np.pi, 25)]
    works.tube(front, ring, 4.2, edge, rng, sides=8)
    for k in range(5):
        a = 2 * np.pi * k / 5 + .3
        works.tube(front, [(x + 2, 0, z), (x, np.cos(a) * 41, z + np.sin(a) * 41)], [3.4, 2.4], edge, rng, sides=7)
        mason.lathe(front, (x, np.cos(a) * 42, z + np.sin(a) * 42 - 4), [(0, 0, 0), (4.6, 1.5, 0), (5.2, 4, .4), (4, 7, 1), (0, 8.4, 0)], bone, rng, sides=9)
    works.tube(front, [(-BORE + 2, 0, z), (x - 6, 0, z)], [9, 8], iron, rng, sides=10)
    for s in (-1, 1):
        a = np.pi + s * .62
        for k in range(3):
            b = a + s * k * .24
            mason.block(lid.at(b), _on_side(lid, b, -50, BORE + 7), (5, 9, 21), iron, rng, spin=(np.degrees(b), 0, 0), bevel=2, inset=0, grain=0)


def _void(lid, rng):
    """It never touches itself. Only the pull between the stones holds it."""
    pale = Stuff(0xa892b8, 0xc8a8c8, vary=(8, .04, .05), line=.4, top=.30, finish=Finish('Stone'), polished=.6)
    dark = Stuff(0x4a3462, 0x5c3f70, vary=(8, .05, .05), line=.4, finish=Finish('Stone'))
    gold = Stuff(0xd8a868, line=.6, finish=Finish('Gold'))
    lid.stones(pale, high=-10, gap=.06, r=BORE - 4, bevel=5, chips=1, hub=dark, hub_high=10, courses=2)
    lid.seams(_light(0xff80d8), wide=6.5, z=-16)
    lid.hoop(-50, 4, 3, gold, r=BORE - 2)
    front = lid.parts[1]
    # An eye, closed.
    x = -BORE - 2
    for s in (-1, 1):
        t = np.linspace(-1, 1, 13)
        works.tube(front, [(x - 4 * (1 - u * u), u * 36, -50 + s * 15 * (1 - u * u)) for u in t], 3.4, gold, rng, sides=7)
    works.tube(front, [(x - 6 * (1 - u * u), u * 34, -51 - 4 * (1 - u * u)) for u in np.linspace(-1, 1, 13)], 2.6, _light(0xff80d8), rng, sides=6)
    for k in range(5):
        u = -.62 + .31 * k
        works.tube(front, [(x - 6 * (1 - u * u), u * 34, -54 - 4 * (1 - u * u)), (x - 9 * (1 - u * u), u * 44, -73 - 5 * (1 - u * u))], [2.2, .6], gold, rng, sides=5)


LIDS = (_shallows, _warrens, _hollows, _reach, _abyss, _void)
_made = {}


def seal(name, tier, index):
    """One of the eight stones of a region's seal, around its own middle."""
    if tier not in _made:
        lid = _Lid(tier)
        LIDS[tier](lid, lid.rng)
        _made[tier] = lid.finish('')
    part = _made[tier][index]
    part.name = name
    return part


# ── The six cores ──────────────────────────────────────────────────────────
HUES = {3: 0xe8523f, 7: 0x63cbe0, 12: 0xa877e8, 18: 0xffc04d, 25: 0x63d9ad, 30: 0xf384cb}
BARK = 0


def _setting(made, rng, wide, layer):
    """The root holds a core like a ring holds its stone: a crust of rock behind it, and claws that reach over its edge.

    The middle of the core is at 0, 0, 0.
    """
    hot = mason.srgb(HUES[layer])
    crust = Stuff(0x4a3f48, 0x5a4a50, vary=(8, .04, .05), line=.42, top=.26, finish=Finish('Rock'))
    for ring, (n, q, x, size) in enumerate(((13, 1.10, 14, 25), (11, .72, 34, 24))):
        for i in range(n):
            a = 2 * np.pi * (i + .5 * ring) / n + rng.uniform(-.1, .1)
            c, s = np.cos(a), np.sin(a)
            r = wide * q * rng.uniform(.96, 1.08)
            tone = crust.draw(rng)
            tone = tone * .8 + hot * .12 if ring else tone
            mason.rock(made, (x + rng.uniform(-5, 5), c * r, s * r), size * rng.uniform(.85, 1.2) * np.array([1.1, 1, 1]), crust, rng, cuts=10, lean=(-.8, c * .6, s * .6), bevel=2.6, hide=((1, 0, 0),), tone=tone)
    clay = Clay((-74, -150, -160), (90, 150, 160), 3.)
    n = 7
    for i in range(n):
        a = 2 * np.pi * i / n + .32 + rng.uniform(-.12, .12)
        c, s = np.cos(a), np.sin(a)
        r, t = rng.uniform(15, 20), rng.uniform(-9, 9)
        line = [(66, c * wide * .5, s * wide * .5), (44, c * wide * 1.22, s * wide * 1.22), (6, c * wide * 1.46 - s * t, s * wide * 1.46 + c * t), (-32, c * wide * 1.24 - s * t * 2, s * wide * 1.24 + c * t * 2),
                (-44, c * wide * .92 - s * t * 2.6, s * wide * .92 + c * t * 2.6)]
        root.limb(clay, rng, line, r, 3.2, 1000 * BARK + i, 7, 3.4)

    def shade(p, n_, dye, part, edge, cavity):
        return mix(dye, linear(HUES[layer]) * .4, .45 * np.clip(1.5 - np.linalg.norm(p[:, 1:], axis=1) / wide, 0, 1))
    p = made.clay(clay, {BARK: root.BARK_PAINTS[root.BARK]}, shade=shade)
    c, d, _ = noise.cells(p * .034, 40 + layer)
    made.parts['ember'][-1] = np.clip(np.clip(1 - (d - c) / .07, 0, 1) * np.clip(1.9 - np.linalg.norm(p[:, 1:], axis=1) / wide, 0, 1), 0, .7).astype(np.float32)


def _glass(color, odd=None, ember=.5, **how):
    return Stuff(color, odd, **{**dict(finish=Finish('Crystal'), polished=.2, wear=.2, vary=(7, .06, .07), line=.5, top=.16, mottle=.03, ember=ember), **how})


def _star(made, rng, stuff, hot, n, long, thick, *, x=16, spread=1.25, inner=0.):
    """Crystals that burst from one point, the longest in the middle."""
    for i in range(n):
        a = i * 2.39996 + rng.uniform(-.15, .15)
        q = inner + (1 - inner) * np.sqrt((i + .5) / n)
        c, s = np.cos(a), np.sin(a)
        way = np.array([-1.25 + .75 * q, c * q * spread, s * q * spread])
        size = long * (1.05 - .38 * q) * rng.uniform(.82, 1.18)
        mason.crystal(made, (x - 4 * q, c * q * 22, s * q * 22), way, size * thick * rng.uniform(.85, 1.2), size, hot if i < max(1, n // 6) else stuff, rng, sides=int(rng.integers(5, 7)))


def _fault(made, rng):
    """Red Fault: a burst of splinters. Nothing down here is as angry."""
    _star(made, rng, _glass(0xc83a30, 0xff8a50, .42), _glass(0xff7a48, None, .95), 25, 92, .145)


def _mirror(made, rng):
    """Mirror Scar: one round mirror, broken across, and every piece still shows something."""
    glass = Stuff(0xb8e8f0, 0x7fc0d8, wear=.0, line=.45, top=.05, vary=(8, .08, .08), mottle=.05, ember=.16, finish=Finish('Crystal'), polished=.12)
    frame, hot = Stuff(0x8fb4c4, line=.7, finish=Finish('Steel')), _glass(0x9ff4ff, None, 1.)
    n = 9
    knot = np.array([19., -17.])
    cuts = np.sort(2 * np.pi * (np.arange(n) + rng.uniform(-.28, .28, n)) / n)
    r = 59
    for i in range(n):
        a0, a1 = cuts[i], cuts[(i + 1) % n] + (2 * np.pi if i == n - 1 else 0)
        edge = [knot * .0 + r * np.array([np.cos(a), np.sin(a)]) for a in np.linspace(a0, a1, 4)]
        tilt = rng.uniform(-.24, .24, 2)
        middle = (knot + edge[1] + edge[2]) / 3
        pieces = []
        for q in (knot, *edge):
            q = middle + (q - middle) * .93
            lift = (q - middle) @ tilt
            pieces += [(-8 + lift, *q), (2 + lift, *q)]
        mason.hull(made, pieces, glass, rng, bevel=1.6, inset=0, grain=17, chips=0, hide=())
        works.tube(made, [(1, *(knot + (edge[0] - knot) * t)) for t in np.linspace(0, 1, 5)], [4.4, 3.6, 3, 2.6, 2], hot, rng, sides=5)
    t = np.linspace(0, 2 * np.pi, 37)
    works.tube(made, [(-3, 64 * np.cos(a), 64 * np.sin(a)) for a in t], 4.6, frame, rng, sides=8)
    for i in range(12):
        a = 2 * np.pi * i / 12 + .26
        mason.crystal(made, (-1, 64 * np.cos(a), 64 * np.sin(a)), (-.5, np.cos(a), np.sin(a)), 5.4 if i % 3 else 8, 17 if i % 3 else 38, _glass(0x9fe4f4, 0x63cbe0, .35), rng, sides=5)


def _mouth(made, rng):
    """Black Mouth: a stone without light, with teeth all around, and one spark that it swallowed."""
    tooth = Stuff(0x43335f, 0x7a5cb0, wear=.2, line=.8, top=.2, vary=(8, .06, .05), ember=.05, finish=Finish('Crystal'))
    black, hot = Stuff(0x120c1c, line=.7, vary=(6, .02, .02), mottle=.02, finish=Finish('Crystal'), polished=.12), _glass(0xb48aff, None, 1.)
    for ring, (n, r, x, long) in enumerate(((15, 60, 6, 52), (12, 45, 12, 36))):
        for i in range(n):
            a = 2 * np.pi * (i + .5 * ring) / n
            c, s = np.cos(a), np.sin(a)
            foot = np.array([x, c * r, s * r])
            way = np.array([-.95, -c * .55, -s * .55]) if ring else np.array([-.8, c * .75, s * .75])
            mason.crystal(made, foot, way, (9.5 - 2 * ring) * rng.uniform(.85, 1.15), long * rng.uniform(.8, 1.25), tooth, rng, sides=5)
    mason.rock(made, (6, 0, 0), (30, 34, 34), black, rng, cuts=16, bevel=2, hide=((1, 0, 0),))
    # What it swallowed still burns, seen through the cracks.
    for i in range(6):
        a = 2 * np.pi * i / 6 + rng.uniform(-.25, .25)
        points = [(-27, 0, 0), (-25, np.cos(a) * 12, np.sin(a) * 12), (-15, np.cos(a + .25) * 25, np.sin(a + .25) * 25), (0, np.cos(a + .1) * 37, np.sin(a + .1) * 37)]
        works.tube(made, points, [4, 3, 2.4, 1.4], hot, rng, sides=5)
    mason.crystal(made, (-18, 0, 0), (-1, .1, .15), 9, 30, hot, rng, sides=6)


def _throne(made, rng):
    """Hollow Throne: a crown that still waits, and the light of a head that is not there."""
    gold = Stuff(0xe8a838, 0xffd27a, line=.8, top=.25, vary=(4, .04, .05), finish=Finish('Gold'))
    amber, gem = _glass(0xffb840, 0xffe08a, .9), _glass(0xff8a3a, None, .6)
    t = np.linspace(0, 2 * np.pi, 37)
    for z, r, thick in ((-34, 50, 5.5), (-20, 48, 3.4), (-44, 51, 3.4)):
        works.tube(made, [(-6 - r * .62 * np.cos(a), r * np.sin(a), z) for a in t], thick, gold, rng, sides=8)
    n = 9
    for i in range(n):
        a = 2 * np.pi * i / n
        c, s = np.cos(a), np.sin(a)
        high = 52 + (30 if i == 0 else 14 * (i % 2)) + rng.uniform(-3, 3)
        at = np.array([-6 - 50 * .62 * c, 50 * s, -32])
        side = np.array([.62 * s, c, 0]) / np.hypot(.62 * s, c)
        out = np.array([-c, s, 0])
        flat = [at + side * w + (0, 0, z) for w, z in ((-13, 0), (13, 0), (-6, high * .45), (6, high * .45))] + [at + out * 7 + (0, 0, high)]
        mason.hull(made, [q + out * d for q in flat for d in (-2.4, 2.4)], gold, rng, bevel=1.4, inset=0, grain=18, chips=0, hide=())
        mason.lathe(made, at + out * 7 + (0, 0, high - 3), [(0, 0, 0), (5, 3, 0), (5.6, 6, .4), (3.6, 10, 1), (0, 11.4, 0)], gem, rng, sides=9)
        mason.crystal(made, at + out * 1.5 + (0, 0, -3), out, 5.4, 9, gem, rng, sides=6)
    mason.lathe(made, (-4, 0, 12), [(0, -27, 0), (12, -24, 0), (21.5, -13, 0), (24.5, 0, 0), (21.5, 13, 0), (12, 24, 0), (0, 27, 0)], amber, rng, sides=18)
    for i in range(12):
        a = 2 * np.pi * i / 12 + .2
        mason.crystal(made, (16, np.cos(a) * 40, np.sin(a) * 40), (-.35, np.cos(a), np.sin(a)), 6, rng.uniform(30, 46), amber, rng, sides=5)


def _wail(made, rng):
    """Wailing Reach: a fan of pipes that the wind plays."""
    pipe, lip = Stuff(0x5fa890, 0x4f8f8a, line=.6, vary=(7, .05, .05), finish=Finish('Bronze')), Stuff(0xe0e8c8, line=.5, finish=Finish('Bone'))
    hot = _glass(0x7ff0c8, None, 1.)
    n = 9
    for i in range(n):
        u = (i - (n - 1) / 2) / ((n - 1) / 2)
        a = u * 1.15
        long = (112 - 34 * abs(u)) * (1. if i % 2 == 0 else .82)
        r = 9 - 2.4 * abs(u)
        way = np.array([-.12, np.sin(a), np.cos(a)])
        foot = np.array([4 - 12 * (1 - abs(u)), u * 14, -52.])
        works.tube(made, [foot + way * long * t for t in (0, .3, .7, .92, 1.)], [r * .62, r * .85, r, r * 1.04, r * 1.32], pipe, rng, sides=10)
        end = foot + way * long
        mason.lathe(made, end, [(r * 1.0, -3, 0), (r * 1.55, -1, .2), (r * 1.6, 2.4, 1), (r * .95, 3, .3), (r * .7, -5, 0), (0, -6, 0)], lip, rng, sides=12)
        mason.lathe(made, end - (0, 0, 2.6), [(r * .86, 0, 0), (0, 2.4, 0)], hot, rng, sides=10)
        # The slot where the voice comes out.
        slot = foot + way * long * .42
        side = np.array([0, np.cos(a), -np.sin(a)])
        mason.hull(made, [slot + np.array([-r * q, 0, 0]) + side * w * r * .55 + way * v for q in (.55, 1.08) for w in (-1, 1) for v in (-10, 10)], hot, rng, bevel=1., inset=0, grain=0, hide=())
    for q in (34, 74):
        works.tube(made, [(-12 + 13 * abs(u), np.sin(u * 1.2) * q + u * 14, -52 + np.cos(u * 1.2) * q) for u in np.linspace(-1, 1, 13)], 4, lip, rng, sides=7)
    mason.rock(made, (0, 0, -58), (18, 30, 16), pipe, rng, cuts=12, bevel=2, hide=())


def _wound(made, rng):
    """Origin Wound: a flower of light. Everything above it grew out of this."""
    petal, pearl = Stuff(0xf0a0d0, 0xffd0e8, wear=.2, line=.6, top=.12, vary=(6, .05, .05), ember=.16, finish=Finish('Crystal'), polished=.35), _glass(0xffe8f8, None, 1.15)
    gold = Stuff(0xe8c088, line=.6, finish=Finish('Gold'))
    for ring, (n, size, x, open_) in enumerate(((11, 1.30, 14, .8), (9, 1.0, 8, .95), (7, .68, 2, 1.1))):
        for i in range(n):
            a = 2 * np.pi * (i + .5 * ring) / n + .2
            c, s = np.cos(a), np.sin(a)
            out, side = np.array([0, c, s]), np.array([0, -s, c])
            u, v = np.meshgrid(np.linspace(0, 1, 11), np.linspace(-1, 1, 7), indexing='ij')
            wide = 17 * size * np.sin(np.pi * np.clip(u * .90 + .06, 0, 1)) ** .75 * (1 - .55 * u ** 4)
            reach = 8 + 62 * size * u
            lift = x - 34 * size * np.sin(u * np.pi * .8) * open_ + 24 * u ** 3 - 9 * v * v * (1 - .3 * u) + rng.uniform(-3, 3)
            p = np.array([1., 0, 0]) * lift[..., None] + out * reach[..., None] + side * (wide * v)[..., None]
            m = np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1))
            m /= np.maximum(np.linalg.norm(m, axis=2, keepdims=True), 1e-6)
            if m[..., 0].mean() > 0:
                m = -m
            flat, normal = p.reshape(-1, 3).astype(np.float32), m.reshape(-1, 3).astype(np.float32)
            k = np.arange(len(flat)).reshape(u.shape)
            quads = np.stack([k[:-1, :-1], k[1:, :-1], k[1:, 1:], k[:-1, 1:]], -1).reshape(-1, 4)
            far, tone = u.reshape(-1), petal.draw(rng)
            edge = np.clip(np.maximum(np.abs(v), u) * 1.3 - .4, 0, 1).reshape(-1)
            dye = mix(petal.paint(tone, flat, normal, far, edge, np.zeros(len(flat), np.float32), 3), linear(0x8a1a6e), .85 * (1 - far) ** 1.2) * (.78 + .5 * edge * far)[:, None]
            made.join(np.zeros((0, 3), int), quads, point=flat, normal=normal, dye=dye, rough=petal.rough, metal=petal.metal, spec=petal.spec, selector=petal.selector, wear=petal.wear,
                      ember=(.34 * (1 - far) ** 3 + .10 * edge * far ** 2).astype(np.float32))
    mason.lathe(made, (-20, 0, 0), [(0, -20, 0), (9, -17.6, 0), (16.5, -9.6, 0), (19, 0, 0), (16.5, 9.6, 0), (9, 17.6, 0), (0, 20, 0)], pearl, rng, sides=20)
    for i in range(12):
        a = 2 * np.pi * i / 12
        way = np.array([-1.1, np.cos(a), np.sin(a)])
        works.tube(made, [way * 17, way * 26 + (0, 0, 2), way * 33], [1.1, .9, .8], gold, rng, sides=5)
        mason.lathe(made, way * 34 - (0, 0, 2.4), [(0, 0, 0), (2.6, 1.6, 0), (2.6, 3.4, .5), (0, 5, 0)], pearl, rng, sides=7)


CORES = {3: (_fault, 56), 7: (_mirror, 66), 12: (_mouth, 62), 18: (_throne, 62), 25: (_wail, 62), 30: (_wound, 66)}


def core(name, layer):
    rng = np.random.default_rng(700 + layer)
    made = Model(name)
    shape, wide = CORES[layer]
    _setting(made, rng, wide, layer)
    shape(made, rng)
    return made


def gem(name, layer):
    """The same core without the root around it, for the camp."""
    made = Model(name)
    CORES[layer][0](made, np.random.default_rng(700 + layer))
    return made


# ── The rock that nobody has opened yet ────────────────────────────────────
CRUST = dict(shallows=(0x4d4540, 0x5a4a3c), warrens=(0x54402e, 0x64503a), hollows=(0x3a3558, 0x4c4272), reach=(0x2f4a4a, 0x3c5c56), abyss=(0x262c40, 0x333c54), void=(0x36254a, 0x4a305e))


def bedrock(name, tier):
    """One storey of solid rock, seen from its cut side. It hides what lies behind."""
    kind = TIERS[tier]
    rng = np.random.default_rng(5200 + tier)
    made = Model(name)
    base, odd = CRUST[kind]
    rock = Stuff(base, odd, vary=(7, .05, .05), line=.30, top=.30, often=.2, finish=Finish('Rock'))
    dark = Stuff(0x0d0b12, line=0, mottle=0, vary=(0, 0, 0))  # Occlusion behind the rocks and under the seal.
    mason.block(made, (-176, 0, 250), (6, 1240, 400), dark, rng, chips=0, bevel=0, inset=0, grain=0, wonky=(0, 0, 0))
    # Under a seal the camera looks down past the uppermost stones.
    mason.block(made, (120, 0, 644), (300, 200, 6), dark, np.random.default_rng(1), chips=0, bevel=0, inset=0, grain=0, wonky=(0, 0, 0))
    z = -150.
    while z < 650:
        tall = rng.uniform(62, 128)
        y = -1240 + rng.uniform(-90, 0)
        while y < 1240:
            wide = rng.uniform(100, 250)
            x, middle = -216 + rng.uniform(-20, 26), z + tall / 2 + rng.uniform(-14, 14)
            if abs(y + wide / 2) < 170 + wide / 2:
                middle = min(middle, 646 - tall * .66)  # Nothing stands in front of the seal above.
            mason.rock(made, (x, y + wide / 2, middle), (52, wide * .60, tall * .66), rock, rng, cuts=9, lean=(-.55, .2, .25), spin=rng.uniform(-10, 10),
                       hide=((1, 0, 0),), light=rng.uniform(.80, 1.05))
            y += wide
        z += tall * .92
    # A little of what waits inside.
    def scatter(count, make):
        for _ in range(count):
            make(np.array([-262 + rng.uniform(-8, 10), rng.uniform(-900, 900), rng.uniform(-90, 560)]))
    if kind == 'hollows':
        gem_ = Stuff(0x8a6ae0, 0x5fb0e8, wear=.25, vary=(14, .07, .07), line=.55, ember=.16, finish=Finish('Crystal'))
        scatter(17, lambda q: [mason.crystal(made, q + (14, 0, 0), (-1, rng.uniform(-1, 1), rng.uniform(-.6, 1)), rng.uniform(5, 11), rng.uniform(24, 52), gem_, rng, sides=5) for _ in range(3)])
    elif kind == 'shallows':
        ore = Stuff(0xc08a48, line=.6, finish=Finish('Bronze'))
        scatter(16, lambda q: [mason.rock(made, q + rng.uniform(-20, 20, 3) * (.1, 1, .6), rng.uniform(5, 10), ore, rng, cuts=7, bevel=1) for _ in range(3)])
    elif kind == 'abyss':
        bone = Stuff(0xa8a490, line=.4, finish=Finish('Bone'))

        def rib(q):
            side = rng.choice([-1, 1])
            for k in range(5):
                works.tube(made, [q + (4, side * k * 21, 0), q + (-12, side * (k * 21 + 7), 36), q + (-10, side * (k * 21 + 26), 66 - 5 * k), q + (6, side * (k * 21 + 44), 78 - 7 * k)], [4.4, 4, 3, 1.4], bone, rng, sides=6)
        scatter(6, rib)
    elif kind == 'reach':
        shell = Stuff(0xd8c8a8, 0xd08868, line=.5, finish=Finish('Bone'))
        scatter(20, lambda q: mason.lathe(made, q, [(9, -3, 0), (10, 0, .2), (7, 4, 1), (3, 7, .3), (0, 8, 0)], shell, rng, sides=9, lean=(-.6, 0)))
    elif kind == 'void':
        seam = _light(0xff80d8, .3)
        scatter(9, lambda q: works.tube(made, [q + (0, 0, 0), q + (-4, 40, 24), q + (0, 92, 14), q + (4, 130, 40)], [1, 3.4, 2.6, .6], seam, rng, sides=5))
    else:
        clay = Clay((-300, -900, -140), (-200, 900, 640), 5.)
        for k in range(9):
            y, z0 = rng.uniform(-820, 820), rng.uniform(260, 620)
            root.limb(clay, rng, [(-236, y, z0), (-268, y + rng.uniform(-50, 50), z0 - 90), (-270, y + rng.uniform(-90, 90), z0 - 200), (-240, y + rng.uniform(-120, 120), z0 - 330)], rng.uniform(9, 15), 3, 1000 * root.BARK, 8, 3)
        made.clay(clay, root.BARK_PAINTS)
    return made


# ── Small things that the company carries ──────────────────────────────────
def crate(name):
    rng = np.random.default_rng(12)
    made = Model(name)
    works.crate(made, (0, 0, 0), 18, works.YARDS['shallows'], rng)
    return made


def _from_shallows(made, yard, rng):
    """The good pots of the old kitchen, a blanket and a bottle of lamp oil."""
    copper = Stuff(0xc0703c, line=.55, vary=(3, .03, .04), finish=Finish('Bronze'))
    pot = [(0, 0, 0), (11, 0, 1), (13.6, 3, .3), (14.4, 12, 0), (13.4, 20, .3), (15.4, 22, 1), (12.4, 22, .3), (11, 14, 0), (0, 12, 0)]
    mason.lathe(made, (-2, -5, 35), pot, copper, rng, sides=18)
    for s in (-1, 1):
        works.tube(made, [(-2, -5 + s * 14, 51), (-2, -5 + s * 21, 52), (-2, -5 + s * 21, 45), (-2, -5 + s * 14, 44)], 1.5, yard.iron, rng, sides=5)
    mason.lathe(made, (3, 12, 34), [(0, 0, 0), (6, 0, .3), (6.6, 14, 0), (2.4, 21, 0), (2.4, 28, 1), (0, 28, 0)], Stuff(0x5c7f55, line=.5, finish=Finish('Crystal')), rng, sides=12)
    roll = Textile(0x9a3b32, 0x7d3040, fabric=Fabric('MilledWool', .75, .2, 'y'), line=.22)
    works.tube(made, [(12, -18, 41), (12.5, 0, 42), (12, 19, 41)], [7, 7.6, 7], roll, rng, sides=10)
    ties = yard.wood.finished(Finish('Leather'))
    for y in (-10, 10):
        works.tube(made, [(12, y - 1.6, 41.5), (12, y + 1.6, 41.5)], 8.2, ties, rng, sides=10)


def _from_warrens(made, yard, rng):
    """Mushrooms as big as shields, and seed bags."""
    from . import warrens
    for at, r, high, lean in (((-4, -5, 30), 17, 32, (-.12, -.10)), ((-9, 13, 30), 10, 19, (-.2, .22)), ((9, 9, 32), 8, 27, (0, .15))):
        warrens.toadstool(made, rng, at, r, high, lean=lean, glow=1.2, count=5)
    works.sack(made, (10, -12, 32), 8.5, rng)


def _from_hollows(made, yard, rng):
    """What sings down there, broken off with care."""
    from . import hollows
    hollows.cluster(made, rng, (-2, -3, 38), 6.2, 46, count=6, spread=.9, glow=1.1, lean=(-.12, -.10))
    hollows.cluster(made, rng, (4, 12, 38), 4.2, 27, count=3, spread=.9, glow=.9, lean=(0, .4))
    mason.lathe(made, (8, -13, 34), [(0, 0, 0), (9, 0, 0), (10, 4, .4), (6.6, 9, 0), (7.2, 11, 1), (3.6, 15, 0), (4, 16.4, 1), (0, 21, 0)], hollows.BONE.finished(Finish('Stone')), rng, sides=14, lean=(-.2, -.3))


def _from_reach(made, yard, rng):
    """Jars that were sealed with wax, and silver from under the fish."""
    from . import reach
    clay, green = Stuff(0xa8704a, 0x8c6a4c, vary=(5, .04, .05), line=.36, finish=Finish('Stone')), Stuff(0x5b9188, vary=(5, .04, .05), line=.36, finish=Finish('Stone'))
    for at, high, lean, stuff in (((-3, -7, 31), 44, -5, clay), ((4, 10, 31), 36, 9, green)):
        reach.amphora(made, rng, at, high, lean=lean, stuff=stuff)
        mason.lathe(made, (at[0], at[1] - np.sin(np.radians(lean)) * high * .97, at[2] + high * .97), [(0, -1, 0), (5.2, -1, .4), (5, 3, .5), (0, 4, 0)], Stuff(0x9c2f34, line=.4, finish=Finish('Bone')), rng, sides=10)
    silver = Stuff(0xc9d4da, line=.5, finish=Finish('Steel'))
    mason.lathe(made, (-10, 9, 35), [(0, 0, 0), (4, 0, .4), (3, 3, 0), (9, 9, 0), (9.6, 11, 1), (8, 10.4, .2), (0, 6, 0)], silver, rng, sides=14)
    works.tube(made, [(-17, -14, 35), (-19, -4, 31), (-19, 5, 30), (-16, 14, 35)], 1.6, reach.GOLD, rng, sides=5)


def _from_abyss(made, yard, rng):
    """Lanterns that burned in every window, and a clock that somebody missed."""
    from . import abyss
    works.lantern(made, (-3, -6, 51), works.YARDS['abyss'], rng, size=1.25)
    works.lantern(made, (6, 11, 47), works.YARDS['abyss'], rng, size=.9)
    # Sand that lies above, in glass as wide as a hand.
    for z in (36, 58):
        mason.lathe(made, (-11, 12, z), [(0, 0, 0), (7.4, 0, .6), (7.4, 2.4, .6), (0, 2.4, 0)], abyss.BRONZE, rng, sides=10)
    for s in (-1, 1):
        works.tube(made, [(-11, 12 + s * 6.4, 37), (-11, 12 + s * 6.4, 59)], .9, abyss.BRONZE, rng, sides=5)
    mason.lathe(made, (-11, 12, 38), [(0, 0, 0), (5, 1, 0), (5, 5, 0), (1, 10, 0), (5, 15, 0), (5, 19, 0), (0, 20, 0)], abyss.GRAIN, rng, sides=10)


def _from_void(made, yard, rng):
    """A geode from between the islands. The dark shell has light in it, and that light has grown edges."""
    from . import void, warrens
    shell = Stuff(0x4a3a66, 0x3a3158, vary=(5, .03, .04), line=.9, top=.45, warm=.1, finish=Finish('Rock'))
    mason.lathe(made, (-1, 0, 33), [(0, 0, 0), (12, 0, 0), (17.5, 5, .2), (18, 12, .2), (15.4, 17, 1), (12.4, 16.6, .6), (10, 12, 0), (0, 10, 0)], shell, rng, sides=11, flutes=5, deep=1.8, wobble=.08)
    violet = Stuff(0x8a5ccc, 0x7a68dc, vary=(7, .04, .04), line=.7, top=.3, warm=0, mottle=.1, finish=Finish('Crystal'), polished=.34)
    for at, r, long, way in (((-2, -1, 43), 6.6, 37, (-.10, .04, 1)), ((-1, 8, 44), 4.8, 25, (-.12, .55, 1)), ((-2, -9, 44), 5.0, 28, (-.16, -.50, 1)),
                             ((-9, 2, 44), 4.4, 18, (-.75, .12, 1)), ((6, -4, 44), 4.4, 22, (.5, -.22, 1)), ((-8, -7, 44), 3.2, 14, (-.7, -.6, 1)), ((-7, 9, 44), 3.0, 13, (-.6, .8, 1))):
        warrens.shard(made, at, way, r, long, violet, rng, sides=6, tip=0xf3d2ff, base=.40, shine=(.02, .34), belly=.26, pale=.55)


def haul(name, tier):
    """A crate that somebody carries home, with what is worth the way in that depth on top."""
    rng = np.random.default_rng(1200 + tier)
    made = Model(name)
    yard = works.YARDS['shallows']
    works.crate(made, (0, 0, 0), 18, yard, rng)
    (_from_shallows, _from_warrens, _from_hollows, _from_reach, _from_abyss, _from_void)[tier](made, yard, rng)
    return made


def mallet(name):
    """For whoever builds and owns no hammer. The fist is at the origin, and the head hangs below it."""
    rng = np.random.default_rng(15)
    made = Model(name)
    yard = works.YARDS['shallows']
    works.beam(made, (0, 0, 13), (0, 0, -52), 4.2, 4.2, yard.wood, rng)
    mason.block(made, (0, 0, -47), (8.5, 15, 8), yard.beam, rng, bevel=2, inset=0, chips=1, grain=18, hide=())
    for y in (-10.5, 10.5):
        mason.block(made, (0, y, -47), (9.3, 1.9, 8.8), yard.iron, rng, bevel=.7, inset=0, chips=0, grain=0, hide=())
    return made


def plank(name):
    """An armful of boards."""
    rng = np.random.default_rng(16)
    made = Model(name)
    yard = works.YARDS['shallows']
    for k, (x, turn, long) in enumerate(((0, 3, 86), (2, -5, 78), (-2, 1, 82))):
        y = long * np.array([-1, 1]) + rng.uniform(-6, 6)
        lean = np.tan(np.radians(turn)) * long
        works.beam(made, (x - lean, y[0], 3 + 5.4 * k), (x + lean, y[1], 3 + 5.4 * k), 19 - k, 4.6, yard.wood if k % 2 else yard.beam, rng)
    return made


def lamp(name):
    """One lantern with fire in it that takes the color of its owner."""
    rng = np.random.default_rng(13)
    made = Model(name)
    yard = works.YARDS['shallows']
    works.lantern(made, (0, 0, 0), yard, rng)
    glow = made.field('glow')
    made.parts['ember'] = [np.where(glow > 1, 1., 0.).astype(np.float32)]
    made.parts['dye'] = [np.where((glow > 1)[:, None], .03, made.field('dye')).astype(np.float32)]
    made.parts['glow'] = [np.zeros_like(glow)]
    return made


def wake(name):
    """Whoever does not come home leaves a lamp where they would have stood."""
    rng = np.random.default_rng(14)
    made = Model(name)
    yard = works.YARDS['shallows']
    works.beam(made, (0, 0, -2), (2, 1, 158), 9, 9, yard.beam, rng)
    works.beam(made, (6, 0, 146), (-34, 0, 152), 7, 7, yard.beam, rng)
    works.beam(made, (0, 0, 118), (-22, 0, 148), 5, 5, yard.wood, rng)
    for k in range(5):
        a = 2 * np.pi * k / 5
        mason.rock(made, (np.cos(a) * 13, np.sin(a) * 13, 3), rng.uniform(8, 12), yard.stone, rng, cuts=9)
    works.lantern(made, (-28, 0, 118), yard, rng, size=1.1)
    cloth = Textile(0x8a2f2a, fabric=Fabric('WashedLinen', .8), line=.2)
    works.tube(made, [(-6, 5, 112), (-9, 8, 96), (-7, 7, 78), (-10, 10, 62)], [5.5, 6, 5, 2.4], cloth, rng, sides=6)
    glow = made.field('glow')
    made.parts['dye'] = [np.where((glow > 1)[:, None], linear(0xa9c9ff), made.field('dye')).astype(np.float32)]
    return made
