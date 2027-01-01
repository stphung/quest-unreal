"""The Medic: the reason why anybody comes back.

Ivory and sage, so that the wounded see them from far away, and a face that is open, so that
they are not afraid. The cross of the crest is on the brow. The crook holds a lantern with a
green light, and everything else is in the case. A recruit has a headcloth and a peg for the
lantern. A copper circlet and a short cape come next, then wings of silver and the stole,
and at last the halo.
"""
import numpy as np

from fabrics import Fabric, Finish
from .weaves import cut

from .anatomy import FAR, NEAR, SIDE, profile
from .figure import Stuff
from .helm import Helm
from .soldier import HIDE, WRAP, Soldier, weave
from .forge import R, arr, axes, border, box, brick, cmax, cord, egg, length, plate, ramp, rod, smax, smin

IVORY = Stuff(0xe4d9b8, 0xc9b98f, rough=.90, mottle=.10, scale=.045, deep=0x3b2a2c)
LINEN = Stuff(0xcbbd96, 0xa9a184, rough=.92, mottle=.12, scale=.05, deep=0x2e2628)
SAGE = Stuff(0x4d7a5d, 0x3b6058, rough=.92, mottle=.13, scale=.05, deep=0x10211f)
CORK = Stuff(0x6b4331, 0x4a3038, finish=Finish('Bark'), mottle=.18, scale=.09, deep=0x190f18)
TAN = Stuff(0x9a6a42, 0x74503a, finish=Finish('Leather'), mottle=.18, scale=.09, deep=0x24140f)
ASH = Stuff(0xb89a6a, 0x8a6a48, finish=Finish('Wood'), mottle=.2, scale=.12, deep=0x2c1a14)
ENAMEL = Stuff(0xf1ead6, 0xd9cdb0, finish=Finish('Crystal'), mottle=.06, scale=.05, deep=0x4a3a3c)
CROSS = Stuff(0x3f9a63, 0x2f8455, rough=.88, mottle=.08, deep=0x0f3322)


