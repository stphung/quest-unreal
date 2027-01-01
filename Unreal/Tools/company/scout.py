"""The Scout: the first one down and the first one back.

A pointed hood, two feathers and a kerchief from the class's crest. Everything on this
person is light, tied down and quiet. The bow is in one hand, an arrow waits in the
other, and rope and spyglass hang from the belt. A recruit has a hood and a short bow.
Leather on one shoulder and a feather come next, then a mantle of leaves, a cloak and the
longbow, and at last the antlers.
"""
import numpy as np

from fabrics import Fabric, Finish
from .weaves import cut

from .anatomy import FAR, NEAR
from .figure import Stuff
from .soldier import HIDE, WRAP, Soldier
from .forge import R, arr, axes, cmax, cord, length, norm, ramp, rod, smin

GREEN = Stuff(0x378c55, 0x266c55, rough=.92, mottle=.14, scale=.05, deep=0x0c1d22)
MOSS = Stuff(0x4c6b43, 0x33513f, rough=.93, mottle=.14, scale=.05, deep=0x101b1a)
SHIRT = Stuff(0xc9b58b, 0xa3956f, rough=.93, mottle=.12, scale=.05, deep=0x2c2420)
JERKIN = Stuff(0x6d4630, 0x4d3430, finish=Finish('Leather'), mottle=.2, scale=.08, deep=0x190f16)
EARTH = Stuff(0x625747, 0x48443a, rough=.93, mottle=.14, scale=.05, deep=0x14121a)
YEW = Stuff(0x8a5a34, 0x5d3a2a, finish=Finish('Wood'), mottle=.25, scale=.12, deep=0x1c0f12)
TAWNY = Stuff(0xd6b27a, 0xa87c4c, finish=Finish('Feather'), mottle=.12, scale=.2, deep=0x3a2418)
JADE = Stuff(0x58a06a, 0x2f7a5a, finish=Finish('Feather'), mottle=.12, scale=.2, deep=0x10282a)
BARB = Stuff(0x4f9a5c, 0x3a8458, rough=.85, mottle=.1, deep=0x17402c)
# Rows of feathers across a cloak.
PLUMAGE = [((u, v), (u, v + .12), 6.2) for k, v in enumerate((.26, .37, .48, .59, .70, .81)) for u in np.arange(.13 + .06 * (k % 2), .90, .12)]


