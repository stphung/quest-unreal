"""What every mercenary shares: the person inside, how they stand, and the gear that
more than one class wears.

The person is one of the two heroes of the overworld (wearer.py). A class adds its own
armor and tools in its own module, drawn after its crest in the interface. The shapes
are cast once for each class and each hero, with everything that any grade wears. A grade
then picks its own shoulders, headgear and tool, its metal and how fresh its cloth is, and
a face changes skin and eyes.

The game gives everybody hair and a dye of their own. The alpha of a color says where: 1 stays as it
is, HAIR is hair and DYED is cloth. In those two the color is gray. One half stands for the plain color
that the game sends, and the rest is light, shade and folds.
"""
from copy import copy
from itertools import chain
import re

import numpy as np

from fabrics import Finish
from .anatomy import FAR, NEAR, SIDE, Stance, profile, round_limb
from .drape import Coat, hung
from .figure import Figure, Stuff, fbm, pigment
from .weaves import dress_mesh, uniform
from .physique import body
from .physique.hands import Hand
from .wearer import FORE, HEAD, MANE, NECK, Reposed
from .forge import (R, arr, axes, ball, blend, border, box, cmax, egg, length, nearest, norm, outline, plate, ramp, rim, rod, sheet, smax, smin)


def hide(finish):
    """One dye on smooth panels and tightly wound strips."""
    return Stuff(0x6b4331, 0x4a3038, finish=finish, mottle=.18, scale=.09, deep=0x190f18)


HIDE = hide(Finish('Leather'))
WRAP = hide(Finish('Rawhide', scale=.72, wear=.65))
GRIP = Stuff(0x4a3530, 0x342636, finish=Finish('Rawhide', wear=.25), mottle=.2, scale=.12, deep=0x120b14)
VOID = Stuff(0x141320, 0x1b1828, rough=.95, deep=0x08070e)
# What a grade puts on every edge: worn iron, dark copper, blue steel, and gold that is lit. Nobody
# wears gold before they are an Elite.
TRIMS = {'Common': Stuff(0x66625f, 0x857c74, finish=Finish('Iron'), sky=.7, mottle=.26, deep=0x17151c),
         'Uncommon': Stuff(0x9a4c2b, 0xc06b3e, finish=Finish('Bronze', wear=.25), sky=.8, mottle=.2, scale=.08, deep=0x2c1016),
         'Rare': Stuff(0x9cc6f0, 0xdcedfa, finish=Finish('Steel', wear=.25), sky=1., mottle=.12, deep=0x1c2f58),
         'Elite': Stuff(0xf7b430, 0xffe08a, finish=Finish('Gold'), sky=.9, glow=.09, mottle=.10, deep=0x6a3210)}
# And what its larger plates are made of.
PLATES = {'Common': Stuff(0x5b5a5d, 0x706259, finish=Finish('Iron'), sky=.8, mottle=.28, scale=.06, deep=0x15131b),
          'Uncommon': Stuff(0x6f6466, 0x8a5e48, finish=Finish('Bronze'), sky=.9, mottle=.22, scale=.05, deep=0x1b1219),
          'Rare': Stuff(0x7fa3d4, 0xb4cdec, finish=Finish('WornSteel'), sky=1., mottle=.14, scale=.05, deep=0x17264c),
          'Elite': Stuff(0xb9c4dc, 0xe6eaf4, finish=Finish('Steel'), sky=1., mottle=.12, scale=.05, deep=0x272448)}
# How strongly the stones of a class burn, how clear they are, and how rich and bright its cloth is.
BURN = {'Common': .08, 'Uncommon': .40, 'Rare': .80, 'Elite': 1.6}
CLEAR = {'Common': .38, 'Uncommon': .80, 'Rare': 1., 'Elite': 1.1}
FRESH = {'Common': (.66, .74), 'Uncommon': (.88, .92), 'Rare': (1., 1.04), 'Elite': (1.12, 1.12)}

HAIR, DYED = .66, .33
LUMA = arr(.25, .6, .15)


class Person(Figure):
    """A figure that knows which of its points the game colors."""
    def __init__(self, name):
        super().__init__(name)
        # The zone of each part or of its points, and for a picture in Blender the colors of hair and cloth.
        self.zones, self.preview = {}, None
        self.garments = {}
        self.trim = self.complexion = self.gilt = None

    def mesh(self, fast=False, without=()):
        mesh = super().mesh(fast, without)
        dress_mesh(mesh.data, self)
        layer = mesh.data.color_attributes['Dye'].data
        c = np.empty(len(layer) * 4, R)
        layer.foreach_get('color', c)
        c = c.reshape(-1, 4)
        c[:, 3] = np.concatenate([np.broadcast_to(self.zones.get(p[0], 1.), len(p[1])) for p in self.worn])
        if self.preview:  # What the material of the game does.
            c[:, :3], c[:, 3] = colored(c, *self.preview), 1
        layer.foreach_set('color', c.astype(R).ravel())
        return mesh


def colored(c, hair, cloth):
    """The colors of a person, as the game mixes them."""
    a, rgb = c[:, 3:], c[:, :3]
    much = np.clip((1 - a) / (1 - HAIR), 0, 1)
    return np.clip(np.where(a < .5, rgb * 2 * cloth, rgb * (1 - much + much * 2 * hair)), 0, 1)


def undyed(stuff, light):
    """The same cloth in gray, `light` times as bright as the dye it will get."""
    s = copy(stuff)
    vars(s).pop('new', None)
    s.base = np.full(3, .5 * light, R)
    s.odd = s.base * np.clip((stuff.odd @ LUMA) / (stuff.base @ LUMA), .6, 1.2)
    s.deep = s.base * arr(.17, .14, .20)
    return s