class Medic(Helm, Soldier):
    CLOTH, UNDER = LINEN, SAGE
    GEM = Stuff(0x34c47c, 0x86f0b4, finish=Finish('Crystal'), glow=.38, mottle=.05, deep=0x0d3f2c)
    EYES = 0x4fb878
    FOOT = (-45, 28, 0)
    FABRICS = {
        **cut(Fabric('WashedLinen'), 'boot cuff', 'coat', 'tail', 'sleeve', 'tabard', 'headcloth', 'lining', 'mantle',
              'collar', 'high collar', 'gorget', 'stole', 'long stole'),
    }
    OWN = {'mantle': 1, 'lining': 1, 'stole': 1, 'long stole': 1, 'bare shirt': 1, 'bare collar': 1, 'bare sleeve': 1, 'sleeve': 1, 'trousers': .8, 'great cloak': 1}
    MOVES = dict(wrist_near=(-41, 14.0, 129), grip_near=(-43, 22, 132.5), wrist_far=(40, -1.5, 100), grip_far=(41, 1.5, 91))
    WORN = {'bare': 'C', 'gorget': 'URE', 'plain': 'C', 'peg': 'C', 'small': 'CU', 'satchel strap': 'CU', 'bottle': 'CU', 'cork': 'CU', 'sleeve': 'URE', 'mantle': 'URE', 'throat': 'URE', 'circlet': 'URE',
            'standing cross': 'U', 'crosslet': 'RE', 'hook': 'U', 'collar': 'RE', 'wing': 'R', 'stole': 'R', 'crook': 'R', 'lantern': 'R', 'halo': 'E', 'epaulet': 'E', 'long stole': 'E', 'great': 'E'}

    COLLAR = (0, 144), (7, 148.5), (13, 151.5), (19, 157)  # The hem of the upper collar in front.

    @property
    def LOOSE(self):
        """Her coat follows her in to the waist. His falls straight."""
        return 1.25 if self.woman else .42

    def wear(self):
        self.shoulders(IVORY, hooded=self.woman)
        self.coat()
        for side in (NEAR, FAR):
            self.boot(side, TAN, top=12, cuff=IVORY, straps=(30,))
            self.hose(side, down=16)
            self.sleeve(side, IVORY, caped=False), self.sleeve(side, IVORY)
            self.bracer(side, TAN, end=1.)
            self.hand(side, bar=None if side == NEAR else arr(.12, 1, .05), thick=1.5)
            self.pauldron(side, 'epaulet', 1.16, ((-28, 56, 3.4, 11.4), (48, 96, 1.8, 11.2)), ENAMEL, guard=False, chest=.52)
        # Two collars, one over the other, as in the crest.
        low = 4 if self.woman else 0  # Hers is shorter and leaves the waist free.
        self.mantle(SAGE, low=((0, 134), (8, 139 + low), (16, 139 + low), (26, 132 + low)), back=133, lift=2.2, fold=1.2)
        self.mantle(IVORY, low=self.COLLAR, lift=3.6, name='collar', back=147, band=1.5, fold=.3)
        self.gorget()
        self.stole('stole', 64.), self.stole('long stole', 94., 1.4)
        self.cape(IVORY, 126., 'great cloak', brooches=False, torn=0., broad=16., spread=25., out=float(self.trunk.around(np.pi, 146)) - 16.6, over=('tail', 'coat', 'belt'))
        self.headcloth()
        self.circlet()
        self.wings('wing', ((21., 42, 3.3, 0), (17.5, 60, 3.1, .8), (13.0, 80, 2.6, 1.6)), (11.8, 1.0, 6.6))
        self.halo()
        self.crook()
        self.case()

    def coat(self):
        self.vest(IVORY, lift=1.0, open_=((96, -.4), (156, -.4)), name='coat', panels=True)
        self.girdle(TAN, half=2.9 if self.woman else 2.1)
        for k, (a0, a1, hem) in enumerate(((25, 98, 44), (90, 178, 38), (182, 270, 38), (262, 335, 44))):
            self.skirt(f'tail{k}', IVORY, a0, a1, 107, hem, flare=.27 if self.woman else .20, pleats=6, deep=1.3, lift=.4 + 1.2 * (k in (0, 3)), swing=2.5, seed=1 + k * 2.3)
        # The sign that every camp knows.
        self.tabard(LINEN, width=18, hem=48, grow=1.5, flare=.20 if self.woman else .17, signs=[((.5, .30), (.5, .48), 3.), ((.24, .37), (.76, .37), 3.)], dye=CROSS)
        lean = self.s.chest
        self.sash(TAN, (15, 150), (-14, 114), half=2.0, name='satchel strap')
        self.pouch('satchel', (-16.5, 5.0, 99), (-.88, .47, 0), (6.4, 6.6, 3.0), TAN)
        self.pouch('kit', (13.5, 9.8, 102.5), (.60, .80, 0), (3.0, 3.4, 1.9), TAN, FAR)
        # Three small bottles in loops across the strap.
        for k, dye in enumerate((0x58d08a, 0xe08a4a, 0x6aa8e0)):
            t = .60 + .13 * k
            x, z = 15 - 29 * t, 150 - 36 * t
            at, f = self.rest(x, z, 4.4), axes(lean.frame @ arr(.32, 0, 1), (0, 1, 0))
            glass = Stuff(dye, finish=Finish('Crystal'), glow=.22, mottle=.1, deep=0x101820)

            def bottle(P, at=at, f=f):
                q = (P - at) @ f
                r, h = length(q[:, :2]), q[:, 2]
                return smin(cmax(r - 1.6, np.abs(h) - 2.3, .6), cmax(r - .75, np.abs(h - 3.0) - 1.1, .2), .4)

            def cap(P, at=at, f=f):
                q = (P - at) @ f
                r, h = length(q[:, :2]), q[:, 2]
                return np.minimum(cmax(r - 1.05, np.abs(h - 4.2) - .6, .2), cmax(r - 1.85, np.abs(h + .4) - .6, .2))
            self.cast(bottle, at, (5, 5, 6), .2, glass, 'Chest', name=f'bottle{k}')
            self.cast(cap, at, (5, 5, 6), .2, CORK, 'Chest', name=f'cork{k}')

    def gorget(self):
        """A high collar that folds open in front. She always wears it. His plain shirt has its own."""
        lean = self.s.chest

        def shape(P):
            q = lean(P)
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            a = np.arctan2(x, y + 1)
            r = np.sqrt(x ** 2 + (y + 1.5) ** 2)
            d = r - 8.8 - .22 * np.maximum(0, z - 154) - 1.4 * ramp(156, 163, z) * ramp(.9, .2, a)
            top = 161.5 + 3.0 * ramp(.6, 2.2, a)
            return d, np.maximum(np.maximum(z - top, 150 - z), (.26 + .020 * np.maximum(0, z - 152) - a) * 9)
        mid = lean.at(0, 0, 157)
        name = 'high collar' if self.woman else 'gorget'
        if self.woman:  # Her shirt ends at the collar and not in it.
            for i, (part, v, *_) in enumerate(self.m.parts):
                if part.startswith('bare'):
                    self.keep((shape(v)[0] > .9) | (lean(v)[:, 2] < 150), i, part)
            self.m.parts = [p for p in self.m.parts if not p[0].startswith('bare shirt collar')]
        self.cast(lambda P: plate(*shape(P), .4, 1.0, .3), mid, (16, 16, 12), .28, IVORY, 'Chest', weave, name=name)
        self.cast(lambda P: border(*shape(P), .4, 1.6, 1.0, .3), mid, (16, 16, 12), .24, self.trim, 'Chest', name=name + ' edge')
        self.diamond(self.rest(0, 138.5, 4.6, self.yoke), self.s.chest.frame @ arr(0, .95, .30), 3.6, 'Chest', 'throat')

    def stole(self, name, long, wide=0.):
        """A band of green cloth around the neck with a cross at either end."""
        def bind(p, uv):
            """It lies on the chest and swings below the belt."""
            z, x = self.s.chest(p.astype(R))[:, 2], ramp(-6, 6, p[:, 0])
            w, k = ramp(124, 112, z), ramp(108, 92, z) * .6
            return {'Chest': 1 - w, 'Body': w * (1 - k), 'CoatNear': w * k * (1 - x), 'CoatFar': w * k * x}

        def lift(z):
            """It comes out from under the upper collar and lies on the lower one."""
            return 3.6 + 2.0 * ramp(150, 134, z)

        def coat(P):
            q, z = self.s.hips(P), self.s.chest(P)[:, 2]
            skirt = length(q[:, :2]) - self.trunk.around(np.arctan2(q[:, 0], q[:, 1]), 107) - .8 - (.27 if self.woman else .20) * (107 - q[:, 2])
            return np.where(P[:, 2] > 109, np.minimum(self.form(P), self.yoke(P) + 2.9 - lift(z) + 9 * ramp(134, 129, z)), np.minimum(self.form(P), skirt))
        wide, rows = 6.4 + wide, np.linspace(156, 134, 12)
        for side in (NEAR, FAR):
            lie = [[self.s.chest(self.rest(side * (8.6 + k * wide / 2), z, float(lift(z)), self.yoke)[None])[0, 1] for z in rows] for k in (-1, 0, 1)]

            def surface(u, v, side=side, lie=lie):
                k = 2 * u - 1
                top = profile(8.6 + k * wide / 2, self.COLLAR) + 1.4  # It starts under the hem of the collar.
                z = top + (156 - long - top) * v - 3.4 * (1 - np.abs(k)) * v ** 5
                a, b, c = (np.interp(-z, -rows, y) for y in lie)
                y = b + (c - a) / 2 * k + ((a + c) / 2 - b) * k * k
                return np.stack([side * (8.6 - 1.8 * v + k * wide / 2 * (1 + .25 * np.sin(v * 2.4))), y + (.5 * np.sin(v * 5 + side) + .55 * np.sin(u * 9 + v * 3)) * ramp(132, 118, z), z], -1)
            at, tall = 1 - 9.5 / long, 1 / long
            self.hang(name + SIDE[side], surface, SAGE, bind, self.s.chest, nu=18, nv=60, thick=.7, over=coat, clear=2.9, piping=.7, dye=self.trim,
                      signs=[((.5, at - 3.2 * tall), (.5, at + 3.2 * tall), 1.5), ((.5 - 2.2 / wide, at - .6 * tall), (.5 + 2.2 / wide, at - .6 * tall), 1.5)])

    # What is on the head. The face is open in every grade.
    @staticmethod
    def wrapped(q):
        """The head in its cloth."""
        return smin(egg(q, (0, -1.0, .8), (11.7, 14.0, 15.8)), egg(q, (0, -8.0, -2.5), (9.6, 8.4, 9.5)), 4.)

    @staticmethod
    def window(q):
        """Where the cloth is open: from the hairline to behind the cheeks. Positive inside."""
        x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
        return np.minimum((y - 1.6 - .14 * z) * .95, (9.3 - .030 * x * x - z) * .8)

    def headcloth(self):
        """Clean linen. Hers falls over the collar to the shoulder blades and leaves the shoulders free. His
        ends at the nape."""
        G, low = self.G, -32. if self.woman else -10.5

        def form(P):
            q = self.local(P)
            z = q[:, 2]
            fall = (np.sqrt(q[:, 0] ** 2 + (q[:, 1] + 2.0) ** 2) - profile(z, [(-40, 14.5), (-26, 13.0), (-16, 11.4), (-8, 11.2), (0, 12.2)])) * .9
            if self.woman:  # Below it lies on whatever is around the neck.
                fall = smin(fall, self.yoke(P) - 5.6, 2.)
            a = np.arctan2(q[:, 0], q[:, 1])
            fold = .55 * np.sin(a * 13 + 1.2 * np.sin(z * .12)) * ramp(-6, -20, z) + .22 * np.sin(z * .9 + 2.2 * np.sin(a * 2.)) * ramp(4, 12, np.abs(q[:, 0]) + 3)
            d = smin(smax(self.wrapped(q), -12 - z, 2.), np.maximum(fall, z + 6), 3.)
            back = q[:, 1] - 1.6 + .10 * np.minimum(0, z + 6)  # The edges of the fall lean back over the shoulder.
            wide = np.abs(q[:, 0]) - profile(z, [(-32, 8.5), (-26, 11.5), (-16, 12.6), (-8, 13.6), (-2, 20)])
            return q, d - fold, np.maximum(np.maximum(np.where(z > -5, self.window(q), np.maximum(back, self.window(q))), wide), low - 1.2 * np.sin(a * 5) - z)

        def cloth(P):
            q, d, e = form(P)
            return plate(d, e, 0, 1.0, .35) * G

        def band(P):
            q, d, e = form(P)
            return border(d, e, .1, 1.7, 2.3, .4) * G

        def sign(P):
            """Later there is one of metal in its place."""
            q = self.local(P)
            x, z = np.abs(q[:, 0]), np.abs(q[:, 2] - 14.2)
            arm = np.minimum(np.maximum(x - 1.05, z - 3.1), np.maximum(z - 1.05, x - 3.1))
            return np.maximum(cmax(np.abs(self.wrapped(q) - .6) - .55, arm, .2), -q[:, 1]) * G

        def bind(v):
            w = ramp(-9, -20, self.local(v)[:, 2])
            return {'Head': 1 - w, 'Chest': w}
        mid = self.onhead(0, -5, -8)
        self.cast(cloth, mid, (26, 24, 30), .30, IVORY, bind, weave, name='headcloth')
        self.cast(band, mid, (26, 24, 30), .26, SAGE, bind, weave, name='lining')
        self.cast(sign, self.onhead(0, 8, 13), (6, 8, 7), .22, CROSS, 'Head', name='plain cross')

        def head(q):
            """His beard is free under the cloth."""
            return self.wrapped(q) if self.woman else np.minimum(self.wrapped(q), egg(q, (0, 5.5, -11.5), (8.0, 9.5, 14)))
        self.visage(head, lambda q: self.window(q) > -.6, -.9, free=self.woman)

    def circlet(self):
        """A band of metal over the cloth, with the cross of the crest before it. The first one, of
        copper, has a cross that stands over the brow."""
        G = self.G

        def shape(P):
            q = self.local(P)
            return cmax(np.abs(self.wrapped(q) - 1.0) - .65, np.abs(q[:, 2] - 9.6 - .10 * q[:, 1] + .10 * np.maximum(0, q[:, 1] - 8)) - 1.35, .3) * G

        def flat(P):
            q = self.local(P)
            x, y = np.abs(q[:, 0]), q[:, 2] - 12.4
            bars = np.minimum(np.maximum(x - 1.35, np.abs(y) - 4.6), np.maximum(np.abs(y - .6) - 1.35, x - 4.0))
            return np.maximum(cmax(np.abs(self.wrapped(q) - 1.5) - .9, bars, .4), -q[:, 1]) * G
        self.cast(shape, self.onhead(0, 0, 10), (16, 18, 11), .22, self.trim, 'Head', name='circlet')
        at = arr(0, 8, 13.0)
        for _ in range(24):
            at[1] += float(2.7 - self.wrapped(at[None])[0]) * .8
        self.diamond(self.onhead(*at), self.turn @ arr(0, .93, .36), 2.5, 'Head', 'circlet gem', .85)
        self.cast(flat, self.onhead(0, 6, 12), (7, 10, 8), .22, self.trim, 'Head', name='crosslet')

        def standing(P):
            q = self.local(P) - at + arr(0, .8, 0)
            x, y, z = np.abs(q[:, 0]), q[:, 1] + .30 * q[:, 2], q[:, 2]
            high = np.abs(z - 9.2)
            arms = np.minimum(np.maximum(x - 1.7 - .06 * high, high - 5.6), np.maximum(high - 1.7 - .06 * x, x - 5.6))
            return cmax(np.abs(y) - .75, np.minimum(arms, np.maximum(x - 1.3, np.abs(z) - 5)), .3) * G
        self.cast(standing, self.onhead(*(at + arr(0, -2.5, 5))), (9, 8, 12), .22, self.trim, 'Head', name='standing cross')

    def halo(self):
        """It stands behind the head of an Elite, a ring with twelve rays."""
        o, G = arr(0, -9.5, 9.0), self.G

        def shape(P):
            q = self.local(P) - o
            x, y, z = q.T
            r, a = np.hypot(x, z), np.arctan2(x, z) / (2 * np.pi) * 12
            k = np.round(a)
            side, tip = np.abs(a - k) * r * np.pi / 6, np.where(k % 3 == 0, 27.5, 23.0)
            t = np.clip((r - 16.5) / (tip - 16.5), 0, 1)
            ray = np.maximum(cmax(np.abs(y) - .75 + .4 * t, (side - 2.3 * (1 - t) ** .8) * .85, .25), np.maximum(16 - r, r - tip))
            ring = cmax(np.abs(y) - 1.0, np.abs(r - 16.2) - 1.35, .5)
            thin = np.sqrt((r - 12.6) ** 2 + y ** 2) - .55
            hold = np.maximum(rod(np.stack([np.abs(x), y, z], -1), (8.5, 3.5, 2.0), (12.4, 0, 8.4), .7), -9)
            return np.min([ray, ring, thin, hold], 0) * G
        self.cast(shape, self.onhead(*o), (32, 8, 32), .28, self.trim, 'Head', name='halo')

    def crook(self):
        foot, up = self.haft()
        o = self.s.grip[NEAR]
        M = axes(up, (0, 1, 0))
        self.held(NEAR, 'Tool', up * 20)
        self.m.bone('Staff', (0, 0, 0), (0, 0, 6), 'Company')
        top, low = 60., -float((o - foot) @ up)
        self.m.bone('Impact', o + up * (top + 14), o + up * (top + 20), 'Tool')
        turn_ = 1 if (M @ arr(1, 0, 0))[0] > 0 else -1
        end = arr(-11.4, 0, 62)  # Every lantern hangs here, away from the head.

        def local(P):
            q = (P - o) @ M
            return q * arr(turn_, 1, 1)
        long, mid = top - low, (top + low) / 2

        def wood(P):
            q = local(P)
            z, r = q[:, 2], length(q[:, :2])
            return np.maximum(r - 1.45 - .12 * np.sin(z * .4) * np.sin(z * .13), np.maximum(low + 4 - z, z - top))
        self.cast(wood, o + up * mid, np.abs(M) @ arr(3, 3, long / 2 + 1) + 1, .3, ASH, 'Tool', name='pole')

        def fittings(P):
            q = local(P)
            z, r = q[:, 2], length(q[:, :2])
            g = np.min([cmax(r - 2.3, np.abs(z - at) - .9, .4) for at in (11.5, -11.5, low + 28)], 0)
            return np.minimum(g, cmax(r - np.interp(z, [low, low + 7], [.8, 2.1]).astype(R), np.maximum(low - z, z - low - 7), .2))
        self.cast(fittings, o + up * mid, np.abs(M) @ arr(4, 4, long / 2 + 2) + 1, .26, self.trim, 'Tool', name='pole bands')

        def wrap(P):
            q = local(P)
            t = ((q[:, 2] / 1.7 + np.arctan2(q[:, 0], q[:, 1]) / (2 * np.pi)) % 1.) - .5
            return cmax(length(q[:, :2]) - 1.62 - .16 * np.cos(t * np.pi), np.abs(q[:, 2]) - 8, .2)
        self.cast(wrap, o, (5, 5, 11), .22, WRAP, 'Tool', name='pole grip')

        def head(name, line, radii, stuff, more=None, socket=True):
            def shape(P):
                q = local(P)
                g = cord(q, [*line, tuple(end)], radii, 0, 6)
                if socket:
                    g = np.minimum(g, cmax(length(q[:, :2]) - 2.5, np.abs(q[:, 2] - top + 2) - 3.2, .4))
                return np.minimum(g, more(q)) if more else g
            self.cast(shape, o + up * 76 + M @ arr(-4 * turn_, 0, 0), np.abs(M) @ arr(22, 5, 30) + 1, .26, stuff, 'Tool', name=name)

        def leaves(q):
            """Small leaves where the metal starts to bend."""
            return np.minimum(rod(q, (0, 0, 64), (5.4, 0, 72), 1.3, .15), rod(q, (0, 0, 61), (-5.0, 0, 68), 1.3, .15))

        def sun(q):
            """Another curl inside the first, the cross of the crest over it, and leaves all along its back."""
            back = [rod(q * arr(1, 1.6, 1), a, b, 1.5, .15) for a, b in (((3.6, 0, 74), (9.8, 0, 81)), ((4.4, 0, 82), (10.8, 0, 90)), ((2.0, 0, 90), (7.0, 0, 99)), ((-17.5, 0, 84), (-23.0, 0, 89)), ((-17.0, 0, 78), (-22.6, 0, 80)))]
            curl = cord(q, [(3.8, 0, 78), (-3.0, 0, 82), (-7.6, 0, 87), (-3.6, 0, 91), (-1.4, 0, 86.5)], (1.2, 1.1, .95, .8, .5), 0, 5)
            x, y, z = np.abs(q[:, 0] + 7.2), np.abs(q[:, 1]), np.abs(q[:, 2] - 102.6)
            arm = np.minimum(np.maximum(x - 1.5 - .08 * z, z - 5.6), np.maximum(z - 1.5 - .08 * x, x - 5.6))
            return np.min([*back, curl, cmax(y - 1.0, arm, .3)], 0)
        head('peg', [(0, 0, 50), (-2.4, 0, 58), (-7.4, 0, 65.0)], (1.4, 1.25, 1.1, .8), ASH, socket=False)
        head('hook', [(0, 0, 57), (0, 0, 64), (-1.2, 0, 71), (-6.6, 0, 74.5), (-10.8, 0, 70.5)], (1.6, 1.6, 1.4, 1.2, 1., .6), self.trim)
        head('crook', [(0, 0, 57), (0, 0, 66), (2.8, 0, 75), (-1.4, 0, 84), (-9.6, 0, 84.5), (-14.0, 0, 76)], (1.75, 1.75, 1.7, 1.6, 1.4, 1.1, .6), self.trim, leaves)
        head('great crook', [(0, 0, 57), (0, 0, 66), (4.6, 0, 78), (2.0, 0, 90), (-7.4, 0, 95.5), (-16.4, 0, 89), (-17.0, 0, 77)], (2.1, 2.1, 2.1, 1.95, 1.75, 1.5, 1.2, .7), self.trim, sun)
        # The lantern swings from the end of the crook.
        end = o + M @ (end * arr(turn_, 1, 1))
        self.m.bone('Sway', end, end - arr(0, 0, 14), 'Tool')
        for name, k in (('small lantern', .82), ('lantern', 1.05), ('great lantern', 1.5)):
            c = end - arr(0, 0, 11.3 * k)

            def cage(P, c=c, k=k):
                q = (P - c) / k
                x, y, z = q.T
                a, r = np.arctan2(y, x), length(q[:, :2])
                g = np.min([cmax(r - s, np.abs(z - h) - w, .3) for h, s, w in ((5.2, 3.8, .55), (-5.4, 3.8, .7), (6.6, 2.4, .8), (-6.8, 2.5, .6))], 0)
                post = np.maximum(np.sqrt((r - 3.35) ** 2 + (r * np.sin(3 * a) / 3) ** 2) - .42, np.abs(z) - 5.4)
                ring = np.sqrt((np.sqrt(x ** 2 + (z - 9.2) ** 2) - 1.9) ** 2 + y ** 2) - .38
                return np.min([g, post, ring], 0) * k
            self.cast(cage, c + arr(0, 0, k), arr(6, 6, 12) * k, .2 * max(1, k), self.trim, 'Sway', name=name)
            self.crystal(c, (0, 0, 1), 2.35 * k, 4.6 * k, 4.6 * k, name + ' flame', 'Sway')

    def case(self):
        """Bandages, needle and thread, and a small saw that nobody talks about."""
        o = self.s.grip[FAR]
        self.held(FAR, 'Carry')
        f = np.column_stack([arr(1, -.06, 0), arr(.06, 1, 0), arr(0, 0, 1)]).astype(R)
        c = o - arr(0, 0, 13.6) + f @ arr(.6, 0, 0)
        half = arr(5.4, 14.5, 8.8)

        def hull(P):
            return brick((P - c) @ f, half, 1.3)

        def leather(P):
            q = (P - c) @ f
            seam = np.maximum(np.abs(np.abs(q[:, 2] - 3.6)) - .22, -hull(P) - .5)
            return smax(hull(P) - .10 * np.sin(q[:, 1] * .8) * np.sin(q[:, 2] * .7), -seam, .2)

        def metal(P):
            q = (P - c) @ f
            a = np.abs(q)
            d = hull(P)
            corner = np.maximum(np.maximum(d - .45, -d - .5), np.maximum(half[1] - 3.4 - a[:, 1], half[2] - 3.4 - a[:, 2]))
            band = np.maximum(np.abs(d) - .5, np.abs(a[:, 1] - 8.0) - .9)
            clasp = np.maximum(box(q - arr(half[0] + .3, 0, 3.6), arr(.7, 1.6, 1.7), .4), -9)
            ends = np.minimum(rod(np.stack([q[:, 0], a[:, 1], q[:, 2]], -1), (0, 5.4, half[2]), (0, 5.4, half[2] + 4.0), .75), 9)
            return np.min([corner, band, clasp, ends], 0)

        def handle(P):
            q = (P - c) @ f
            return cord(q, [(0, -5.4, half[2] + 3.6), (0, -3.4, 13.4), (0, 3.4, 13.4), (0, 5.4, half[2] + 3.6)], (1.0, 1.35, 1.35, 1.0), 0, 5)

        def badge(P):
            q = np.abs((P - c) @ f + arr(0, 0, 2.2))
            return np.maximum(cmax(q[:, 0] - half[0] - .35, length(q[:, 1:]) - 4.8, .2), half[0] - .6 - q[:, 0])

        def sign(P):
            x, y, z = np.abs((P - c) @ f + arr(0, 0, 2.2)).T
            return np.maximum(cmax(x - half[0] - .75, np.minimum(np.maximum(y - 1.2, z - 3.6), np.maximum(z - 1.2, y - 3.6)), .2), half[0] - .6 - x)
        reach = arr(8.5, 17, 17)
        self.cast(leather, c, reach, .30, TAN, 'Carry', name='case')
        self.cast(badge, c, reach, .26, IVORY, 'Carry', name='case badge')
        self.cast(sign, c, reach, .26, CROSS, 'Carry', name='case sign')
        self.cast(metal, c + arr(0, 0, 2), reach, .26, self.trim, 'Carry', name='case metal')
        self.cast(handle, c + arr(0, 0, 11), (4, 9, 7), .24, HIDE, 'Carry', name='case handle')