class Scout(Soldier):
    CLOTH, UNDER = SHIRT, EARTH
    GEM = Stuff(0x46c93c, 0xb4f070, finish=Finish('Crystal'), glow=.42, mottle=.08, deep=0x0c3a18)
    EYES = 0x6f9a4a
    FABRICS = {
        **cut(Fabric('WashedLinen'), 'shirt', 'sleeve', 'scarf'),
        **cut(Fabric('MilledWool'), 'skirt', 'leaves', 'golden leaves'),
        **cut(Fabric('Cord', .8), 'vest lace'),
        **cut(Fabric('Cord'), 'rope', 'short bowstring', 'hunting bowstring', 'longbowstring', 'great bowstring'),
    }
    OWN = {'skirt': 1, 'bare shirt': 1, 'bare sleeve': 1, 'shirt': 1, 'sleeve': 1, 'cloak': .8, 'great cloak': .8}
    WORN = {'bare': 'C', 'scarf': 'C', 'short': 'C', 'throat': 'U', 'clasp': 'R', 'mantle': 'URE', 'mantle hem': 'U', 'sleeve': 'URE', 'spyglass': 'RE', 'shoulder': 'U', 'feather': 'U',
            'hunting': 'U', 'leaves': 'R', 'plume': 'R', 'cloak': 'R', 'brow': 'R', 'long': 'R', 'golden': 'E', 'antler': 'E', 'great': 'E'}

    def wear(self):
        self.shoulders()
        self.vest(SHIRT, lift=.1, thick=.9, open_=((90, -5), (156, -5)), name='shirt', band=.6)
        self.vest(JERKIN, lace=(118, 146), panels=True)
        self.girdle()
        for k, (a0, a1, hem) in enumerate(((6, 92, 74), (84, 176, 66), (184, 276, 66), (268, 354, 74))):
            self.skirt(f'skirt{k}', GREEN, a0, a1, 106, hem, flare=.24, pleats=7, deep=.9, lift=.5 + 1.2 * (k in (0, 3)), point=6, nu=36, nv=40, seed=k * 1.7)
        for side in (NEAR, FAR):
            self.hose(side, down=12)
            self.boot(side, JERKIN, top=9, cuff=HIDE, straps=(24, 34))
            self.sleeve(side, caped=False), self.sleeve(side)
            self.bracer(side, JERKIN)
        self.hand(NEAR, thick=1.75)
        self.hand(FAR, bar=arr(.10, .30, -1), thick=.6)
        self.mantle(GREEN, low=((0, 130), (9, 137), (17, 138), (26, 131)), back=131, lift=2., fold=1.2)
        self.cowl(GREEN, ((153.5, 12.6, 2.6), (157.0, 11.4, 2.6), (160.6, 10.2, 2.2)), 'scarf')
        self.mask(GREEN)
        self.hood(GREEN)
        self.diamond(self.rest(0, 143.5, 4.4, self.yoke), self.s.chest.frame @ arr(0, .95, .30), 3.3, 'Chest', 'throat')
        self.pauldron(NEAR, 'shoulder', 1.04, ((-26, 58, 2.4, 11.5), (50, 88, 1.4, 11.2), (80, 116, .4, 10.4)), JERKIN, guard=False, chest=.65, clear=.8)
        # How far along the shoulder they start and end, how many, how wide, how far they stand off.
        rare = self.leaves('leaves', ((4., 15., 11, 4.0, 1.2, .5), (10., 23., 13, 4.4, 2.0, 0.), (17., 31., 15, 4.6, 2.6, .5)), GREEN)
        elite = self.leaves('golden leaves', ((4., 15., 11, 4.2, 2.5, .5), (9., 24., 12, 5.2, 6.0, 0.), (16., 34., 13, 5.8, 8.0, .5), (24., 44., 14, 6.0, 8.0, 0.)), GREEN)
        for name, v in (('clasp', rare), ('golden clasp', elite)):
            q = self.s.chest(v)
            under = self.shawl(v[(np.hypot(q[:, 0], q[:, 2] - 143.5) < 4) & (q[:, 1] > 0)]).max()
            self.diamond(self.rest(0, 143.5, under + .5, self.shawl), self.s.chest.frame @ arr(0, .95, .30), 3.3, 'Chest', name)
        self.cape(MOSS, 99., 'cloak', brooches=False, broad=15., spread=14., out=self.back() - 15.5, over=('skirt',))
        self.cape(GREEN, 124., 'great cloak', brooches=False, broad=17., spread=27., out=self.back() - 15.5, tips=7, over=('skirt',), signs=PLUMAGE, dye=BARB)
        for name, k, way, long, wide, stuff in (('feather', 1, (-.42, -.52, .80), 25, 2.9, JADE), ('plume', 1, (-.40, -.42, .90), 37, 4.0, JADE), ('plume', 2, (-.66, -.52, .62), 31, 3.6, TAWNY), ('plume', 3, (-.86, -.55, .30), 24, 3.1, JADE)):
            self.feather(f'{name}{k}', self.onhead(-9.6, 1.5 - 2 * k, 9.5 - 2.2 * k), self.turn @ arr(*way), self.turn @ arr(-.8, .6, .1), long, wide, stuff, 'Head', bend=4., bow=-2.5, tint=striped, cut=.6)
        self.brow(), self.antlers()
        self.sash(HIDE, (14, 152), (-13, 112), name='baldric')
        self.quiver()
        self.bow()
        self.arrow()
        self.belongings()

    def quiver(self):
        s = self.s.chest
        back = 7.5 + float(self.trunk.around(np.pi, 134))
        a, b = s.at(13, -back + 1.5, 112), s.at(-12.5, -back - 1.0, 160)
        up = norm(b - a)
        M = np.column_stack([np.cross(arr(0, -1, 0), up), np.cross(up, np.cross(arr(0, -1, 0), up)), up]).astype(R)
        long = float(np.linalg.norm(b - a))

        def local(P):
            q = (P - a) @ M
            return q, np.sqrt((q[:, 0] / 1.12) ** 2 + (q[:, 1]) ** 2)

        def case(P):
            q, r = local(P)
            z = q[:, 2]
            d = r - 5.2 - .035 * z - .12 * np.sin(z * .5)
            return np.maximum(cmax(d, np.maximum(-z, z - long), .8), -np.maximum(r - 4.4 - .035 * z, long - 9 - z))

        def bands(P):
            q, r = local(P)
            z = q[:, 2]
            d = r - 5.4 - .035 * z
            g = np.min([cmax(np.abs(d) - .75, np.abs(z - at) - w, .3) for at, w in ((1.6, 1.8), (17, .8), (32, .8), (long - 1.3, 1.6))], 0)
            return g
        mid, half = (a + b) / 2, np.abs(M) @ arr(9, 9, long / 2 + 3)
        self.cast(case, mid, half, .36, JERKIN, 'Chest', name='quiver')
        self.cast(bands, mid, half, .30, self.trim, 'Chest', name='quiver bands')
        rng = np.random.default_rng(4)
        heads = [(arr(x, y, long - 6), arr(x * 1.5 + rng.uniform(-.8, .8), y * 1.5 + rng.uniform(-.8, .8), long + 13 + rng.uniform(-3, 3))) for x, y in ((-2.6, -.8), (.2, -2.4), (2.6, .4), (-.6, 1.8), (1.0, -.2))]

        def shafts(P):
            q, _ = local(P)
            return np.min([rod(q, p, t, .42) for p, t in heads], 0)
        self.cast(shafts, b + up * 8, np.abs(M) @ arr(8, 8, 17), .24, YEW, 'Chest', name='arrows')
        self.fins('fletching', [(a + M @ t, M @ (t - p), i) for i, (p, t) in enumerate(heads)], TAWNY, 'Chest', high=2.7)

    def back(self):
        """How far behind the middle of the chest the cloth of the back is."""
        return float(self.trunk.around(np.pi, 146))

    def brow(self):
        """Three leaves of metal where the hood is folded."""
        for k in (-1, 0, 1):
            at, slope = self.onhood(k * 4.6, 13.0 - 2.2 * abs(k), 1.5)
            self.feather(f'brow{k}', self.onhead(*at) - self.turn @ arr(0, 0, 3.), self.turn @ arr(k * .62, -.30, .9), self.turn @ slope, 12.5 - 3 * abs(k), 2.5, self.trim, 'Head', bend=1.5, thick=.8, cut=0.)

    def antlers(self):
        """The forest's own crown, in gold. Each side is a beam with its tines."""
        beam = [(7.0, 0, 10.0), (11.6, -1.5, 15.5), (16.0, -4.0, 22.5), (17.0, -5.5, 31.0), (13.6, -5.0, 39.5)]
        tines = [((10.6, -1.2, 14.4), (12.4, 4.0, 18.0), (11.0, 7.4, 24.5)), ((15.4, -3.6, 21.4), (21.2, -3.0, 25.0), (24.0, -2.2, 31.5)), ((17.0, -5.4, 30.0), (21.6, -6.2, 34.0), (22.8, -6.4, 40.0))]

        def shape(P):
            q = self.local(P)
            q = np.stack([np.abs(q[:, 0]), q[:, 1], q[:, 2]], -1)
            d = cord(q, beam, (2.0, 1.75, 1.5, 1.15, .25), .4, 5)
            for t in tines:
                d = smin(d, cord(q, t, (1.3, 1.05, .2), 0, 5), 1.2)
            burr = np.sqrt((length(q - arr(7.6, -.2, 10.6)) - 2.3) ** 2 + ((q - arr(7.6, -.2, 10.6)) @ norm(arr(.62, -.2, .76))) ** 2) - .8
            return (np.minimum(d, burr) - .10 * np.sin(q[:, 2] * 1.7 + q[:, 0])) * self.G
        self.cast(shape, self.onhead(0, 0, 25), (28, 13, 19), .30, self.trim, 'Head', name='antlers')
        at, slope = self.onhood(0, 12.4, 1.7)
        self.diamond(self.onhead(*at), self.turn @ slope, 4.2, 'Head', 'antler stone', .7)

    def haft(self):
        """The bow stands clear of the hood and of the shoulder. Her hand is closer to her, so its foot is too."""
        foot = arr(-31 if self.woman else -38, 10, 0)
        return foot, norm(self.s.grip[NEAR] - foot)

    def bow(self):
        """One bow for each grade: how long its two limbs are, how far they bend, and how thick they are."""
        foot, up = self.haft()
        o = self.s.grip[NEAR]
        ahead = norm(arr(-.55, .83, 0) - up * float(arr(-.55, .83, 0) @ up))
        M = np.column_stack([np.cross(ahead, up), ahead, up]).astype(R)
        self.held(NEAR, 'Tool', -up * 20)
        self.m.bone('Bow', (0, 0, 0), (0, 0, 6), 'Company')
        self.m.bone('Impact', o + ahead * 12, o + ahead * 20, 'Tool')
        # The middle of the string has a bone of its own, so that it can be drawn.
        middle = o + M @ arr(0, -16.8, 0)
        self.m.bone('String', middle, middle + up * 6, 'Tool')
        k = float(np.linalg.norm(o - foot)) / 97
        self.stave('short bow', o, M, k * .60, k * .60, .86, 1.05, YEW)
        self.stave('hunting bow', o, M, k * .80, k * .78, .94, 1.0, YEW)
        self.stave('longbow', o, M, k, k * 1.0, 1.0, 1.06, YEW, flick=1.35)
        self.stave('great bow', o, M, k, k * 1.12, 1.0, 1.22, YEW, flick=1.9, great=True)

        def wrap(P):
            q = (P - o) @ M
            a = np.arctan2(q[:, 0], q[:, 1]) / (2 * np.pi)
            turn = ((q[:, 2] / 1.6 + a) % 1.) - .5
            return cmax(np.sqrt((q[:, 0] * .72) ** 2 + (q[:, 1] - .3 - .1 * np.abs(q[:, 2])) ** 2) - 1.78 - .2 * np.cos(turn * np.pi), np.abs(q[:, 2]) - 5.8, .2)
        self.cast(wrap, o, (5, 5, 8), .22, WRAP, 'Tool', name='bow grip')

    def stave(self, name, o, M, down, high, deep, stout, wood, flick=1., great=False):
        half = [(0, 0), (12, 1.6), (34, .6), (56, -5.5), (74, -13.5), (84, -16.5), (92, -16.5 + 2.5 * flick), (97, -16.5 + 7. * flick)]
        size = [(0, 1.85), (12, 1.75), (34, 1.75), (56, 1.45), (74, 1.1), (84, .95), (92, .8), (97, .35)]
        points = [(0, w * deep, -z * down) for z, w in half[:0:-1]] + [(0, w * deep, z * high) for z, w in half]
        radii = [r * stout for _, r in size[:0:-1]] + [r * stout for _, r in size]

        def local(P):
            return (P - o) @ M

        def limb(P):
            # The limbs are wider than they are deep.
            return cord(local(P) * arr(.62, 1, 1), points, np.array(radii) * .92, 0, 4)

        def metal(P):
            q = local(P)
            g = None
            for z, w in ((-6.4, .8), (6.4, .8), (34 * high, .55), (-34 * down, .55)):
                y = np.interp(abs(z) / (high if z > 0 else down), [0, 12, 34], [0, 1.6, .6]) * deep
                c = q - arr(0, y, z)
                b = cmax(np.sqrt((c[:, 0] * .60) ** 2 + c[:, 1] ** 2) - 2.25 * stout, np.abs(c[:, 2]) - w, .3)
                g = b if g is None else np.minimum(g, b)
            for sign, f in ((-1, down), (1, high)):
                tip = [(0, w * deep, sign * z * f) for z, w in half[-3 - great:]]
                g = np.minimum(g, cord(q * arr(.8, 1, 1), tip, (1.45, 1.35, 1.2, .3)[1 - great:] if name != 'short bow' else (.9, .8, .3), 0, 4))
                if great:  # Leaves of gold along the back of the bow.
                    for z0, long, w0 in ((13, 26, 2.2), (30, 24, 1.8), (48, 20, 1.2)):
                        a, b = (np.array([0, np.interp(z, *zip(*half)) * deep + r, sign * z * f]) for z, r in ((z0, 1.2), (z0 + long, 5.6)))
                        g = np.minimum(g, rod(q * arr(.6, 1, 1), a, b, w0, .2))
            return g
        reach = np.abs(M) @ arr(5, 14, 97 * max(high, down) + 1)
        mid = o + M @ arr(0, -4, 0)
        self.cast(limb, mid, reach, .30, wood, 'Tool', grained(o, M), name=name)
        self.cast(metal, mid, reach, .26, self.trim, 'Tool', name=name + ' fittings')
        if great:
            self.diamond(o + M @ arr(0, 3.6, 9.5), M @ arr(0, 1, .2), 3.2, 'Tool', name + ' stone')
        nock = -16.8 * deep

        def pulled(v):
            z = ((v - o) @ M)[:, 2]
            w = np.clip(1 - np.abs(z) / np.where(z > 0, 84 * high, 84 * down), 0, 1)
            return {'String': w, 'Tool': 1 - w}
        self.cord(name + 'string', [o + M @ arr(0, nock, z) for z in (-84 * down, -42 * down, 0, 42 * high, 84 * high)], .34, Stuff(0xe0d6b8, rough=.8), pulled)

    def arrow(self):
        o = self.s.grip[FAR]
        way = norm(arr(.10, .30, -1))
        self.held(FAR, 'Carry', way * 20)
        M = axes(way, (0, 1, 0))
        a, b = o - way * 24, o + way * 46

        def shaft(P):
            return rod(P, a, b, .48)

        def head(P):
            q = (P - b) @ M
            z = q[:, 2]
            wide = np.interp(z, [-3, 0, 9.5], [.8, 2.5, 0]).astype(R)
            return np.maximum(np.abs(q[:, 0]) + np.abs(q[:, 1]) * 2.6 - wide, np.maximum(-3 - z, z - 9.5)) * .6

        self.cast(shaft, (a + b) / 2, np.abs(way) * 35 + 2, .22, YEW, 'Carry', name='shaft')
        self.cast(head, b + way * 3, (9, 9, 9), .2, self.trim, 'Carry', name='arrowhead')
        self.fins('vane', [(a, -way, .4)], JADE, 'Carry')

    def belongings(self):
        s = self.s
        self.pouch('pouch', (14.8, 8.4, 102.0), (.70, .71, 0), side=FAR)
        # A coil of rope on the near hip.
        o, f = s.hips.at(-17.2, 1.0, 98.5), axes((-1, .12, .10))

        def coil(P):
            q = (P - o) @ f
            a = np.arctan2(q[:, 0], q[:, 1])
            r = np.sqrt((q[:, 0] * 1.18) ** 2 + (q[:, 1] * .86) ** 2)
            ring = np.min([np.sqrt((r - 6.8 - .35 * np.sin(a * 2 + k)) ** 2 + (q[:, 2] - (k - 1) * 1.5 - .5 * np.sin(a + 2 * k)) ** 2) - .95 + .13 * np.sin(a * 34 + q[:, 2] * 3 + k) for k in range(3)], 0)
            tie = cmax(np.abs(np.sqrt((r - 6.8) ** 2 + q[:, 2] ** 2) - 2.7) - .5, np.maximum(np.abs(q[:, 0]) - 1.5, -q[:, 1]), .2)
            return np.minimum(ring, tie)
        self.cast(coil, o, (7, 11, 12), .28, Stuff(0xb99a68, 0x8a6d48, rough=.95, mottle=.2, scale=.2, deep=0x2c1c18), {'Body': .6, 'LegNear': .4}, name='rope')
        # The spyglass hangs behind it.
        c, g = s.hips.at(17.8, -4.5, 97), axes(norm((.18, -.28, -1)), (0, 1, 0))

        def glass(P):
            q = (P - c) @ g
            r, z = length(q[:, :2]), q[:, 2]
            return np.min([cmax(r - a, np.abs(z - m) - h, .25) for a, m, h in ((3.0, 7, 7.5), (2.5, -4, 5.0), (2.05, -11, 3.6))], 0)

        def rings(P):
            q = (P - c) @ g
            r, z = length(q[:, :2]), q[:, 2]
            return np.min([cmax(np.abs(r - a) - .55, np.abs(z - m) - .8, .25) for a, m in ((3.1, 14), (3.0, 0), (2.5, -8.4), (2.1, -14.6))], 0)
        self.cast(glass, c, (9, 11, 19), .28, JERKIN, {'Body': .6, 'LegFar': .4}, name='spyglass')
        self.cast(rings, c, (9, 11, 19), .24, self.trim, {'Body': .6, 'LegFar': .4}, name='spyglass rings')


def striped(q, n, col, m):
    band = np.sin(length(q - q.mean(0)) * 1.1 + q[:, 2] * .8)
    return col * (1 - .32 * ramp(.3, .9, band))[:, None]


def grained(o, M):
    def tint(q, n, col, m):
        p = (q - o) @ M
        line = np.sin(p[:, 0] * 9 + np.sin(p[:, 2] * .22) * 2 + m['blot'] * 5)
        return col * (1 + .16 * line)[:, None]
    return tint