def outward(v, faces, each):
    """Turn closed shapes of `each` points inside out where they look in. A shape turns as a whole:
    the faces of a bent leaf do not all look away from its middle."""
    f = np.array(faces)
    a, b, c, d = (v[f[:, i]].astype(float) for i in range(4))
    size = np.bincount(f[:, 0] // each, (a * (np.cross(b, c) + np.cross(c, d))).sum(1))
    return [g if size[g[0] // each] > 0 else g[::-1] for g in faces]


def tone(col, by):
    return col * np.asarray(by, R)[:, None]


def scars(freq=.5, seed=3):
    """Old strikes across steel: thin bright lines with a dark lip, and tarnish."""
    def tint(q, n, col, m):
        a = q @ np.array([[.8, -.3, .52], [.1, .95, .3], [-.6, -.1, .79]], R)
        cell = np.floor(a * arr(.16, .16, .16) * freq * 2)
        pick = np.abs(np.sin(cell @ arr(12.98, 78.2, 37.7) + seed) * 43758.5) % 1
        u = a - (cell + .5) / (.32 * freq)
        line = np.abs(u[:, 0] * .8 + u[:, 1] * .3 + (pick - .5) * 3)
        cut = (pick > .72) * ramp(.22, .05, line) * ramp(1.6, .6, np.abs(u[:, 2]))
        tarnish = np.clip(m['blot'] * 1.8 - .25, 0, 1) * .30 + np.clip(m['fine'] * 1.6 - .5, 0, 1) * .25
        warm = arr(.62, .50, .42)
        col = col * (1 - tarnish[:, None] * (1 - warm)) * (1 + .55 * cut)[:, None]
        return col, dict(rough=np.clip(.40 + .24 * tarnish - .06 * cut, 0, 1))
    return tint


def weave(q, n, col, m):
    grain = np.sin(q[:, 2] * 5.2 + m['blot'] * 5) * .5 + np.sin(q[:, 0] * 4.7 + q[:, 1] * 3.9) * .5
    return col * (1 + .05 * grain + .20 * np.clip(m['blot'] * 2, -1, 1))[:, None]


def y_front(q):
    return q[:, 1] - 1.5


def pieces(n, faces):
    """Which piece of a mesh each point belongs to, by its lowest point, how many handles all of them
    have, and how many edges two faces follow the same way. One of those two shows its back."""
    # Close each face by connecting its last point to its first.
    lengths = np.fromiter(map(len, faces), dtype=np.int64)
    end = np.cumsum(lengths)
    b = np.fromiter(chain.from_iterable(faces), dtype=np.int64)
    a = np.roll(b, 1)
    a[end - lengths] = b[end - 1]
    # Check winding before merging the two directions of each edge.
    turned = len(b) - len(np.unique(a * n + b))
    a, b = np.divmod(np.unique(np.minimum(a, b) * n + np.maximum(a, b)), n)
    up = np.arange(n)
    while True:
        low = up.copy()
        np.minimum.at(low, a, up[b]), np.minimum.at(low, b, up[a])
        low = low[low]
        if (low == up).all():
            return up, len(np.unique(up)) - (n - len(a) + len(faces)) // 2, turned
        up = low


class Soldier:
    """One class on one hero. A class sets these and overrides wear()."""
    CLOTH, UNDER = Stuff(0x7a5a4a), Stuff(0x4a3a3a)  # Sleeves and collar, trousers.
    GEM = Stuff(0xffa726, 0xffd15c, finish=Finish('Crystal'), glow=.75, mottle=.1)
    EYES = 0xc88a3a
    FOOT = (-43.5, 22.5, 0)  # Where the tool in the near hand meets the ground.
    MOVES = {}  # Joints of the arms that rest somewhere else than in Stance.
    LOOSE = .42  # How much its coat comes in below the chest.
    HEM = None  # The color of its seams, where that is not the metal of the grade.
    FABRICS = {}  # Overrides and additions to the shared shirt, sleeves, trousers, hood and cape.
    DYED_PAINT = ()
    OWN = {}  # What is dyed in the color of the person, and how bright. The head and the shoulders keep the color of the class.
    WORN = {}  # Which grades wear a part, by how its name begins and theirs: C, U, R, E. Others wear it always.
    RICH = {}  # Parts that deserve more or fewer points than their size gives them.
    FACE = 15000
    BEARD = 1.6  # How far a beard hangs below the locks of the hero.

    def __init__(self, who='Rowan', fine=1.):
        self.who, self.woman, self.fine = who, who == 'Aspen', fine
        self.m, self.s = Person('Merc'), Stance(self.woman, **self.MOVES)
        self.m.garments = uniform(self.FABRICS, self.OWN, self.DYED_PAINT)
        self.m.rich, self.m.fixed = dict(self.RICH), {'person': self.FACE, 'eyes': 5000, 'beard': 900, 'beard strands': 1e9}
        # These change with the grade. Every part that uses them keeps the same object.
        self.trim, self.plate, self.gem = Stuff(0), Stuff(0), Stuff(0)
        self.hem = self.HEM or self.trim
        self.flesh = Stuff(0)
        # The gray cloth of a part, how many holes go through it and how many of its edges are turned.
        self.gray, self.handles, self.turned = {}, {}, {}
        self.skin, self.eyes, self.mark, self.stubble = 0xd99a72, self.EYES, None, 0.
        self.wear_ = Reposed(who, self.s, **(dict(size=.80, arms=.64, girth=.68) if self.woman else {}))
        g = 1.0 if self.woman else 1.07
        self.o, self.turn, self.G = self.s.skull + self.s.head.frame @ arr(0, 2.3, 11.6), self.s.head.frame, g
        self.s.bones(self.m)
        self.body = body(who, self.m, self.s, fine)
        self.trunk = Coat(self.body.torso, self.s.chest, self.LOOSE)
        self.dress('Uncommon')
        self.wear()
        self.sweep()

    def wear(self):
        raise NotImplementedError

    def dress(self, grade, skin=None, hair=None, eyes=None, without=(), mark=None, beard=True, cloth=None, bare=False):
        """Change into a grade and become a person. The shapes stay. `without` names what this person
        does not wear, `mark` what is on their cheeks and `cloth` their own dye. `bare` leaves hair and
        dye to the game."""
        self.grade = grade
        for i, (name, v, faces, stuff, bind, tint) in enumerate(self.m.parts):
            key = re.sub(r'(Near|Far)?\d*$', '', name)
            if key in self.OWN and name not in self.gray:
                self.gray[name], self.m.zones[name] = undyed(stuff, self.OWN[key]), DYED
                self.m.parts[i] = (name, v, faces, self.gray[name], bind, tint)
        vars(self.trim).update(vars(TRIMS[grade])), vars(self.plate).update(vars(PLATES[grade]))
        vars(self.gem).update(vars(self.GEM), glow=self.GEM.glow * BURN[grade], base=self.GEM.base * CLEAR[grade], odd=self.GEM.odd * CLEAR[grade])
        rich, bright = FRESH[grade]
        for stuff in {id(p[3]): p[3] for p in self.m.parts}.values():
            if stuff.metal < .2 and not stuff.glow and stuff not in (self.gem, self.flesh):
                stuff.new = getattr(stuff, 'new', (stuff.base, stuff.odd))
                stuff.base, stuff.odd = (np.clip((c @ LUMA) * (1 - rich) + c * rich, .002, 1) * bright for c in stuff.new)
        self.skin, self.eyes = skin or self.skin, eyes or self.EYES
        cloth = pigment(cloth or 0xbcbcbc)
        self.m.preview = None if bare else (pigment(hair or 0xa8502c), np.clip((cloth @ LUMA) * (1 - rich) + cloth * rich, 0, 1))
        vars(self.flesh).update(vars(Stuff(self.skin, finish=Finish('Skin'), mottle=.04, scale=.10, deep=0x4a1d1a)))
        self.mark, self.stubble = mark, 0. if beard or self.woman else .42
        self.without = self.lacks(grade) + tuple(without) + (() if beard else ('beard',))

    def lacks(self, grade):
        return tuple(part for part, grades in self.WORN.items() if grade[0] not in grades)

    def sweep(self):
        """Drop the crumbs a cast leaves where an edge is thinner than its grid, and count its handles.
        A closed shell has none and a tube has one. More of them are holes."""
        for i, (name, v, faces, *_) in enumerate(self.m.parts):
            piece, handles, self.turned[name] = pieces(len(v), faces)
            if name in self.m.fixed:
                continue
            lo, hi = np.full((len(v), 3), 1e9), np.full((len(v), 3), -1e9)
            np.minimum.at(lo, piece, v), np.maximum.at(hi, piece, v)
            crumb = np.linalg.norm(hi - lo, axis=1)[piece] < 1.
            if crumb.any() and not crumb.all():
                self.keep(~crumb, i)
                handles = pieces(len(self.m.parts[i][1]), self.m.parts[i][2])[1]
            self.handles[name] = handles

    def spend(self, points):
        """Thin the figure until nobody, whatever their grade, wears more than so many points."""
        m = self.m
        for _ in range(5):
            size = {p[0]: len(p[1]) for p in m.parts}
            fixed = {name: min(n, m.fixed[name]) for name, n in size.items() if name in m.fixed}
            heavy = {name: n * next((w for key, w in m.rich.items() if name.startswith(key)), 1.) for name, n in size.items() if name not in fixed}

            def worn(some, grade):
                return sum(n for name, n in some.items() if not name.startswith(self.lacks(grade)))
            if max(worn(size, g) for g in TRIMS) <= points:
                return
            # Thinning leaves a few more than it was asked for, and thin leaves cannot lose many.
            m.thin(sum(fixed.values()) + sum(heavy.values()) * min((points * .965 - worn(fixed, g)) / worn(heavy, g) for g in TRIMS))
        raise RuntimeError(f"Nobody can wear all this with {points} points")

    def cast(self, shape, mid, half, step, *rest, **more):
        mid, half = np.asarray(mid, float), np.asarray(half, float)
        return self.m.cast(shape, mid - half, mid + half, step * self.fine, *rest, **more)

    # Places on the head: X to the shield side, Y forward, Z up from between the ears.
    def local(self, P):
        return (P - self.o) @ self.turn / self.G

    def onhead(self, *p):
        return self.o + self.turn @ arr(*p) * self.G

    @staticmethod
    def breast(q):
        x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
        p = np.stack([x, np.where(y > 0, y * .76, y), z], -1)
        d = smin(egg(p, (0, -.8, 139), (19.6, 13.2, 18.5)), egg(p, (0, -.2, 113), (12.9, 10.4, 17)), 5)
        d = smin(d, egg(p, (12.5, -4.5, 147), (9.0, 7.5, 9)), 4)
        peak = profile(z, [(100, 11.6), (110, 11.6), (118, 13.0), (127, 15.6), (136, 17.8), (145, 16.4), (153, 12.6), (160, 9)])
        return smax(d, y * .87 + x * .47 - peak * .87, 1.)

    # What gear is fitted to.
    def legs(self, P):
        return np.minimum(self.body.leg(NEAR, P), self.body.leg(FAR, P))

    def below(self, P):
        """What the skirts of a coat fall over: seat, hips and legs, but not the waist under the belt."""
        return np.minimum(self.legs(P), self.body.torso(P) + 1.0 + 9 * ramp(97, 106, P[:, 2]))

    def form(self, P):
        """The trunk in its clothes."""
        return self.trunk(P)

    def yoke(self, P):
        """The trunk with both shoulders and the neck, for what lies over them."""
        q = self.s.chest(P)
        coat = self.form(P)
        # Far in front of a neck a body says little about how far away it is. The coat knows.
        d = smin(np.maximum(self.body.torso(P), coat - 4), self.cone(q), 2.5)
        d = smin(d, smax(coat, q[:, 2] - 151, 3.), 2.5)
        for side in (NEAR, FAR):
            d = smin(d, self.body.upper(side, P), 3.5)
        return d

    def rest(self, x, z, lift, over=None):
        """The place on the front of the trunk where something of that thickness lies."""
        y = 6.
        for _ in range(24):
            y += float(lift - (over or self.form)(self.s.chest.at(x, y, z)[None])[0]) * .8
        return self.s.chest.at(x, y, z)

    @staticmethod
    def armhole(q):
        x = np.abs(q[:, 0])
        return 11.6 - length(np.stack([np.maximum(0, 15.5 - x), q[:, 1] + 1.5, (q[:, 2] - 149) * .86], -1))

    @staticmethod
    def trunk_bones(v):
        w = ramp(112, 124, v[:, 2])
        return {'Body': 1 - w, 'Chest': w}

    def vest(self, stuff, lift=1.2, thick=1.1, low=106., high=154., open_=((100, .3), (122, .6), (134, 2.2), (150, 6.5), (156, 8)), name='vest', lace=None, tint=None, band=1.5, panels=False):
        """A sleeveless coat over the trunk. `open_` is half the width of its front at each height."""
        lean = self.s.chest

        def gap(q):
            return np.where(q[:, 1] > 0, profile(q[:, 2], open_) - np.abs(q[:, 0]), -9)

        def ends(q):
            return np.maximum(np.maximum(q[:, 2] - high, low - q[:, 2]), self.armhole(q))

        def flat(q):
            """It lies closer where a hood falls on it."""
            return lift + (min(lift, .5) - lift) * ramp(143, 148, q[:, 2])

        def seam(q):
            """From the armhole to the belt, in front and behind."""
            return np.abs(np.abs(q[:, 0]) - 7.6 - 4.2 * ramp(118, 146, q[:, 2]) ** 2)

        def cloth(P):
            q = lean(P)
            crease = .22 * np.sin(q[:, 2] * .8 + 1.4 * np.sin(np.arctan2(q[:, 0], q[:, 1]) * 3)) * ramp(126, 112, q[:, 2])
            if panels:
                crease = crease - .32 * ramp(.42, .08, seam(q)) + .16 * ramp(1.4, .6, np.abs(seam(q) - .9))
            return plate(self.form(P) - crease, np.maximum(gap(q), ends(q)), flat(q), thick, .35)
        mid = lean.at(0, 0, (low + high) / 2)
        half = (27, 31, (high - low) / 2 + 3)
        self.cast(cloth, mid, half, .34, stuff, self.trunk_bones, tint, name=name)
        if max(w for _, w in open_) > -1:  # A shirt is closed and has no edge to show.
            self.cast(lambda P: (lambda q: np.maximum(border(self.form(P), np.maximum(gap(q), self.armhole(q)), flat(q), thick + .7, band, .3), np.maximum(low - q[:, 2], q[:, 2] - high + 3)))(lean(P)), mid, half, .28, self.trim, self.trunk_bones, name=name + ' edge')
        if lace:
            # A cord goes back and forth over the opening.
            rows = np.arange(lace[0], lace[1], 4.2)
            pins = [(k * (float(np.interp(z, *zip(*open_))) + 1.6), z) for i, z in enumerate(rows) for k in ((-1, 1) if i % 2 else (1, -1))]

            def cords(P):
                q = lean(P)
                d = self.form(P)
                g = None
                for (x0, z0), (x1, z1) in zip(pins[:-1], pins[1:]):
                    way = np.array([x1 - x0, z1 - z0], R)
                    t = np.clip(((q[:, 0] - x0) * way[0] + (q[:, 2] - z0) * way[1]) / (way @ way), 0, 1)
                    r = np.sqrt((q[:, 0] - x0 - t * way[0]) ** 2 + (q[:, 2] - z0 - t * way[1]) ** 2 + (d - lift - .9) ** 2) - .38
                    g = r if g is None else np.minimum(g, r)
                return np.maximum(g, -q[:, 1])
            self.cast(cords, lean.at(0, 13, (lace[0] + lace[1]) / 2), (12, 18, (lace[1] - lace[0]) / 2 + 3), .22, Stuff(0xcdb78a, 0xa8895e, rough=.8, deep=0x2a1a18), self.trunk_bones, name=name + ' lace')

    def sash(self, stuff, a, b, half=2.3, lift=2.6, name='strap', low=103., high=139., buckle=True, over=True):
        """A strap around the trunk through a and b, two places (x, z) on the front. It ends under the
        cape. For those without one it goes on over the shoulder."""
        if over:
            self.sash(stuff, a, b, half, lift, 'bare ' + name, high - .5, 150., False, False)
        lean = self.s.chest
        way = norm(arr(b[0] - a[0], 0, b[1] - a[1]))
        across = arr(-way[2], 0, way[0])
        c = float(arr(a[0], 0, a[1]) @ across)

        def band(P):
            q = lean(P)
            e = np.abs(q @ across - c) - half
            return q, self.form(P), np.maximum(e, np.maximum(low - q[:, 2], q[:, 2] - high))
        mid, box_ = lean.at(0, 0, (low + high) / 2), (27, 32, (high - low) / 2 + 4)
        self.cast(lambda P: (lambda q, d, e: cmax(np.abs(d - lift) - .5, e, .25))(*band(P)), mid, box_, .34, stuff, self.trunk_bones, name=name)
        if buckle:
            at = arr(a[0] * .45 + b[0] * .55, 0, a[1] * .45 + b[1] * .55)

            def frame_(P):
                q, d, _ = band(P)
                u, v = (q - at) @ way, (q - at) @ across
                e = np.maximum(np.abs(u) - 2.4, np.abs(v) - half - .8)
                g = np.maximum(np.maximum(e, -e - .8), np.abs(d - lift - .5) - .6)
                return np.maximum(np.minimum(g, np.maximum(np.maximum(np.abs(v) - .3, np.abs(u) - 2.4), np.abs(d - lift - .9) - .3)), -q[:, 1])
            self.cast(frame_, self.rest(at[0], at[2], lift), (8, 9, 8), .24, self.trim, self.trunk_bones, name=name + ' buckle')

    def bracer(self, side, stuff, name='bracer', top=5., end=3., laced=True):
        """Hard leather around the forearm, pointed toward the elbow."""
        s, tag = self.s, SIDE[side]
        A = s.fore[side]
        lo, hi = np.minimum(s.elbow[side], s.wrist[side]) - 10, np.maximum(s.elbow[side], s.wrist[side]) + 10

        def shell(P):
            a = A(P)
            d = round_limb(a, [(2, 6.0), (6, 6.3), (13, 5.7), (22, 4.7), (28, 4.7)])
            return a, d, np.maximum(top - .30 * a[:, 0] - a[:, 2], a[:, 2] - A.long + end)
        self.m.cast(lambda P: (lambda a, d, e: plate(d - .10 * np.abs(np.sin(a[:, 2] * .55)), e, .1, .85, .25))(*shell(P)), lo, hi, .32 * self.fine, stuff, 'Elbow' + tag, name=name + tag)
        self.m.cast(lambda P: (lambda a, d, e: np.minimum(border(d, e, .15, 1.3, 1.1, .25), np.maximum(rim(d, np.abs(a[:, 2] - 13) - 3.2, .62, .42), e)))(*shell(P)), lo, hi, .26 * self.fine, self.trim, 'Elbow' + tag, name=name + ' trim' + tag)

    def feather(self, name, at, way, face, long, wide, stuff, bone, bend=1.6, tint=None, bow=0., thick=.5, cut=1.):
        """A single feather with a quill and cut barbs. `bend` leans its tip away from `face`, `bow` to the side.
        With a `cut` of 0 it is smooth, like one that was forged."""
        way = norm(way)
        face = norm(np.asarray(face, R) - way * float(np.asarray(face, R) @ way))
        M = np.column_stack([np.cross(way, face), way, face]).astype(R)
        at = arr(*at)
        shape = [(-wide * .30, 0), (wide * .30, 0), (wide * .92, long * .22), (wide * .98, long * .50), (wide * .62, long * .80), (0, long),
                 (-wide * .58, long * .76), (-wide * .95, long * .48), (-wide * .85, long * .20)]

        def shape_(P):
            q = (P - at) @ M
            u = np.clip(q[:, 1] / long, 0, 1)
            q = q - np.stack([bow * u * u, np.zeros(len(u), R), np.zeros(len(u), R)], -1)
            v = np.abs(q[:, 0])
            sag = q[:, 2] + bend * u * u + .03 * v * v
            quill = length(np.stack([q[:, 0], sag - .25], -1)) - .50 * (1 - .75 * u)
            e = outline(q[:, :2], shape)
            barbs = .16 * cut * np.abs(np.sin((q[:, 1] - 1.5 * v) * 1.5)) * ramp(.3, 1., v) * ramp(0, -.6, e)
            gap = np.maximum(.35 - np.abs(((q[:, 1] - 1.6 * v) / long * 5.3) % 1. - .5) * 9, .9 - v)  # Two or three splits in the vane.
            blade = np.maximum(cmax(e, np.abs(sag) + .06 * v - thick + barbs, .12), np.where((v > .9) & (u > .3) & (cut >= 1), gap * .3 - .02, -9))
            return np.maximum(smin(blade, quill, .3), np.maximum(e - .3, -q[:, 1]))
        self.cast(shape_, at + way * long * .5, np.abs(M) @ arr(wide + abs(bow) + 1.5, long * .55 + 1, abs(bend) + 2.5), .22, stuff, bone, tint, name=name)

    def held(self, side, name, to=None):
        """A bone for what the hand carries, in the hand."""
        o = self.s.grip[side]
        return self.m.bone(name, o, o + (arr(0, 0, 14) if to is None else arr(*to)), 'Hand' + SIDE[side])

    def keep(self, shown, i=-1, called=None):
        """Drop the points of a part, the last one that was cast, that `shown` says nobody will see."""
        name, v, faces, stuff, bind, tint = self.m.parts[i]
        index = np.cumsum(shown) - 1
        self.m.parts[i] = (called or name, v[shown], [tuple(int(index[i]) for i in f) for f in faces if all(shown[i] for i in f)],
                            stuff, {k: w[shown] for k, w in bind.items()}, tint)

    def press(self, i, over, lift, where):
        """Move the points of a part in until they lie no farther than `lift` from the form `over`."""
        v = self.m.parts[i][1]
        for _ in range(5):
            p = v.astype(R)
            n = np.stack([over(p + arr(*d)) - over(p - arr(*d)) for d in np.eye(3) * .3], -1)
            n /= np.maximum(1e-3, np.linalg.norm(n, axis=1, keepdims=True))
            v -= (n * (np.clip(over(p) - lift, 0, 1.5) * where(self.s.chest(p)))[:, None]).astype(v.dtype)

    def lift(self, side, i=-1):
        """Hang a sleeve on its arm alone, a hand below the armpit. Whatever still held on to the chest there
        stayed behind when the arm went up, and tore into strips."""
        name, v, faces, stuff, bind, tint = self.m.parts[i]
        a, b = (np.asarray(at, float) for at in (self.s.shoulder[side], self.s.elbow[side]))
        firm = ramp(5, 14, ((v - a) @ norm(b - a)).astype(R))
        own = tuple(bone + SIDE[side] for bone in ('Bicep', 'Elbow'))
        rest = sum(w for bone, w in bind.items() if bone not in own)
        bind = {bone: w + (firm * rest if bone == own[0] else 0) if bone in own else w * (1 - firm) for bone, w in bind.items()}
        self.m.parts[i] = (name, v, faces, stuff, bind, tint)

    def sleeve(self, side, stuff=None, caped=True):
        """Down to the wrist and flat under a bracer. Under a cape it starts just inside the hem. Without one
        it is `bare` to the shoulder."""
        chest, A = self.s.chest, self.s.fore[side]
        self.body.sleeve(side, stuff or self.CLOTH, long=True)
        self.lift(side)
        self.press(-1, lambda P: round_limb(A(P), [(2, 5.0), (6, 5.3), (13, 4.7), (22, 3.9), (28, 4.1)]), 0, lambda q: ramp(1, 6, A(chest.carry(q))[:, 2]))
        if not caped:
            self.m.parts[-1] = ('bare ' + self.m.parts[-1][0], *self.m.parts[-1][1:])
        else:
            self.keep(self.s.chest(self.m.parts[-1][1])[:, 2] < 144)
            # What the cape covers lies flat, so that no fold comes through it.
            self.press(-1, self.yoke, .9, lambda q: ramp(129, 133, q[:, 2]))

    def shoulders(self, stuff=None, hooded=True):
        """The shirt where a vest leaves it bare, for those without a cape. It comes before the belt.
        What a hood lies on is flat."""
        first = len(self.m.parts)
        self.body.shirt(stuff or self.CLOTH)
        for i in range(first, len(self.m.parts)):
            name, v, faces, _, bind, tint = self.m.parts[i]
            if name == 'breast':  # Rowan's exposed neckline shares the hands' complexion.
                self.m.parts[i] = (name, v, faces, self.flesh, bind, tint)
            q = self.s.chest(v)
            self.keep(((np.abs(q[:, 0]) > 9) | (q[:, 2] > 148)) & (q[:, 2] > 119), i, 'bare ' + name)
            self.press(i, self.form, .4, lambda q: ramp(1.5, -.5, self.armhole(q)) * ramp(154, 150, q[:, 2]))
            if hooded:
                self.press(i, self.yoke, .2, lambda q: ramp(140, 147, q[:, 2]))
        self.m.parts[first:] = [p for p in self.m.parts[first:] if len(p[1])]  # Of its belt nothing is left.

    def cord(self, name, points, radii, stuff, bone, sides=6):
        """A thin line drawn as a tube. A cast loses what is thinner than its grid."""
        p = np.asarray(points, float)
        radii = np.broadcast_to(np.asarray(radii, float), (len(p),))
        way = np.gradient(p, axis=0)
        v = []
        for o, d, r in zip(p, way, radii):
            f = axes(norm(d), (0, 1, 0) if abs(norm(d)[1]) < .9 else (1, 0, 0))
            a = np.arange(sides) * 2 * np.pi / sides
            v.append(o + (np.cos(a)[:, None] * f[:, 0] + np.sin(a)[:, None] * f[:, 1]) * r)
        n = len(p)
        faces = [(i * sides + k, i * sides + (k + 1) % sides, (i + 1) * sides + (k + 1) % sides, (i + 1) * sides + k) for i in range(n - 1) for k in range(sides)]
        faces += [tuple(range(sides))[::-1], tuple((n - 1) * sides + k for k in range(sides))]
        self.m.fixed[name] = 1e9
        self.m.add(np.vstack(v).astype(R), faces, stuff, bone, name=name)

    def fins(self, name, arrows, stuff, bone, long=11., high=2.5, thick=.32, count=3):
        """The feathers of arrows, as (nock, way, turn). Each is a slip of vane cut on the slant."""
        rows = [(-long, .30), (-long * .80, high * .80), (-long * .55, high), (-long * .18, high * .96), (0, high * .62), (.2, .30)]
        v, faces = [], []
        for nock, way, turn in arrows:
            f = axes(norm(way), (0, 1, 0) if abs(norm(way)[1]) < .9 else (1, 0, 0))
            for k in range(count):
                a = turn + 2 * np.pi * k / count
                out, side = f[:, 0] * np.cos(a) + f[:, 1] * np.sin(a), f[:, 1] * np.cos(a) - f[:, 0] * np.sin(a)
                at = len(v)
                for z, h in rows:
                    for r, w in ((.2, thick), (h, thick * .45)):
                        for sign in (1, -1):
                            v.append(np.asarray(nock) + f[:, 2] * z + out * r + side * w * sign)
                m = len(rows)
                for i in range(m - 1):
                    q = at + i * 4
                    # 0 and 1 are the two sides at the shaft, 2 and 3 at the outer edge.
                    faces += [(q, q + 2, q + 6, q + 4), (q + 3, q + 1, q + 5, q + 7), (q + 2, q + 3, q + 7, q + 6), (q + 1, q, q + 4, q + 5)]
                e = at + (m - 1) * 4
                faces += [(at + 1, at + 3, at + 2, at), (e, e + 2, e + 3, e + 1)]
        v = np.array(v, R)
        self.m.fixed[name] = 1e9
        self.m.add(v, outward(v, faces, 4 * len(rows)), stuff, bone, name=name)

    def hose(self, side, stuff=None, down=5.):
        """A trouser leg. `down` is how far below the knee it goes before a boot hides it."""
        self.body.trousers(side, stuff or self.UNDER)
        self.keep(self.s.shin[side](self.m.parts[-1][1])[:, 2] < down + 3)

    def hand(self, side, pose='grip', bar=None, thick=1.75, skin=None, forearm=False, **more):
        """A hand and, if it shows, the forearm. The near one closes around what stands on the ground."""
        if pose == 'grip' and bar is None and side == NEAR:
            bar = self.haft()[1]
        hand = Hand(self.m, self.s, side, pose, bar, thick, fine=self.fine, **more)
        hand.cast(skin or self.flesh, forearm)
        return hand

    def bell(self, side, stuff, name='bell', top=4., end=1., wide=7.5, drop=15., folds=5, **edge):
        """A wide sleeve that opens below the elbow and hangs from the wrist."""
        s, tag, A = self.s, SIDE[side], self.s.fore[side]
        k = s.girth

        def surface(u, v):
            a = u * 2 * np.pi
            x, y = np.cos(a), np.sin(a)
            r = (6.3 + wide * v ** 1.5 + (.25 + .9 * v) * np.sin(a * folds + 2.2 * v + side)) * k
            p = A.a + (top + (A.long + end - top) * v)[:, None] * A.z + (r * x)[:, None] * A.x + (r * y)[:, None] * A.y
            low = np.clip(-(x * A.x[2] + y * A.y[2]), 0, 1)
            p[:, 2] -= drop * low ** 1.5 * v ** 2.2
            return p

        def bind(p, uv):
            w = ramp(.35, 0, uv[:, 1]) * .6
            return {'Bicep' + tag: w, 'Elbow' + tag: 1 - w}
        self.hang(name + tag, surface, stuff, bind, lean=False, nu=84, nv=50, thick=.55, sides=False, **edge)

    def crystal(self, at, up, r, high, low, name, bone, stuff=None, turn=0.):
        """A stone with six sides and two points. Its planes catch the light one by one."""
        up = norm(up)
        M = axes(up, (0, 1, 0) if abs(up[1]) < .9 else (0, 0, 1))
        at = arr(*at)

        def shape(P):
            q = (P - at) @ M
            z = q[:, 2]
            six = np.max([np.abs(q[:, 0] * np.cos(a) + q[:, 1] * np.sin(a)) for a in np.arange(3) * np.pi / 3 + turn], 0)
            top = six * high + z * r - r * high
            bottom = six * low - z * r - r * low
            return np.maximum(six - r * .86, np.maximum(top / np.hypot(high, r), bottom / np.hypot(low, r)))

        def fire(q, n, col, m):
            p = (q - at) @ M
            facet = np.abs(n @ norm(arr(.3, .7, .5)))
            core = ramp(1., 0., length(p[:, :2]) / r)
            col = col * (.62 + .75 * facet + .35 * core)[:, None] + (facet ** 6 * .5)[:, None]
            return np.clip(col, 0, 1)
        reach = np.abs(M) @ arr(r, r, max(high, low)) + 1.5
        self.cast(shape, at, reach, .2, stuff or self.gem, bone, fire, name=name)

    def onshoulder(self, side):
        """The middle of a shoulder, and its frame: away from the body, forward and up."""
        frame = self.s.chest.frame
        out = norm(frame @ arr(side, .10, 0))
        up = norm(arr(-side * .06, -.04, 1) - out * float(arr(-side * .06, -.04, 1) @ out))
        return self.s.shoulder[side] + out * (.4 if self.woman else 1.6) + arr(0, 0, -.6), np.column_stack([out, np.cross(up, out) * side, up]).astype(R)

    def headroom(self, P):
        """How far a place is from what the head wears."""
        return self.cowled(self.local(P)) * self.G

    def aside(self, P, side, chest):
        """The same for a part on a shoulder that goes by so much with the `chest`, wherever the arm
        is: down, straight ahead or out to the side."""
        h, room, much = arr(*self.m.bones['Bicep' + SIDE[side]][0]), self.headroom(P), np.hypot(chest, 1 - chest)
        x, y, z = (P - h).T
        c, s = np.cos(np.deg2rad(72)), -side * np.sin(np.deg2rad(72))
        for arm in ((x, -z, y), (c * x + s * z, y, c * z - s * x)):
            room = np.minimum(room, self.headroom((h + chest * (P - h) + (1 - chest) * np.stack(arm, -1)).astype(R)) / much)
        return room

    def pauldron(self, side, name, big, LAMES, stuff, guard=True, winged=False, chest=None, clear=None):
        """Plates over a shoulder. LAMES are the first and the last angle of each one from the top of the
        shoulder, its lift and its width. The larger they are, the more they stay with the `chest`, or a
        raised arm would push them into the face. They end so far from the head as `clear` says."""
        tag, (o, M) = SIDE[side], self.onshoulder(side)
        big *= (1.04 if side == NEAR else 1.) * (.75 if self.woman else 1.)
        chest = chest or (.64 if winged else .42)

        def shell(P, i):
            q = (P - o) @ M / big
            x, y, z = q[:, 0], np.abs(q[:, 1]), q[:, 2]
            grow = LAMES[i][2]
            r = np.sqrt(x * x + z * z)
            a = np.degrees(np.arctan2(x, z))
            # Each lame flares at its foot, so the next one tucks beneath it.
            flare = 1.5 * ramp(LAMES[i][1] - 34, LAMES[i][1] + 8, a)
            d = egg(q, (0, 0, 0), (13.0 + grow, 13.6 + grow, 12.6 + grow)) - flare
            d = smax(d, r * .86 + y * .51 - (12.5 + grow + flare), .4)
            return d * big, a, y

        def edges(i, a, y, cut):
            lo, hi, _, wide = LAMES[i]
            point = 11 - 1.5 * np.minimum(y, 12)
            return np.maximum(np.maximum(np.maximum((lo - a + .9 * y * (i > 0)), (a - hi - point)) * .20, (y - wide) * .8) * big, cut)

        def near(P):
            return -99. if clear is None else clear - self.aside(P, side, chest)

        def steel(P):
            g, cut = None, near(P)
            for i in range(len(LAMES)):
                d, a, y = shell(P, i)
                p = plate(d, edges(i, a, y, cut), 0, .95, .3)
                if i == 0:  # Two gouges beside the keel.
                    p = smax(p, -np.maximum(length(np.stack([y - 4.4 - .02 * np.abs(a - 10), (d - .5)], -1)) - .36, np.abs(a - 8) * .2 - 7), .2)
                g = p if g is None else np.minimum(g, p)
            return g

        def brass(P):
            g, cut = None, near(P)
            for i in range(len(LAMES)):
                d, a, y = shell(P, i)
                p = border(d, edges(i, a, y, cut), 0, 1.65, 1.6 if i == 0 else 1.3, .35)
                g = p if g is None else np.minimum(g, p)
            d, a, y = shell(P, 0)
            keel = np.maximum(smax(np.abs(d - .4) - 1.2, d + y * .9 - 1.75, .15), np.maximum(-38 - a, a - 66) * .2)
            studs = np.maximum(nearest(np.stack([a * .22, y, d], -1), [(-6.4, 8.4, .5), (3.6, 9.4, .5)], .85), -d)
            return np.minimum(g, np.maximum(np.minimum(keel, studs), cut))

        def fence(P):
            """A standing plate that turns a blade away from the neck."""
            q = (P - o) @ M / big
            w = q[:, 0] + 6.2 + .016 * q[:, 1] ** 2 + .16 * (q[:, 2] - 8)
            e = outline(np.stack([q[:, 1], q[:, 2]], -1), [(-9.0, 7.5), (9.0, 7.5), (10.6, 12.6), (5.0, 16.0), (0, 20.0), (-5.0, 16.0), (-10.6, 12.6)])
            return w, np.maximum(e, near(P))
        bind = {'Chest': chest, 'Bicep' + tag: 1 - chest}
        mid, reach = o + arr(0, 0, 1), np.array([20, 19, 22]) * max(1, big)

        def body(P):
            g = steel(P)
            return np.minimum(g, plate(*fence(P), -.4, .9, .2)) if guard else g

        def edged(P):
            g = brass(P)
            return np.minimum(g, (lambda w, e: np.sqrt(w * w + e * e) - .72)(*fence(P))) if guard else g
        self.cast(body, mid, reach, .30, stuff, bind, scars(.45, 81 + side), name=name + tag)
        self.cast(edged, mid, reach, .25, self.plate if winged else self.trim, bind, name=name + ' trim' + tag)
        for k, (lean, long, wide, x, z) in enumerate(((34, 27, 4.4, 4.0, 11.6), (45, 22, 4.4, 7.6, 9.6), (57, 17.5, 4.0, 10.6, 6.6)) if winged else ()):
            a = np.deg2rad(lean)
            self.feather(f'{name} wing{tag}{k}', o + M @ (arr(x, -1. - k, z) * big), M @ arr(np.sin(a), -.28, np.cos(a)), arr(side * .25, .95, .15), long * big / 1.2, wide * big / 1.2,
                         self.trim, bind, bend=2.5, bow=side * 6., thick=.95, cut=0.)
        if winged:
            self.diamond(o + M @ (arr(9.6, 9.2, 5.4) * big), M @ arr(.62, .74, .30), 3.6, bind, name + ' stone' + tag)

    # What the near hand holds. It stands on the ground, so the hand rests on it.
    def haft(self):
        top, foot = self.s.grip[NEAR], arr(*self.FOOT)
        return foot, norm(top - foot)

    def shoe(self, q, grow=0.):
        """A pointed shoe. q runs across, along and up from under the ankle."""
        y = q[:, 1]
        wide = profile(y, [(-8, 2.9), (-5, 4.4), (0, 4.8), (8, 6.0), (14, 6.0), (18, 4.5), (22.8, .8)]) + grow
        high = profile(y, [(-8, 6.5), (-3, 11), (3, 10.5), (8, 7.4), (14, 5.2), (19, 3.9), (23, 1.9)]) + grow
        r = np.sqrt((q[:, 0] / np.maximum(.4, wide)) ** 2 + (np.maximum(0, q[:, 2] - 1.6) / np.maximum(.4, high - 1.6)) ** 2)
        d = (r - 1) * np.minimum(wide, high) * .75
        return d

    def ground(self, side):
        """The frame of a shoe: its origin on the ground and its columns across, along and up."""
        t, ankle = self.s.toe[side], self.s.ankle[side]
        return arr(ankle[0], ankle[1], 0), np.column_stack([np.array([t[1], -t[0], 0]) * (1 if side > 0 else 1), t, (0, 0, 1)]).astype(R) * (.90 if self.woman else 1.)

    def boot(self, side, stuff, top=8., cuff=None, straps=(), sole=None, name='boot'):
        """A soft boot to `top` below the knee. `cuff` folds its edge over. `straps` are heights down the shin."""
        s, tag = self.s, SIDE[side]
        S, (o, M) = s.shin[side], self.ground(side)
        K, F, k = 'Leg' + tag + 'Shin', 'Leg' + tag + 'Foot', .90 if self.woman else 1.
        lo, hi = np.minimum(s.knee[side], s.ankle[side]) - 14, np.maximum(s.knee[side], s.ankle[side]) + 12
        lo[2], reach = -1, o + s.toe[side] * 25
        lo, hi = np.minimum(lo, reach - 8), np.maximum(hi, reach + 8)

        def foot(P, grow=0.):
            q = (P - o) @ M / k ** 2
            y = q[:, 1]
            d = smax(self.shoe(q, grow), np.maximum(-8.3 - grow - y, y - 23 - grow), 1.2)
            return q, d

        def shaft(b):
            z = b[:, 2]
            d = round_limb(b, [(0, 8.4), (6, 8.7), (14, 8.6), (24, 7.4), (34, 6.1), (40, 5.7), (46, 6.4)])
            # Leather gathers where the ankle bends and hangs a little below the knee.
            around = np.arctan2(b[:, 0], b[:, 1])
            sag = .34 * np.sin(z * 1.35 + 1.6 * np.sin(around + z * .1)) * ramp(20, 34, z) * ramp(46, 39, z)
            sag += .22 * np.sin(z * .62 + 2.2 * np.sin(around * 1. + 1)) * ramp(8, 16, z)
            return d - sag

        def leather(P):
            b = S(P)
            q, f = foot(P)
            crease = .22 * np.sin(q[:, 1] * 1.5 + .5 * np.abs(q[:, 0])) * ramp(3, 6, q[:, 1]) * ramp(15, 11, q[:, 1])
            d = smin(shaft(b), f - crease, 2.2)
            d = np.maximum(d, top - b[:, 2])
            hollow = np.maximum(shaft(b) + .9, top - 2 - b[:, 2] + 0 * d)
            return np.maximum(smax(d, -np.maximum(hollow, b[:, 2] - top - 3), .3), 1.2 - P[:, 2])

        def bind(v):
            w = ramp(S.long - 6, S.long + 1.5, S(v)[:, 2])
            return {K: 1 - w, F: w}
        self.m.cast(leather, lo, hi, .36 * self.fine, stuff, bind, name=name + tag)
        self.cast(lambda P: (lambda q, d: cmax(d, np.maximum(q[:, 2] - 1.7, -q[:, 2]), .3))(*foot(P, .5)), o + s.toe[side] * 8 + arr(0, 0, 1), (19, 20, 3), .4, sole or GRIP, F, name='sole' + tag)
        if cuff is not None:
            def fold(P):
                b = S(P)
                z = b[:, 2]
                low = top + 7.5 + 2.6 * np.cos(np.arctan2(b[:, 0], b[:, 1]))
                d = shaft(b) - .75 - .085 * np.maximum(0, z - top)
                return cmax(np.abs(d) - .55, np.maximum(top - .6 - z, z - low), .35)

            def hem(P):
                b = S(P)
                low = top + 7.5 + 2.6 * np.cos(np.arctan2(b[:, 0], b[:, 1]))
                return rim(shaft(b) - .75 - .085 * np.maximum(0, b[:, 2] - top), b[:, 2] - low, .0, .62)
            self.m.cast(fold, lo, hi, .36 * self.fine, cuff, K, name=name + ' cuff' + tag)
            self.m.cast(hem, lo, hi, .32 * self.fine, self.trim, K, name=name + ' hem' + tag)
        if straps:
            def strap(P):
                b = S(P)
                z = np.min([np.abs(b[:, 2] - t + .10 * b[:, 0]) for t in straps], 0)
                return cmax(np.abs(shaft(b) - .35) - .45, z - 1.15, .25)

            def buckle(P):
                b = S(P)
                out = None
                for t in straps:
                    z, x = b[:, 2] - t + .10 * b[:, 0], b[:, 1] - 1.5
                    e = np.maximum(np.abs(z) - 1.75, np.abs(x) - 1.5)
                    d = np.maximum(np.maximum(e, -e - .75), np.maximum(np.abs(shaft(b) - .9) - .42, -b[:, 0]))
                    out = d if out is None else np.minimum(out, d)
                return out
            self.m.cast(strap, lo, hi, .32 * self.fine, HIDE, K, name=name + ' straps' + tag)
            self.m.cast(buckle, lo, hi, .26 * self.fine, self.trim, K, name=name + ' buckles' + tag)

    def girdle(self, stuff=None, z=109.2, half=2.1, stitch=0xc7a06a):
        """A belt over the join of coat and trousers, with the stone of the class for a buckle."""
        s = self.s

        def waist(q):
            return self.form(s.hips.carry(np.stack([q[:, 0], q[:, 1], np.full(len(q), z - 3, R)], -1)).astype(R))

        def strap(P):
            q = s.hips(P)
            d = waist(q)
            return cmax(np.abs(d - 1.5) - .55, np.abs(q[:, 2] - z + .06 * np.abs(q[:, 0])) - half, .3)
        self.cast(strap, (0, 0, z - 1), (24, 24, 6), .32, stuff or HIDE, 'Body', stitched(z, half - .55, stitch), name='belt')
        y = 6.
        for _ in range(24):
            y += float(3.0 - waist(arr(0, y, z)[None])[0]) * .8
        self.diamond(s.hips.at(0, y, z - .4), s.hips.frame @ arr(0, 1, .02), 3.6, 'Body', 'buckle', 1.15)

    def diamond(self, at, face, size, bone, name, broad=.8, deep=.42):
        """The sign that every class wears: a cut stone in a folded seat."""
        f, k = axes(norm(face)), size / 3.6

        def way(P):
            q = (P - at) @ f / k
            return q, np.abs(q[:, 0]) / broad + np.abs(q[:, 1])
        self.cast(lambda P: (lambda q, r: cmax(np.abs(q[:, 2] - .2 + .16 * r) - .6, np.abs(r - 3.6) * .75 - .75, .2))(*way(P)), at, np.full(3, 6.5 * k), .2 * max(1, k * .8), self.trim, bone, name=name)
        self.cast(lambda P: (lambda q, r: np.maximum(np.maximum((r - 2.9) * .75, (q[:, 2] + deep * r - 1.6) * .9), -q[:, 2] - .8))(*way(P)), at, np.full(3, 5.5 * k), .2 * max(1, k * .8), self.gem, bone, name=name + ' stone')

    def pouch(self, name, at, face, size=(3.6, 3.9, 2.1), stuff=None, side=NEAR):
        """A bag with a flap and a stud on the belt. Somebody lives in this gear."""
        s, half = self.s, arr(*size)
        way = np.arctan2(at[0], at[1])
        r = float(self.trunk.around(way, 107)) + half[2] + 1.9
        for _ in range(6):  # It hangs outside of the coat, however wide the hips under that are.
            o = s.hips.at(np.sin(way) * r, np.cos(way) * r, at[2] - half[1] * .5)
            r += max(0., half[2] * .8 + 2.6 - float(self.body.torso(o[None].astype(R))[0]))
        o, g = s.hips.at(np.sin(way) * r, np.cos(way) * r, at[2]), axes(face)
        bind = {'Body': .7, 'Leg' + SIDE[side]: .3}

        def bag(P):
            q = (P - o) @ g
            body = box(q, half, 1.0)
            flap = np.maximum(box(q - arr(0, half[1] * .36, .35), half * arr(1.08, .74, 1.05), .8), -box(q, half - .1, 1.0))
            return np.minimum(body, np.maximum(flap, -(q[:, 1] + .18 * np.abs(q[:, 0]) + .2)))
        big = float(half.max()) * 1.5 + 2
        self.cast(bag, o, (big,) * 3, .28, stuff or HIDE, bind, name=name)
        self.cast(lambda P: ball((P - o) @ g, (0, .2, half[2] + .6), .62), o + g @ arr(0, .2, half[2] + .6), (2, 2, 2), .2, self.trim, bind, name=name + ' stud')

    # Cloth that hangs.
    def hang(self, name, surface, stuff, bind, lean=None, nu=60, nv=70, thick=.55, over=None, clear=1.5, piping=1.2, sides=True, start=0., signs=(), dye=None):
        """A sheet of cloth drawn in the space of the hips or the chest, or in open space if `lean` is
        False. bind gets points and (u, v). It falls over the form `over` instead of through it. `piping`
        is the width of its hem, which begins at `start`, and `signs` are strokes of the color `dye` on its
        outer side."""
        v, f, uv = sheet(surface, nu, nv, thick)
        v = v.astype(R) if lean is False else (lean or self.s.hips).carry(v).astype(R)
        if over:
            a, b = np.split(v, 2)
            mid = (a + b) / 2
            push = (hung(mid.reshape(nu, nv, 3), over, clear).reshape(-1, 3) - mid)
            v = np.vstack([a + push, b + push]).astype(R)
        self.m.add(v, f, stuff, (lambda p: bind(p, uv)) if callable(bind) else bind, dusty(uv), name)
        cloth = self.m.parts[-1]
        self.weigh(cloth, nu, nv)
        if signs:
            self.sign(cloth, nu, nv, signs, dye or self.gem)
        if piping:
            self.pipe(cloth, nu, nv, self.hem, piping, sides, start)

    def weigh(self, cloth, nu, nv):
        """A sheet gets points by its size. Its grid is much coarser than a cast, so an even share is too few."""
        p = cloth[1][:nu * nv].reshape(nu, nv, 3)
        self.m.fixed[cloth[0]] = max(90, int(np.linalg.norm(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)), axis=-1).sum() / 6))

    def pipe(self, cloth, nu, nv, stuff, wide=1.2, sides=True, start=0.):
        """A hem folded around the edge of a sheet, down one side, along the bottom and up the other. It is
        sewn on, because a painted one is smeared when the cloth is thinned."""
        name, v, _, _, bind, _ = cloth
        a, b = (half.reshape(nu, nv, 3).astype(float) for half in np.split(v, 2))
        mid, out = (a + b) / 2, b - a
        thick = np.linalg.norm(out, axis=-1, keepdims=True)
        out /= np.maximum(1e-6, thick)
        rows = [*range(int(start * (nv - 1)), nv - 2, 3)] if sides else []
        way = [(0, j) for j in rows] + [(i, nv - 1) for i in (*range(0, nu - 1, 2), nu - 1)] + [(nu - 1, j) for j in rows[::-1]]
        i, j = np.array(way).T
        x, y = ((i == 0) * 1 - (i == nu - 1) * 1) * bool(sides), (j == nv - 1) * -1
        into = mid[i + 2 * x, j + 2 * y] - mid[i, j]
        into /= np.linalg.norm(into, axis=1, keepdims=True)
        into *= np.where((x != 0) & (y != 0), 1.35, 1.)[:, None]
        n, h = out[i, j], thick[i, j] / 2 + .28
        ring = np.stack([mid[i, j] + into * s * (wide if s > 0 else .25) + n * h * t for s, t in ((-1, 1), (1, 1), (1, -1), (-1, -1))], 1)
        k = len(way)
        faces = [(4 * r + c, 4 * r + (c + 1) % 4, 4 * r + 4 + (c + 1) % 4, 4 * r + 4 + c) for r in range(k - 1) for c in range(4)] + [(3, 2, 1, 0), tuple(4 * k - 4 + c for c in range(4))]
        p = ring.reshape(-1, 3)
        if sum(float(p[f[0]] @ np.cross(p[f[1]], p[f[2]]) + p[f[0]] @ np.cross(p[f[2]], p[f[3]])) for f in faces) < 0:
            faces = [f[::-1] for f in faces]
        self.m.fixed[name + ' hem'] = 1e9
        self.m.add(p.astype(R), faces, stuff, {key: w[np.repeat(i * nv + j, 4)] for key, w in bind.items()}, None, name + ' hem')

    def sign(self, cloth, nu, nv, strokes, stuff, leaf=False):
        """Strokes sewn on the outer side of a sheet: from (u, v) to (u, v) and so many centimeters wide. A
        `leaf` is broad at the top and ends in a point."""
        name, v, _, _, bind, _ = cloth
        a, b = (half.reshape(nu, nv, 3).astype(float) for half in np.split(v, 2))
        if np.linalg.norm(a[..., :2], axis=-1).mean() > np.linalg.norm(b[..., :2], axis=-1).mean():
            a, b = b, a
        size = arr(nu - 1, nv - 1)

        def on(grid, uv):
            at = np.clip(uv, 0, .9999) * size
            i, j = at.astype(int).T
            s, t = (at - at.astype(int)).T[..., None]
            return (grid[i, j] * (1 - s) + grid[i + 1, j] * s) * (1 - t) + (grid[i, j + 1] * (1 - s) + grid[i + 1, j + 1] * s) * t
        points, faces, near = [], [], []
        for p, q, wide in strokes:
            p, q = np.array(p, float), np.array(q, float)
            c = (p + q) / 2
            du, dv = (on(b, (c + d)[None])[0] - on(b, (c - d)[None])[0] for d in (np.array([.02, 0]), np.array([0, .02])))
            du, dv, n = du / .04, dv / .04, norm((on(b, c[None]) - on(a, c[None]))[0])
            across = norm(np.cross(n, (q - p) @ np.stack([du, dv]))) * wide / 2
            aside = np.array([across @ du / (du @ du), across @ dv / (dv @ dv)])

            def stroke(s, t):
                uv = p + (q - p) * s[:, None] + aside * ((2 * t - 1) * (np.sin(np.pi * (.03 + .96 * s) ** .6) ** .8 if leaf else 1))[:, None]
                near.append(uv)
                return on(b, uv) + n * (.5 if leaf else .12)
            w, f, _ = sheet(stroke, max(3, int(np.linalg.norm((q - p) @ np.stack([du, dv])) / 1.2)), 3, .9 if leaf else .5)
            faces += [tuple(i + sum(map(len, points)) for i in face) for face in f]
            points.append(w)
            near[-1] = np.vstack([near[-1]] * 2)
        i, j = np.rint(np.clip(np.vstack(near), 0, 1) * size).astype(int).T
        self.m.fixed[name + ' sign'] = 1e9
        self.m.add(np.vstack(points).astype(R), faces, stuff, {key: w[i * nv + j] for key, w in bind.items()}, None, name + ' sign')

    @staticmethod
    def coat_bones(lag=.62, high=.30):
        """Skirts of a coat: the belt holds them, the legs push them and the wind has the rest."""
        def bind(p, uv):
            w = ramp(.02, high, uv[:, 1])
            x = ramp(-6, 6, p[:, 0])
            return {'Body': 1 - w, 'CoatNear': w * lag * (1 - x), 'CoatFar': w * lag * x, 'LegNear': w * (1 - lag) * (1 - x), 'LegFar': w * (1 - lag) * x}
        return bind

    def skirt(self, name, stuff, a0, a1, top, hem, flare=.22, pleats=9., deep=1.4, lift=0., point=0., swing=0., nu=70, nv=60, thick=.6, seed=0., **edge):
        """Part of a coat below the belt, from one angle to another. 0 is the front and 90 the shield side.
        `point` lets the middle of its hem hang lower, `swing` throws the hem to the back."""
        def surface(u, v):
            a = np.deg2rad(a0 + (a1 - a0) * u)
            z = top - (top - hem) * v
            drop = top - z
            fold = np.sin(np.deg2rad(a0 + (a1 - a0) * u) * pleats + seed + .8 * np.sin(v * 2.5 + seed)) * deep * ramp(.05, .8, v)
            fold += .35 * np.sin(np.deg2rad(a0 + (a1 - a0) * u) * pleats * 2.3 + seed * 2) * ramp(.2, 1, v)
            r = lift + flare * drop + fold
            z = z - point * (1 - np.abs(2 * u - 1)) ** .9 * v ** 3
            r = r + self.trunk.around(a, 107) + 1.2
            return np.stack([np.sin(a) * r, np.cos(a) * r - swing * v ** 2, z], -1)
        self.hang(name, surface, stuff, self.coat_bones(), nu=nu, nv=nv, thick=thick, over=self.below, clear=1.7 + 1.3 * lift, **edge)

    def tabard(self, stuff, width=15., hem=54., name='tabard', grow=6.5, back=False, flare=0., **edge):
        sign, y0 = -1 if back else 1, self.trunk.around(0, 107) + 2.4 if flare else 18.6

        def surface(u, v):
            x = (u - .5) * (width + grow * v)
            z = 103 - (103 - hem) * v - 2.6 * (1 - np.abs(u * 2 - 1)) * v ** 6
            pleat = np.sin((u * 2.5 + .18 * v) * 2 * np.pi + .6) * (.25 + 1.5 * v) + .5 * np.sin(u * 17 + 3 * v) * v
            y = y0 + 1.9 * np.sin(v * 2.1) - .012 * x * x + pleat - 1.6 * v + flare * (103 - hem) * v
            return np.stack([sign * (x + .8 * v + 1.2 * np.sin(v * 3) * .4), sign * y, z], -1)

        def drape(p, uv):
            w = ramp(.04, .30, uv[:, 1])
            x = ramp(-5, 5, p[:, 0])
            return {'Body': 1 - w, 'CoatNear': w * (1 - x), 'CoatFar': w * x}
        self.hang(name, surface, stuff, drape, nu=46, nv=84, thick=.5, over=self.below, clear=2.4, **edge)

    # The layered collar in every crest.
    def cone(self, q):
        """Off the shoulders and up around the neck."""
        x, y, z = q[:, 0], q[:, 1] + 1.0, q[:, 2]
        wide = profile(z, [(140, 19), (148, 19), (153, 17), (157, 13.8), (161, 10.6), (166, 9.4)])
        deep = profile(z, [(140, 13), (147, 12.3), (153, 10.9), (158, 9.7), (166, 9.4)])
        return (np.sqrt((x / wide) ** 2 + (y / deep) ** 2) - 1) * np.minimum(wide, deep) * .85

    def cowl(self, stuff, rings=((158.5, 9.4, 2.5), (161.6, 8.5, 2.3), (164.4, 8.0, 1.9)), name='wool'):
        """Folds of cloth around the neck."""
        lean = self.s.chest

        def wool(P):
            q = lean(P)
            d = None
            a = np.arctan2(q[:, 0], q[:, 1])
            for k, (z, r, w) in enumerate(rings):
                ring = length(np.stack([length(np.stack([q[:, 0], (q[:, 1] + 1) * 1.02], -1)) - r - .5 * np.sin(a * 3 + k * 2.1), (q[:, 2] - z - .9 * np.sin(a * 2 + k) - .7 * np.cos(a)) * 1.1], -1)) - w * (1 + .10 * np.sin(a * 5 + k))
                d = ring if d is None else smin(d, ring, .5)
            return d * .85 - .12 * np.sin(q[:, 2] * 3.1 + 2 * np.sin(a * 4))
        z = np.array([r[0] for r in rings])
        self.cast(wool, lean.at(0, 0, z.mean()), (17, 17, (z.max() - z.min()) / 2 + 5), .34, stuff, {'Chest': .75, 'Head': .25}, weave, name=name)

    def mantle(self, stuff, low=((0, 131), (9, 139), (17, 143), (24, 139)), lift=3.0, name='mantle', back=136., band=1.5, fold=.8):
        """A cape for the shoulders alone, cut to a point in front. `low` is its hem at each distance from the middle."""
        lean = self.s.chest

        def form(P):
            q = lean(P)
            a = np.arctan2(q[:, 0], q[:, 1])
            # It lies flat on the shoulder and falls straight from its edge, in a few folds that open
            # toward the hem. It does not close under the arm, or it would look like a ball.
            d = self.yoke(P)
            for h in (4., 8., 12., 16.):
                d = smin(d, self.yoke(P + lean.frame[:, 2] * h) + .06 * h, 1.5)
            drop = ramp(152, 134, q[:, 2])
            return q, d - .5 * drop - (np.sin(a * 9 + 1.3 * np.sin(a * 3)) * fold + .3 * np.sin(a * 21 + 2)) * drop

        def hem(q):
            x = np.abs(q[:, 0])
            front = ramp(-8, 5, q[:, 1])
            z = profile(x, low) * front + (back + .20 * x) * (1 - front)
            return np.maximum((z - q[:, 2]) * .8, q[:, 2] - 163)

        def cape(P):
            q, d = form(P)
            return plate(d, hem(q), lift, 1.1, .3)

        def edge(P):
            q, d = form(P)
            return np.maximum(border(d, hem(q), lift, 2.1, band, .35), q[:, 2] - 158)
        self.shawl = lambda P: form(P)[1]  # For what lies on it.
        mid = lean.at(0, 0, 145)
        both = self.over_shoulders()
        self.cast(cape, mid, (36, 34, 21), .36, stuff, both, weave, name=name)
        self.cast(edge, mid, (36, 34, 21), .30, self.hem, both, name=name + ' hem')

    def leaves(self, name, rows, stuff, lift=3.2, tint=None):
        """Leaves that lie on a mantle around the neck in rows, each row over the next. A row is where it starts and ends,
        measured along the shoulder, how many there are, half their width, how far their points stand off,
        and its turn. Gives back their points."""
        lean, over = self.s.chest, self.yoke
        v, faces, places, below = [], [], [], None
        # Each step needs the distance to the shoulder and a centered
        # difference on each axis. Evaluate all seven samples together.
        offsets = np.vstack((np.zeros(3), np.eye(3), -np.eye(3))).astype(R) * .4
        nu, nv = 7, 11
        for i, (r0, r1, count, wide, stand, turn) in reversed(list(enumerate(rows))):
            a = (np.arange(count) + turn) * 2 * np.pi / count
            out = np.stack([np.sin(a), np.cos(a), np.zeros(count)], -1) @ lean.frame.T
            p, paths = lean.carry(np.stack([np.sin(a) * 9, np.cos(a) * 9 - 1.5, np.full(count, 157.)], -1)), []
            for step in range(int(r1 / .5) + 1):
                for _ in range(3 if step else 24):  # Back onto the cloth.
                    samples = (p + offsets[:, None]).reshape(-1, 3).astype(R)
                    distances = over(samples).reshape(7, count)
                    d = distances[0]
                    n = (distances[1:4] - distances[4:]).T.copy()
                    n /= np.maximum(1e-3, np.linalg.norm(n, axis=1, keepdims=True))
                    p = p - n * np.clip(d, -2, 2)[:, None] * .8
                way = out - lean.frame[:, 2] * .55
                way = way - n * (way * n).sum(1, keepdims=True)
                way /= np.maximum(1e-3, np.linalg.norm(way, axis=1, keepdims=True))
                paths.append((p, n, way))
                p = p + way * .5
            t, u = np.linspace(0, 1, nv), np.linspace(-1, 1, nu)
            at = np.round((r0 + (r1 - r0) * t) / .5).astype(int)
            o, n = (np.stack([paths[k][j] for k in at], 1) for j in range(2))
            for _ in range(8):  # A leaf bends less than the body under it.
                for x in (o, n):
                    x[:, 1:-1] = x[:, 1:-1] * .5 + (x[:, :-2] + x[:, 2:]) * .25
            way = np.gradient(o, axis=1)
            n -= way * ((n * way).sum(-1, keepdims=True) / np.maximum(1e-6, (way * way).sum(-1, keepdims=True)))
            n, way = (x / np.maximum(1e-3, np.linalg.norm(x, axis=-1, keepdims=True)) for x in (n, way))
            broad = wide * np.interp(t, [0, .25, .5, .75, .9, 1], [.55, .92, 1., .74, .38, .03])
            side = np.abs(np.sin(a))[:, None] ** 2  # On the shoulders they stand, before the chest they lie.
            high = lift + (len(rows) - 1 - i) * .9 + stand * (.25 + .75 * side) * t ** 1.8
            across = np.cross(n, way)
            q = (o + n * high[..., None])[:, None] + (across * broad[:, None])[:, None] * u[None, :, None, None] - n[:, None] * (.16 * broad * np.abs(u)[:, None] ** 1.5)[None, ..., None]
            # Before the chest and behind it the cloth hangs straight where the body goes in. No leaf falls
            # behind it, and none falls behind the row below.
            push, free = np.zeros(high.shape), ramp(.8, .55, side)
            for _ in range(6):
                p = q + (n * push[..., None])[:, None]
                need = (lift - .35 - self.shawl(p.reshape(-1, 3).astype(R)).reshape(p.shape[:3])).max(1) * free
                if below is not None:
                    way = p[..., None, :] - below
                    up = (way * n[:, None, :, None]).sum(-1)
                    need = np.maximum(need, np.where(((way ** 2).sum(-1) - up ** 2 < 4) & (up > -4), .9 - up, 0).max((1, 3)))
                push = np.minimum(np.maximum.accumulate(push + np.clip(need, 0, 2), axis=1), 7)
            q = q + (n * push[..., None])[:, None]
            below = q.reshape(-1, 3)
            for leaf in q:
                k = sum(map(len, v))
                w, f, uv = sheet(lambda a_, b_, leaf=leaf: leaf.reshape(-1, 3), nu, nv, .7)
                v.append(w), places.append(uv), faces.extend(tuple(j + k for j in g) for g in f)
        uv = np.vstack(places)

        def paint(q, n, col, m):
            x, y = np.abs(uv[m['at'], 0] * 2 - 1), uv[m['at'], 1]
            rim_ = (x > .62) | (y > .86)
            col = col * (.72 + .55 * y - .22 * (x < .1))[:, None]
            return np.where(rim_[:, None], self.trim.base * .7 + self.trim.odd * .3, col), dict(rough=np.where(rim_, self.trim.rough, stuff.rough), metal=np.where(rim_, self.trim.metal, stuff.metal), glow=np.where(rim_, self.trim.glow, 0.))
        self.m.trim = self.trim
        self.m.fixed[name] = 1e9
        v = np.vstack(v).astype(R)
        self.m.add(v, outward(v, faces, 2 * nu * nv), stuff, self.over_shoulders(), tint or paint, name)
        return v

    def over_shoulders(self):
        s = self.s

        def bind(v):
            q = s.chest(v)
            w = ramp(13, 27, np.abs(q[:, 0])) * .75
            return {'Chest': 1 - w, 'BicepNear': w * (q[:, 0] < 0), 'BicepFar': w * (q[:, 0] >= 0)}
        return bind

    # The pointed hood that three crests share.
    def cowled(self, q):
        """The hood as a solid, in the space of the head. Two folded planes meet along the crown and
        run back into a point."""
        x = np.sqrt(q[:, 0] ** 2 + .15)
        y, z = q[:, 1], q[:, 2]
        p = np.stack([x, y, z], -1)
        d = egg(p, (0, -1.2, 0), (12.6, 14.6, 17.5))
        peak = rod(p, (0, -3.0, 9.5), (0, -14.0, 19.5), 9.0, .8)
        d = smin(d, peak, 5.5)
        # The folds: from the crown to the temple, and straight down past the ear.
        d = smax(d, (x * .66 + z * .75 - 15.6 - .10 * np.maximum(0, -y)) * .96, .9)
        d = smax(d, (x * .98 + y * .16 - z * .10 - 11.7), 1.1)
        # It narrows at the neck and spreads again on the collar.
        neck = np.sqrt((x / 1.02) ** 2 + ((y + 2.0) / 1.08) ** 2) - profile(z, [(-26, 14.0), (-20, 11.6), (-14, 10.4), (-8, 10.8), (0, 12)])
        return smin(smax(d, -13 - z, 1.), np.maximum(neck * .9, np.maximum(z + 6, -25 - z)), 3.)

    @staticmethod
    def mouth(q):
        """Its opening, a gable like the one in the crest. Negative inside."""
        x, z = np.abs(q[:, 0]), q[:, 2]
        wide = profile(z, [(-26, 1.2), (-20, 2.6), (-14, 5.8), (-8, 8.6), (-1, 9.6), (4, 9.4)])
        gable = (z - 10.6 + .62 * x) * .85
        return np.maximum(np.maximum((x - wide) * .95, gable), -y_front(q))

    def settle(self, P, q, d, lift, low, high):
        """A cloth hangs free from the head down to `high`. From `low` on it lies on the shoulders."""
        w, body = ramp(low, high, q[:, 2]), (self.yoke(P) - lift) / self.G
        return smin(d, body + 3 * np.maximum(0, q[:, 2] - high - 8), 1.) * w + body * (1 - w)

    def hood(self, stuff, name='hood'):
        def cloth(P):
            q = self.local(P)
            d = self.settle(P, q, self.cowled(q), 1.2, -22.5, -17)
            a = np.arctan2(q[:, 0], q[:, 1] + 2)
            calm = ramp(.5, 6, self.mouth(q)) * ramp(-22, -17, q[:, 2])
            d = d - .34 * calm * np.sin(q[:, 2] * .9 + 2.2 * np.sin(a * 2.)) * ramp(6, -10, q[:, 2]) - .16 * calm * np.sin(a * 13 + q[:, 2] * .2) * ramp(-6, -18, q[:, 2])
            return plate(d, np.maximum(-self.mouth(q) - 9 * ramp(-17, -19, q[:, 2]), -24 - q[:, 2]), 0, 1.15, .4) * self.G

        def edge(P):
            q = self.local(P)
            d, e = self.cowled(q), -self.mouth(q)
            g = np.maximum(border(d, e, .1, 1.9, 1.7, .5, .5), -19 - q[:, 2])
            # A raised seam runs from the gable back over the crown.
            seam = np.maximum(np.sqrt(q[:, 0] ** 2 + (d - .55) ** 2) - .42, np.maximum(1 - q[:, 2], e + .5))
            return np.minimum(g, seam) * self.G

        def bind(v):
            w = ramp(-9, -21, self.local(v)[:, 2])
            return {'Head': 1 - w, 'Chest': w}
        mid = self.onhead(0, -2, -2)
        self.cast(cloth, mid, (19, 21, 26), .30, stuff, bind, weave, name=name)
        self.cast(edge, mid, (19, 21, 26), .24, self.hem, bind, name=name + ' rim')
        self.visage(self.cowled, lambda q: (self.mouth(q) < -.6) & (q[:, 1] > 1.5), -.9)

    def onhood(self, x, z, lift):
        """A place on the front of the hood and the way it looks from there, in the space of the head."""
        at, e = arr(x, 8, z), np.eye(3, dtype=R) * .3
        for _ in range(24):
            at[1] += float(lift - self.cowled(at[None])[0]) * .8
        return at, norm(self.cowled(at + e) - self.cowled(at - e))

    def lappets(self, stuff, long=34., name='lappet', x=9.5, wide=6.4, bind='Chest', **more):
        """The two ends of the hood fall over the collar to the chest."""
        lean = self.s.chest
        for side in (NEAR, FAR):
            def surface(u, v, side=side):
                a = (u - .5) * wide * (1 + .25 * np.sin(v * 2.4))
                z = 160 - long * v - 3.4 * (1 - np.abs(2 * u - 1)) * v ** 5
                out = 11.0 + 6.6 * ramp(0, .55, v) + 1.0 * np.sin(v * 5 + side) * .5 + .55 * np.sin(u * 9 + v * 3)
                return np.stack([side * (x - 1.8 * v + a), out - .035 * a * a, z], -1)
            self.hang(name + SIDE[side], surface, stuff, bind, lean, nu=18, nv=60, thick=.7, **{'piping': .8, **more})

    def mask(self, stuff, up=False, name='mask'):
        """A folded kerchief: over nose and mouth, or pulled down under the chin."""
        def form(q):
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            if up:
                d = blend(3., egg(q, (0, 1.5, -5), (8.9, 9.6, 9.6)), egg(q, (0, 7.4, -9.5), (4.6, 5.0, 6.0)))
                return smax(d, y * .82 + x * .57 - 11.2, .8), np.maximum((z + 2.6 + .16 * x) * .9, np.maximum(-1.5 - y, -17 + .55 * x - z))
            d = blend(3., egg(q, (0, 1.2, -13.5), (9.4, 9.8, 6.0)), egg(q, (0, 7.6, -15.5), (4.8, 5.4, 6.4)))
            return smax(d, y * .82 + x * .57 - 11.8, .8), np.maximum((z + 11.6 + .10 * x) * .9, np.maximum(-3 - y, -24 + .6 * x - z))

        def cloth(P):
            q = self.local(P)
            d, e = form(q)
            if not up:
                d = self.settle(P, q, d, .4, -21, -16.5)
            fold = .30 * np.sin((q[:, 2] - .45 * np.abs(q[:, 0])) * 1.5 + .4 * q[:, 1])
            return plate(d - fold, e, .3, .9, .3) * self.G

        def edge(P):
            q = self.local(P)
            d, e = form(q)
            z = q[:, 2]
            return np.maximum(border(d, e, .3, 1.5, 1.3, .3), (-6 if up else -15) - z) * self.G
        at = self.onhead(0, 4, -7 if up else -16)
        bind = 'Head' if up else {'Head': .55, 'Chest': .45}
        self.cast(cloth, at, (15, 16, 14), .26, stuff, bind, weave, name=name)
        self.cast(edge, at, (15, 16, 14), .22, self.hem, bind, name=name + ' hem')

    def visage(self, cover, face, clear=-1., coif=True, collar=158., snug=False, free=False):
        """The hero's own head. `cover` is the headgear as a solid. It presses the hair flat, and
        `face` says where the head is open to view, `snug` that it holds the beard in too and `free`
        that the locks before her ears hang down beside the cloth."""
        G, turn = self.G, self.turn
        if coif:
            def lining(P):
                q = self.local(P)
                return np.maximum(np.maximum(np.abs(cover(q) + 2.2) - .4, np.where(face(q), 1., -1.)), np.maximum(q[:, 1] * .9 - 3.8 + .16 * np.abs(q[:, 2] + 2), -12 - q[:, 2])) * G
            self.cast(lining, self.o, (14, 17, 18), .45, VOID, 'Head', name='coif')
        wear, hero = self.wear_, self.wear_.hero

        def shown(p):
            q = self.local(p.astype(R))
            return (cover(q) < clear) | face(q)
        parts = [HEAD, NECK] + ([MANE, FORE] if self.woman else [])
        loose = (hero.hair > 0) | np.isclose(hero.finish[:, 0], .74) | np.isin(hero.part, (MANE, FORE))

        def tucked(p):
            """Hair goes under the headgear and into the collar. Only a beard hangs free."""
            q = self.local(p.astype(R))
            hangs = free & face(q) & (q[:, 2] < 0)
            return (cover(q) > .9) & ~hangs | (q[:, 2] < (-99 if free or not self.woman else -11.5))
        v, faces, ids = wear.pieces(parts, lambda p: np.where(hero.part == NECK, p[:, 2] > collar, shown(p) & ~(loose & tucked(p))))
        if free:  # Each lock ends at the chin, above every collar. It keeps its line and its thin end.
            q = self.local(v)
            for side in (NEAR, FAR):
                lock = np.flatnonzero(loose[ids] & face(q) & (q[:, 2] < -3) & (q[:, 0] * side > 0))
                z = q[lock, 2]
                short = -3 + (z + 3) * 9 / max(9., -3 - z.min())
                line = [np.polyfit(z, q[lock, k], 3) for k in (0, 1)]
                step = np.stack([*(np.polyval(c, short) - np.polyval(c, z) for c in line), short - z], -1)
                v[lock] = v[lock] + step @ turn.T * G
        e = .2
        for _ in range(9):
            q = self.local(v)
            wild = loose[ids] & (np.abs(q[:, 0]) > 4.5) & ~(free & (q[:, 2] < 0))  # Where headgear is open, locks at its sides still go inside.
            over = np.where(face(q) & ~wild, 0, np.clip(cover(q) + 1.55, 0, 1.2))
            slope = np.stack([cover(q + arr(*d)) - cover(q - arr(*d)) for d in ((e, 0, 0), (0, e, 0), (0, 0, e))], -1)
            slope /= np.maximum(1e-4, np.linalg.norm(slope, axis=1, keepdims=True))
            v = v - (over[:, None] * slope) @ turn.T
        rough = hero.finish[ids][:, 0]
        at = self.local(v[np.isclose(rough, .52)])
        self.sight = {side: np.median(at[at[:, 0] * side > 0], 0) for side in SIDE}  # Where the eyes are.
        dye, part = hero.dye[ids], hero.part[ids]
        hair = (hero.hair[ids] > 0) | np.isclose(rough, .74) | np.isin(part, (MANE, FORE))
        skinned = hero.skin[ids]
        own = pigment(0xd99a72), pigment(0xa8502c)
        if self.woman:
            own = np.median(dye[skinned], 0), np.median(dye[hair], 0)

        def tint(own_, name):
            def paint(q, n, col, m):
                at = own_[m['at']]
                if name == 'person':
                    self.m.complexion = skinned[at] & ~hair[at]
                    self.m.gilt = hero.gilt[ids[at]]
                got, self.m.zones[name] = painted(at)
                return got
            return paint

        def painted(at):
            c, r = dye[at].copy(), rough[at]
            c = np.where(hair[at][:, None], (c @ LUMA)[:, None] * .5 / (own[1] @ LUMA), np.where(skinned[at][:, None], c * (pigment(self.skin) / own[0]), c))
            c, r = np.where(beard[at][:, None], self.beardlike() * .5, c), np.where(beard[at], .95, r)
            # Only the colored ring of the eye changes. The white, the pupil and the light in it stay.
            ring = ramp(.35, .60, (c.max(1) - c.min(1)) / np.maximum(.02, c.max(1)))[:, None] * np.isclose(r, .52)[:, None]
            tone_ = pigment(self.eyes)
            c = c * (1 - ring) + (c @ arr(.3, .5, .2))[:, None] * tone_ / max(1e-3, float(tone_ @ arr(.3, .5, .2))) * 1.3 * ring
            glow, zone = np.where(np.isclose(r, .26), .10, 0.), np.where(hair[at] | beard[at], HAIR, 1.)
            q, bare = spot[at], np.where(skinned[at], 1., 0.)
            if self.stubble:
                jaw_ = ramp(-4.0, -6.0, q[:, 2] + .25 * np.abs(q[:, 0])) * ramp(-1, 3, q[:, 1]) * bare * self.stubble
                zone = zone - (1 - HAIR) * jaw_  # Skin that has a little of the color of the hair.
            if self.mark:
                kind, code = self.mark
                much, shine = marked(kind, q, self.sight)
                c = c * (1 - (much * bare)[:, None]) + pigment(code) * (much * bare)[:, None]
                glow = glow + much * bare * shine
            return (np.clip(c, 0, 1), dict(rough=r, glow=glow)), zone
        blink, focus, jaw = (np.array([hero.weights[i].get(b, 0.) for i in ids], R) for b in ('Blink', 'Focus', 'Jaw'))
        chest = np.where(part == NECK, np.array([hero.weights[i].get('Chest', 0.) + .5 * hero.weights[i].get('Neck', 0.) for i in ids], R), 0)
        bind = {'Blink': blink, 'Focus': focus, 'Jaw': jaw, 'Chest': chest}
        bind['Head'] = np.clip(1 - sum(bind.values()), 0, 1)
        for bone in ('Blink', 'Focus', 'Jaw'):
            a, b, _ = hero.joints[bone]
            self.m.bone(bone, wear.place('Head', a), wear.place('Head', b), 'Head')
        # The iris is painted point by point, so the eyes stay whole when the figure is thinned.
        whole = Stuff(0xffffff, rough=.7, mottle=0.)
        spot, eye = self.local(v), np.isclose(rough, .52)
        level = float(self.sight[FAR][2])
        beard = loose[ids] & (spot[:, 2] < level - 2.0) & (spot[:, 1] > 0) & (not self.woman)
        rest = beard.copy()
        if beard.any():
            rest[self.bristles(spot, faces, np.flatnonzero(beard), bind, cover if snug else None)] = False
        for name, pick in (('person', ~eye & ~beard), ('eyes', eye), ('beard', rest)):
            if not pick.any():
                continue
            own_ = np.flatnonzero(pick)
            index = np.full(len(pick), -1)
            index[own_] = np.arange(len(own_))
            self.m.add(v[own_], [tuple(int(index[i]) for i in f) for f in faces if all(pick[i] for i in f)], whole,
                       {bone: w[own_] for bone, w in bind.items()}, tint(own_, name), name)

    def bristles(self, spot, faces, own, bind, within=None):
        """Each thick lock of the beard becomes three strands that run out to points, over dark hair that lies on the skin.
        Returns the points of the locks that are gone."""
        q, index = spot[own], np.full(len(spot), -1)
        index[own] = np.arange(len(own))
        got = pieces(len(q), [index[list(f)] for f in faces if min(index[i] for i in f) >= 0])[0]
        fronts = np.vstack([self.local(p[1][::3]) for p in self.m.parts])
        fronts = fronts[(fronts[:, 1] > 0) & (np.abs(fronts[:, 0]) < 11) & (fronts[:, 2] < -10)]
        a, t, strands, gone = np.arange(5) * 2 * np.pi / 5, np.linspace(0, 1, 10), [], []

        def unit(x):
            return x / np.maximum(1e-4, length(x))[:, None]

        def track(x):
            return np.stack([np.interp(t * 6, np.arange(7), c) for c in np.reshape(x, (7, -1)).T], -1)
        for k, n in zip(*np.unique(got, return_counts=True)):
            p = q[got == k]
            if n < 300 or np.ptp(p[:, 0]) > 7:
                continue
            gone.append(own[got == k])
            if abs(p[:, 0].mean()) < 1 and np.ptp(p[:, 2]) < 3:
                continue  # A tuft of its own under the lip looks like a tooth.
            along = np.linalg.svd(p - p.mean(0), full_matrices=False)[2][0]
            across = abs(along[0]) > abs(along[2])  # One of the mustache grows from the middle, others from above.
            along = along * np.sign(along[0] * p[:, 0].mean() if across else -along[2])
            s = (p - p.mean(0)) @ along
            s = (s - s.min()) / np.ptp(s)
            near = [np.abs(s - t) < .13 for t in np.linspace(0, 1, 7)]
            mid = np.stack([p[i].mean(0) for i in near])
            out = unit(mid * (1, 1, 0))
            side = unit(np.cross(np.gradient(mid, axis=0), out))
            wide = np.array([np.abs((p[i] - m) @ b).max() for i, m, b in zip(near, mid, side)])
            high = np.array([((p[i] - m) @ b).max() for i, m, b in zip(near, mid, out)])
            for j in (-1, 0, 1):
                odd = np.sin(k * 1.7 + j * 2.3)
                more = (.5 if across else self.BEARD) * (1 + .35 * odd) * (1 if across else ramp(6.5, 3, abs(mid[-1, 0])))
                w, o, b = track(wide), unit(track(out)), unit(track(side))
                c = track(mid) + (t ** 2)[:, None] * more * norm(mid[-1] - mid[-3] + arr(0, 0, 0 if across else -1.2))
                c = c + b * w * (j * .60 * (1 - .4 * t[:, None]) + .22 * np.sin(t * 7 + odd * 3)[:, None]) + o * track(high) * (.45 - .12 * abs(j))
                r = w[:, 0] * (.56 if across else .64) * (.3 + .7 * ramp(0, .25, t)) * (1 - t ** 2.2) + .02
                for _ in range(20 if within else 0):
                    c[:, 0] *= 1 - .04 * ((within(c.astype(R)) + r > -.5) & (np.abs(c[:, 0]) > 3.5))
                c[:, 0] *= 1 - (0 if across else .3) * t ** 2
                push = np.zeros(10)
                for row in np.flatnonzero((c[:, 2] < -11.5) & (np.abs(c[:, 0]) < 5)):  # Below the chin it lies on the clothes.
                    lies = (fronts[:, 1] - .3 * ((fronts[:, ::2] - c[row, ::2]) ** 2).sum(1)).max(initial=-99) + .3 + r[row]
                    push[row] = max(0, lies - c[row, 1])
                for _ in range(9):  # It bends in a round line, not where the cloth begins.
                    push = np.maximum(push, .5 * (np.append(push[1:], push[-1]) + np.append(push[0], push[:-1])))
                c[:, 1] += push * ramp(0, .3, t)
                strands.append((c[:, None] + r[:, None, None] * (np.cos(a)[None, :, None] * b[:, None] + np.sin(a)[None, :, None] * .8 * o[:, None])).reshape(-1, 3))
        v = np.vstack(strands).astype(R)
        net = [(i * 5 + 5 + j, i * 5 + 5 + (j + 1) % 5, i * 5 + (j + 1) % 5, i * 5 + j) for i in range(9) for j in range(5)] + [(0, 1, 2, 3, 4), (49, 48, 47, 46, 45)]
        come = np.concatenate([np.argmin(((c[:, None] - q[None, ::2]) ** 2).sum(-1), 1) * 2 for c in np.array_split(v, 20)])
        hold = {bone: w[own][come] for bone, w in bind.items()}
        low = ramp(-13, -21, v[:, 2]) * .7
        hold = {bone: w * (1 - low) + low * (bone == 'Chest') for bone, w in hold.items()}
        row = (np.arange(len(v)) // 5 % 10) / 9

        def dye(P, n, col, m):
            c = self.beardlike()
            light = (.34 + .66 * ramp(.0, .4, row[m['at']])) * (.55 + .45 * ramp(-.1, .7, (n @ self.turn)[:, 1]))
            return c * light[:, None], dict(rough=np.full(len(P), .92))
        self.m.add(v @ self.turn.T * self.G + self.o, [tuple(i + 50 * k for i in f) for k in range(len(strands)) for f in net], Stuff(0xffffff, rough=.9, mottle=0.), hold, dye, 'beard strands')
        self.m.zones['beard strands'] = HAIR
        return np.concatenate(gone)

    @staticmethod
    def beardlike():
        """A beard is a little darker and warmer than the hair."""
        return .5 * .86 * arr(1.0, .92, .82)

    def cape(self, stuff, long=101., name='cape', brooches=True, broad=17., spread=17., out=0., torn=7., tips=0, over=(), tuck=True, signs=(), dye=None):
        """`out` is how much farther behind the back it hangs. Its hem is `torn` so many centimeters deep, or
        cut into so many `tips` like feathers.
        It hangs behind the parts whose names begin with `over`, and starts under a mantle if there is one
        to `tuck` it in.
        Returns the grid of its outer side."""
        s = self.s
        coat = np.vstack([v[(v[:, 1] < 0) & (v[:, 2] < (127 if tuck else 999))][::4] for name_, v, *_ in self.m.parts if over and name_.startswith(over)] or [arr(0, 999, 0)[None]])

        def fall(u, v):
            """Gathered under the shoulders, it opens toward the hem and trails a little."""
            a = (u - .5) * 2
            wide = broad + spread * v ** .8
            x = a * wide
            z = 153 - long * v + 4.5 * np.abs(a) ** 2 * (1 - v) - 3 * np.abs(a) ** 1.5
            gather = np.sin(a * 11.5 + .7 * np.sin(v * 3)) * (.35 + 2.9 * v) + np.sin(a * 23 + 1.3) * (.35 + .5 * v)
            sag = 1.8 * np.sin(v * 9 - np.abs(a) * 5) * (1 - v) * .8
            y = -17.4 - out - 3.8 * np.sin(np.clip(v * 2.2, 0, 1) * np.pi * .5) - 9 * v ** 2 + 6.8 * a * a * (1 - .45 * v) + gather + sag
            p = s.chest.carry(np.stack([x - 2.5 * v, y, z], -1))
            for _ in range(6 if tuck else 0):
                p[:, 1] += np.maximum(0, self.yoke(p.astype(R)) - .5) * ramp(131, 136, z)
            # Each point of the coat pushes the cape away. Compare about
            # 100,000 pairs at a time to keep the distance arrays small.
            for part in np.array_split(p, max(1, len(p) * len(coat) // 100_000)):
                distance2 = (part[:, None, 0] - coat[:, 0]) ** 2
                distance2 += (part[:, None, 2] - coat[:, 2]) ** 2
                part[:, 1] = smin(part[:, 1], (coat[:, 1] + .10 * distance2).min(1) - 2.4, 1.5)
            return p
        v, f, uv = sheet(fall, 110, 120, .55)
        a, low = uv[:, 0], ramp(.90, 1, uv[:, 1])
        v[:, 2] += low * (13 * np.abs(np.cos(a * tips * np.pi)) ** 1.4 if tips else torn * (.5 + .5 * np.sin(a * 41) * np.sin(a * 17 + 1)))
        v = v.astype(R)

        def drape(p):
            w = ramp(.03, .28, uv[:, 1])
            x = ramp(.30, .70, uv[:, 0])
            return {'Chest': 1 - w, 'CapeNear': w * (1 - x), 'CapeFar': w * x}
        self.m.add(v, f, stuff, drape, dusty(uv), name)
        cloth = self.m.parts[-1]
        self.weigh(cloth, 110, 120)
        if signs:
            self.sign(cloth, 110, 120, signs, dye, leaf=True)
        self.pipe(cloth, 110, 120, self.trim, start=.14)
        outer = v[len(v) // 2:].reshape(110, 120, 3)
        for k in (-1, 1) if brooches else ():
            c, f = s.chest.at(k * 14.2, 9.4, 152.6), axes(s.chest.frame @ arr(k * .45, .80, .42))

            def brooch(P, c=c, f=f):
                q = (P - c) @ f
                r = length(q[:, :2])
                return np.minimum(cmax(r - 2.5, np.abs(q[:, 2]) - .6, .35), np.maximum(np.abs(r) - 1.3, np.abs(q[:, 2] - .8) + .5 * r - .8))
            self.cast(brooch, c, (4, 4, 4), .2, self.trim, 'Chest', name='brooch' + SIDE[k])
        return outer


def marked(kind, q, eyes):
    """How much paint or dirt lies on a face, in the space of the head, and how much of it glows."""
    x, z = np.abs(q[:, 0]), q[:, 2]
    ex, ez = float(np.abs(eyes[FAR][0])), float(eyes[FAR][2])
    if kind == 'stripe':  # Two fingers of war paint below each eye.
        return .85 * ramp(.75, .45, np.abs(z - ez + 2.9 + .22 * (x - ex))) * ramp(1.5, 2.1, x), 0.
    if kind == 'tear':  # Three thin strokes that run out below each eye.
        d = np.min([np.maximum(np.abs(x - ex - k) - .24 * ramp(ez - 7.6 + a, ez - 2.6, z), np.maximum(z - ez + 2.5, ez - 7.4 + a - z)) for k, a in ((0, 0), (-1.0, 2.2), (1.0, 2.2))], 0)
        return .8 * ramp(.16, -.04, d), .12
    if kind == 'scar':  # Across the brow and the cheek of one side.
        a, b = np.array([ex - .4, ez + 4.2]), np.array([ex + 1.8, ez - 5.2])
        p, way = np.stack([q[:, 0], z], -1) - a, b - a
        t = np.clip(p @ way / (way @ way), 0, 1)
        return .95 * ramp(.52, .22, np.hypot(*(p - t[:, None] * way).T)) * (np.abs(z - ez) > 1.1), 0.
    if kind == 'soot':
        return .62 * ramp(.0, .32, fbm(q * .33, 5)) * ramp(ez + 6, ez + 1, z), 0.
    raise ValueError(kind)


def stitched(z0, w, thread=0xc7a06a):
    def tint(q, n, col, m):
        line = np.abs(np.abs(q[:, 2] - z0 + .06 * np.abs(q[:, 0])) - w) < .16
        dash = np.sin(np.arctan2(q[:, 0], q[:, 1]) * 60) > -.2
        return np.where((line & dash)[:, None], pigment(thread), col)
    return tint


def dusty(uv):
    """Cloth with a little sun and dust in it."""
    def tint(q, n, col, m):
        u, v = uv[m['at']].T
        col = col * (1.06 - .24 * v + .22 * m['blot'])[:, None]
        dust = ramp(.72, 1., v)[:, None] * .35
        col = col * (1 - dust) + pigment(0x4a3340) * dust
        return col, dict(rough=np.full(len(u), .93))
    return tint


def runes(across, rows, seed=1, top=0., end=1., wide=.9):
    """Letters cut with straight strokes, one below the other from `top` to `end`, as signs for a sheet.
    `across` is the width of the cloth in letters."""
    pick, strokes = np.random.default_rng(seed), []
    for i in range(rows):
        stem = pick.uniform(-.12, .12)
        lines = [((stem, .12), (stem, .88))]
        for _ in range(pick.integers(1, 4)):
            a, side = pick.uniform(.15, .7), pick.choice((-1, 1))
            lines.append(((stem, a), (stem + side * pick.uniform(.18, .30), np.clip(a + pick.choice((-1, 1)) * .22, .12, .88))))
        strokes += [tuple((.5 + x / across, top + (end - top) * (i + y) / rows) for x, y in line) + (wide,) for line in lines]
    return strokes
