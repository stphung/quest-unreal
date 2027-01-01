"""The Saboteur: whatever stands in the way will not stand there for long.

The hood and the round goggles come from the crest. The coat has seen fire. There is a row
of charges across the chest, a spanner, and one short fuse that is already burning. A recruit
has that and little more. A small keg and one leather shoulder come next, then a barrel across
the back, steel plates and a spanner with two heads, and at last cogs of gold on the shoulders
and a rocket behind each of them.
"""
import numpy as np

from fabrics import Fabric, Finish
from .weaves import cut

from .anatomy import FAR, NEAR, SIDE
from .figure import Stuff, pigment
from .soldier import HIDE, WRAP, Soldier, scars
from .forge import R, arr, axes, ball, box, cmax, cord, length, norm, ramp, rod, smax, smin

RUST = Stuff(0xb8652a, 0x8f4a2a, rough=.90, mottle=.15, scale=.05, deep=0x2c1014)
COAT = Stuff(0x7d4a2c, 0x57332a, rough=.66, mottle=.2, scale=.08, deep=0x1d0f12)
SLATE = Stuff(0x4f6675, 0x3d4f66, rough=.92, mottle=.13, scale=.05, deep=0x111a26)
SOOT = Stuff(0x423c44, 0x322f3c, rough=.92, mottle=.15, scale=.05, deep=0x0f0d15)
IRON = Stuff(0x68707e, 0x8b929c, finish=Finish('Iron'), sky=.9, mottle=.2, scale=.06, deep=0x15151f)
CHARGE = Stuff(0xc7402c, 0x9c2c2a, rough=.8, mottle=.14, scale=.1, deep=0x330e14)
OAK = Stuff(0x8a5c38, 0x65412e, finish=Finish('Wood'), mottle=.25, scale=.14, deep=0x20110f)
FUSE = Stuff(0xcdb98c, 0x9a8460, rough=.95, mottle=.2, scale=.3, deep=0x2c2018)
SPARK = Stuff(0xffb347, 0xfff0b0, rough=.3, glow=1.3, mottle=0.)


class Saboteur(Soldier):
    CLOTH, UNDER = SLATE, SOOT
    GEM = Stuff(0xd8321c, 0xff8a3c, finish=Finish('Crystal'), glow=.26, mottle=.06, deep=0x4a0c10)
    EYES = 0x9a6a3a
    MOVES = dict(elbow_far=(34.5, -8.5, 123), wrist_far=(38, 14.5, 117), grip_far=(38.4, 23.0, 121))
    FABRICS = {
        **cut(Fabric('MilledWool'), 'shirt'),
        **cut(Fabric('Canvas', wear=.46), 'boot cuff', 'bracer', 'coat', 'tail', 'great tail', 'hood', 'mantle', 'lappet'),
        **cut(Fabric('Cord', .7), 'wick', 'small keg fuse', 'keg fuse', 'fuse'),
        # Across the front, pressed smooth where the tools rub. Same bolt as a ridge tent.
        'apron': Fabric('Canvas', scale=.82, wear=.75, axis='x'),
    }
    OWN = {'coat': 1, 'tail': 1, 'great tail': 1}
    WORN = {'bare': 'C', 'lappet': 'C', 'short': 'C', 'stick': 'C', 'sleeve': 'URE', 'mantle': 'URE', 'throat': 'URE', 'harness': 'URE', 'goggles down small': 'CU', 'goggles up small': 'CU',
            'shoulder': 'U', 'loupe': 'U', 'small keg': 'U', 'spanner': 'U', 'bundle': 'UR', 'tail': 'CUR', 'goggles down wide': 'RE', 'goggles up wide': 'RE', 'muffs': 'RE',
            'grip': 'CU', 'plate': 'R', 'keg': 'R', 'twin': 'R', 'lamp': 'E', 'cog': 'E', 'rocket': 'E', 'bomb': 'E', 'great': 'E'}

    def wear(self):
        self.shoulders(SLATE)
        self.coat()
        for side in (NEAR, FAR):
            self.hose(side, down=16)
            self.boot(side, HIDE, top=14, cuff=COAT, straps=(26, 36))
            self.toecap(side)
            self.sleeve(side, caped=False), self.sleeve(side)
            self.bracer(side, COAT, end=0.)
            self.hand(side, bar=None if side == NEAR else arr(.10, -.12, 1), thick=1.9 if side == NEAR else 2.6)
        self.mantle(RUST, low=((0, 132), (8, 139), (16, 140), (26, 133)), back=134, lift=2.2, fold=1.2)
        self.mask(RUST)
        self.hood(RUST)
        self.lappets(RUST)
        self.diamond(self.rest(0, 142.5, 4.4, self.yoke), self.s.chest.frame @ arr(0, .95, .30), 3.6, 'Chest', 'throat')
        for name, wide, high in (('small', 3.35, 3.35), ('wide', 4.1, 4.6)):
            self.goggles('goggles down ' + name, True, wide), self.goggles('goggles up ' + name, False, high)
        self.loupe(), self.muffs(), self.lamp()
        lames = ((-26, 50, 2.6, 11.2), (42, 80, 1.6, 11.4), (72, 112, .6, 10.6))
        self.pauldron(NEAR, 'shoulder', 1.10, lames, HIDE, guard=False, chest=.65, clear=.8)
        self.pauldron(NEAR, 'plate', 1.24, lames, self.plate, chest=.60, clear=.8), self.pauldron(FAR, 'plate', 1.10, lames, self.plate, guard=False, chest=.60, clear=.8)
        for side in (NEAR, FAR):
            self.pauldron(side, 'great plate', 1.26, lames, self.plate, guard=False, chest=.62, clear=.8)
            self.cog(side, 1.26)
        self.bandolier()
        self.powder()
        self.spanner()
        self.lit()
        self.belongings()

    def coat(self):
        self.vest(SLATE, lift=.1, thick=.9, open_=((90, -5), (156, -5)), name='shirt', band=.6)
        self.vest(COAT, lift=1.1, open_=((96, 1.0), (108, 2.2), (124, 5.5), (140, 8), (156, 9)), name='coat', panels=True)
        self.girdle(HIDE)
        for name, longer, flare in (('tail', 0, .21), ('great tail', 24, .26)):
            for k, (a0, a1, hem) in enumerate(((28, 104, 46), (96, 178, 40), (182, 264, 40), (256, 332, 46))):
                self.skirt(f'{name}{k}', COAT, a0, a1, 107, hem - longer, flare=flare, pleats=5, deep=1.1, lift=.4 + 1.2 * (k in (0, 3)), swing=3, seed=3 + k * 1.7)
        self.skirt('apron', SOOT, -26, 26, 107, 74, flare=.12, pleats=5, deep=.6, lift=.4, point=3, nu=40, nv=36)

    def toecap(self, side):
        o, M = self.ground(side)
        k = .90 if self.woman else 1.

        def cap(P):
            q = (P - o) @ M / k ** 2
            d = smax(self.shoe(q), q[:, 1] - 23, 1.2)
            return np.maximum(np.maximum(np.abs(d - .3) - .5, 13.5 + .05 * q[:, 0] ** 2 - q[:, 1]), 1.0 - q[:, 2])
        self.cast(cap, o + self.s.toe[side] * 17 + arr(0, 0, 3), (10, 10, 5), .24, self.plate, 'Leg' + SIDE[side] + 'Foot', scars(.9, 5), name='toecap' + SIDE[side])

    def goggles(self, name, down, wide):
        """Over the eyes, or pushed up onto the hood."""
        G = self.G
        spots = {}
        for side in (NEAR, FAR):
            if down:
                x, y, z = self.sight[side]
                spots[side] = arr(side * max(abs(x) * 1.04, wide + .4), y + 1.3, z), norm(arr(side * .22, 1, -.02))
            else:
                at, slope = self.onhood(side * (wide + .95), 12.6, 1.9)
                spots[side] = at, norm(slope + arr(0, .8, 0))

        def cups(q, r0, z0, z1):
            d = None
            for side, (at, face) in spots.items():
                u = (q - at) @ axes(face)
                k = length(u[:, :2])
                c = np.maximum(np.abs(k - r0) - .55, np.maximum(z0 - u[:, 2], u[:, 2] - z1))
                d = c if d is None else np.minimum(d, c)
            return d
        a, b = (spots[k][0] for k in (NEAR, FAR))
        mid = (a + b) / 2

        def brass(P):
            q = self.local(P)
            g = np.minimum(cups(q, wide, -2.4, .9), cups(q, wide + .25, .1, 1.5))
            for side, (at, face) in spots.items():
                f = axes(face)
                u = (q - at) @ f
                r = length(u[:, :2])
                g = np.minimum(g, np.maximum(np.maximum(r - wide, .9 - r) * .9, np.abs(u[:, 2] + 2.0) - .5) if not down else 9)
                ang = np.arctan2(u[:, 1], u[:, 0])
                knurl = np.maximum(np.maximum(np.abs(r - wide - .85) - .25, np.abs(u[:, 2] - .8) - .5), .35 - np.abs(np.sin(ang * 6)))
                g = np.minimum(g, knurl * .8)
            bridge = rod(q, a + (mid - a) * .62 + arr(0, .3, .4), b + (mid - b) * .62 + arr(0, .3, .4), .62)
            return np.minimum(g, bridge) * G

        def glass(P):
            q = self.local(P)
            d = None
            for side, (at, face) in spots.items():
                u = (q - at) @ axes(face)
                k = length(u[:, :2])
                c = np.maximum(k - wide + .3, np.abs(u[:, 2] - .55 + .045 * k * k) - .35)
                d = c if d is None else np.minimum(d, c)
            return d * G

        def shine(q, n, col, m):
            q = self.local(q)
            out = np.zeros(len(q), R)
            for side, (at, face) in spots.items():
                u = (q - at) @ axes(face)
                k = length(u[:, :2])
                out += np.where(k < wide + .3, ramp(.75, .3, np.hypot(u[:, 0] * 1. + .9 * side * side, u[:, 1] - 1.2)) + .35 * ramp(.6, 1., k / wide), 0)
            return col * (.75 + .5 * out)[:, None] + (ramp(.6, 1., out) * .6)[:, None]
        centre = self.onhead(*mid)
        self.cast(brass, centre, (15, 10, 9), .17, self.trim, 'Head', name=name)
        self.cast(glass, centre, (15, 10, 9), .17, self.gem, 'Head', shine, name=name + ' glass')

        def band(P):
            q = self.local(P)
            if down:
                d = np.min([rod(q, spots[k][0] + arr(k * 2.8, -1.4, .1), arr(k * 9.6, 1.0, spots[k][0][2] + 1.0), 1.0, 1.3) for k in spots], 0)
                return np.maximum(d, self.cowled(q) + .6) * G
            tilt = q[:, 2] - mid[2] - .30 * (q[:, 1] - mid[1])
            d = self.cowled(q)
            near = np.min([length((q - at) - ((q - at) @ face)[:, None] * face) for at, face in spots.values()], 0)
            return np.maximum(cmax(np.abs(d - .9) - .45, np.abs(tilt) - 1.25, .25), np.where(q[:, 1] > 0, wide - near, -9)) * G
        self.cast(band, centre if down else self.onhead(0, -2, 9), (14, 12, 8) if down else (16, 19, 14), .28, HIDE, 'Head', name=name + ' band')

    def loupe(self):
        """One more lens on an arm, for small screws."""
        at, f = arr(-17.6, 5.4, 13.6), axes(norm(arr(-.25, 1, .05)))

        def shape(P):
            q = self.local(P)
            u = (q - at) @ f
            ring = cmax(np.abs(length(u[:, :2]) - 4.0) - .65, np.abs(u[:, 2]) - 1.0, .3)
            root = cmax(np.abs(q[:, 0] + 11.9) - 1.4, length(q[:, 1:] - arr(2.0, 5.0)) - 2.8, .4)
            return np.min([ring, root, cord(q, [(-12.4, 2.0, 5.0), (-16.0, 3.2, 5.6), (-17.6, 5.0, 9.4)], (1.1, .9, .8), 0, 5)], 0) * self.G
        self.cast(shape, self.onhead(-15, 4, 10), (10, 8, 12), .2, self.trim, 'Head', name='loupe')
        self.cast(lambda P: (lambda u: cmax(length(u[:, :2]) - 3.8, np.abs(u[:, 2]) - .35, .2))((self.local(P) - at) @ f) * self.G, self.onhead(*at), (6, 5, 6), .2, self.gem, 'Head', name='loupe glass')

    def muffs(self):
        """Cups over the ears. Whoever has them has stood close to something loud."""
        def parts(P):
            q = self.local(P)
            x, r = np.abs(q[:, 0]), length(q[:, 1:] - arr(-.6, .6))
            return q, x, r

        def cups(P):
            q, x, r = parts(P)
            return cmax(np.abs(x - 14.0) - 2.9 + .035 * r * r, r - 6.6, .8) * self.G

        def rims(P):
            q, x, r = parts(P)
            ring = np.sqrt((r - 6.7) ** 2 + (x - 13.0) ** 2) - 1.15
            bolt = cmax(np.abs(x - 16.8) - .9, r - 2.0, .4)
            d = self.cowled(q)
            band = np.maximum(cmax(np.abs(d - 1.0) - .7, np.abs(q[:, 1] + .6) - 1.7, .3), 5.0 - q[:, 2])
            return np.min([ring, bolt, band], 0) * self.G
        self.cast(cups, self.onhead(0, 0, 1), (21, 9, 9), .24, self.plate, 'Head', name='muffs')
        self.cast(rims, self.onhead(0, 0, 8), (21, 9, 17), .24, self.trim, 'Head', name='muffs band')

    def lamp(self):
        """It burns on the crown of the hood, over a crest of gold."""
        at = arr(0, 3.0, 18.)
        for _ in range(24):
            at[2] += float(5.2 - self.cowled(at[None])[0]) * .8

        def shape(P):
            q = self.local(P) - at
            r, y = np.hypot(q[:, 0], q[:, 2]), q[:, 1]
            drum = np.maximum(cmax(r - 5.4 - .10 * y, np.abs(y) - 5.0, .5), -np.maximum(r - 4.8, 2.0 - y))
            lip = np.sqrt((r - 5.9) ** 2 + (y - 5.0) ** 2) - .95
            i = np.clip(np.round(np.degrees(np.arctan2(q[:, 0], q[:, 2])) / 40), -2, 2) * np.deg2rad(40)
            u, w = q[:, 0] * np.cos(i) - q[:, 2] * np.sin(i), q[:, 0] * np.sin(i) + q[:, 2] * np.cos(i)
            fin = cmax(np.abs(u) - 1.35 * np.clip((13.0 - w) / 8, 0, 1), np.maximum(np.abs(y + 1.5) - 2.4, 4 - w), .3)
            return np.min([drum, lip, fin], 0) * self.G
        self.cast(shape, self.onhead(*(at + arr(0, 0, 3))), (15, 9, 12), .22, self.trim, 'Head', name='lamp')
        self.cast(lambda P: (lambda q: cmax(np.hypot(q[:, 0], q[:, 2]) - 4.9, np.abs(q[:, 1] - 4.4 + .05 * (q[:, 0] ** 2 + q[:, 2] ** 2)) - .9, .3))(self.local(P) - at) * self.G,
                  self.onhead(*(at + arr(0, 4, 0))), (8, 5, 8), .22, SPARK, 'Head', name='lamp glass')

    def cog(self, side, big):
        """Half of a gear stands on the shoulder."""
        (o, M), k = self.onshoulder(side), big * (.75 if self.woman else 1.)

        def shape(P):
            q = (P - o) @ M / k - arr(13.0, -.5, 9.5)
            x, y, z = q.T
            r, a = np.hypot(x, z), np.arctan2(x, z)
            teeth = r - 11.6 - 2.9 * ramp(-.25, .35, np.cos(a * 11))
            disc = np.maximum(cmax(np.abs(y) - 1.9, teeth, .4), 7.6 - r)
            spoke = np.maximum(cmax(np.abs(y) - 1.2, np.abs(r * np.sin(a * 2.5)) / 2.5 - 1.1, .3), r - 8.5)
            return np.min([disc, spoke, cmax(np.abs(y) - 2.6, r - 3.2, .4)], 0) * k
        bind = {'Chest': .62, 'Bicep' + SIDE[side]: .38}
        self.cast(shape, o + M @ arr(13, 0, 9.5) * k, np.full(3, 16.5 * k), .26, self.trim, bind, name='cog' + SIDE[side])
        self.crystal(o + M @ (arr(13.0, 1.8, 9.5) * k), M @ arr(0, 1, 0), 2.4, 2.4, 1.6, 'cog stone' + SIDE[side], bind)

    def bandolier(self):
        lean = self.s.chest
        a, b = arr(15, 0, 151), arr(-14, 0, 113)
        self.sash(HIDE, (a[0], a[2]), (b[0], b[2]), half=2.7, name='bandolier', buckle=False)
        way = norm(b - a)
        for k in range(5):
            t = .44 + .115 * k
            x, z = a[0] + (b[0] - a[0]) * t, a[2] + (b[2] - a[2]) * t
            at, f = self.rest(x, z, 4.1), axes(lean.frame @ arr(-way[2], 0, way[0]) * (1 if way[0] > 0 else -1), (0, 1, 0))

            def stick(P, at=at, f=f):
                q = (P - at) @ f
                return cmax(length(q[:, :2]) - 1.45, np.abs(q[:, 2]) - 4.0, .3)

            def loop(P, at=at, f=f):
                q = (P - at) @ f
                r = length(q[:, :2])
                return cmax(np.abs(r - 1.6) - .35, np.abs(q[:, 2]) - 1.2, .2)

            def wick(P, at=at, f=f):
                q = (P - at) @ f
                return cord(q, [(0, 0, 3.6), (0, .2, 5.2), (.7, .6, 6.4), (1.3, 1.1, 6.9)], (.36,) * 4, 0, 4)
            self.cast(stick, at, (6, 5, 6), .24, CHARGE, 'Chest', banded(at, f), name=f'charge{k}')
            self.cast(loop, at, (4, 4, 4), .22, self.trim if k in (0, 4) else HIDE, 'Chest', name=f'loop{k}')
            self.cast(wick, at + f @ arr(.6, .5, 5.2), (3, 3, 3.5), .18, FUSE, 'Chest', name=f'wick{k}')

    def powder(self):
        """It rides high, and nobody walks behind it."""
        s, back = self.s.chest, 3.2 + float(self.trunk.around(np.pi, 146))
        self.cask('small keg', s.at(17.5, -back - 7.6, 157), s.frame @ arr(.42, -.10, 1), 8.2, 12.5)
        self.cask('keg', s.at(0, -back - 16.0, 166), s.frame @ arr(1, 0, 0), 12.0, 33.)
        for side in (NEAR, FAR):
            self.rocket(side, s.at(side * 18.5, -back - 8.0, 168), s.frame @ arr(side * .24, -.10, 1))

            def strap(P, side=side):
                q = s(P)
                d = self.form(P)
                return np.maximum(cmax(np.abs(d - 2.6) - .6, np.abs(q[:, 0] - side * (12.4 + .03 * (q[:, 2] - 140))) - 1.7, .25), np.maximum(108 - q[:, 2], q[:, 2] - 137))
            self.cast(strap, s.at(side * 12, 0, 133), (7, 32, 28), .32, HIDE, self.trunk_bones, name='harness' + SIDE[side])

    def cask(self, name, o, up, r, half):
        M = axes(norm(up), (0, 1, 0))
        bulge = .16 * r / half ** 2

        def hull(q):
            return length(q[:, :2]) - r + bulge * q[:, 2] ** 2

        def wood(P):
            q = (P - o) @ M
            a = np.arctan2(q[:, 0], q[:, 1]) / (2 * np.pi) * 14
            groove = .28 * ramp(.07, .02, np.abs(a - np.round(a)))
            z = np.abs(q[:, 2])
            return np.maximum(cmax(hull(q) + groove, z - half, .5), -np.maximum(hull(q) + 1.3, half - 1. - z))

        def hoops(P):
            q = (P - o) @ M
            z = np.abs(q[:, 2])
            g = np.min([cmax(np.abs(hull(q) - .35) - .6, np.abs(z - h * half) - w, .25) for h, w in ((.90, 1.35), (.42, 1.1))], 0)
            return np.minimum(g, cmax(np.hypot(q[:, 0], q[:, 2]) - 2.0, np.abs(q[:, 1] + r + .6) - .9, .3))

        def sign(q, n, col, m):
            """A flame, burnt into the staves and painted, so that nobody can say they did not know."""
            p = (q - o) @ M
            wide, tall = q[:, 0] - o[0], q[:, 2] - o[2]
            h = (tall + .45 * r) / (.95 * r)
            w = .60 * r * np.sqrt(np.clip(h, 0, 1)) * np.clip(1 - h, 0, 1) ** .8
            flame = ramp(.4, -.4, np.abs(wide + .9 * np.sin(h * 5) * h) - w) * (q[:, 1] < o[1]) * (h > 0) * (h < 1)
            grain = .12 * np.sin(np.arctan2(p[:, 0], p[:, 1]) * 60 + p[:, 2] * .3 + m['blot'] * 4)
            col = col * (1 + grain)[:, None]
            return col * (1 - .85 * flame[:, None]) + pigment(0xe8842c) * .85 * flame[:, None]
        reach = np.abs(M) @ arr(r + 2.5, r + 2.5, half + 2)
        self.cast(wood, o, reach, .34, OAK, 'Chest', sign, name=name)
        self.cast(hoops, o, reach, .28, self.trim, 'Chest', scars(.7, 9), name=name + ' hoops')
        end = arr(.25 * r, -.35 * r, half - 1)
        wick = [o + M @ (end + arr(*p)) for p in ((0, 0, 0), (.6, -1, 4), (2.6, -1.4, 6.4), (5.4, -1.8, 5.8), (7.0, -2.4, 2.5))]
        self.cast(lambda P: cord(P, wick, (.62, .6, .58, .55, .5), 0, 6), np.mean(wick, 0), (9, 9, 9), .22, FUSE, 'Chest', twined, name=name + ' fuse')

    def rocket(self, side, o, up):
        """Its nose is of gold, and it is not for show."""
        M, r = axes(norm(up), (0, 1, 0)), 7.0 * (.88 if self.woman else 1.)

        def tube(P):
            q = (P - o) @ M
            return cmax(length(q[:, :2]) - r, np.abs(q[:, 2]) - 17.0, .5)

        def metal(P):
            q = (P - o) @ M
            z, k = q[:, 2], length(q[:, :2])
            nose = np.maximum(k - (r + 1.3) * np.clip((35. - z) / 19., 0, 1) ** .72, 15.6 - z) * .7
            hoops = np.min([cmax(np.abs(k - r - .2) - .7, np.abs(z - h) - w, .25) for h, w in ((-15.4, 1.5), (-5.0, 1.0), (6.0, 1.0))], 0)
            bell = np.maximum(np.abs(k - r * .55 - .30 * np.maximum(0, -17 - z)) - .6, np.maximum(z + 16.6, -22.5 - z))
            a = np.arctan2(q[:, 0], q[:, 1]) * 3 / (2 * np.pi)
            near = np.abs(a - np.round(a)) * 2 * np.pi / 3 * k
            fin = np.maximum(cmax(near - .6, k - r - 6.5 + .55 * np.maximum(0, z + 16), .3), np.maximum(np.maximum(z + 5.5, -21 - z), r - .5 - k))
            return np.min([nose, hoops, bell, fin], 0)
        reach = np.abs(M) @ arr(r + 8, r + 8, 21) + 1
        self.cast(tube, o, reach, .32, CHARGE, 'Chest', banded(o, M, 17.), name='rocket' + SIDE[side])
        self.cast(metal, o + M @ arr(0, 0, 6), reach + np.abs(M) @ arr(0, 0, 9), .28, self.trim, 'Chest', name='rocket metal' + SIDE[side])

    def spanner(self):
        foot, up = self.haft()
        o = self.s.grip[NEAR]
        flat = norm(arr(.30, .95, 0) - up * float(arr(.30, .95, 0) @ up))
        M = np.column_stack([np.cross(flat, up), flat, up]).astype(R)
        self.held(NEAR, 'Tool', -up * 20)
        self.m.bone('Impact', foot + up * 7, foot + up * 1, 'Tool')
        low = -float((o - foot) @ up)

        def jaw(q, z0, r, gap, turn_, way=1):
            """An open jaw around a six-sided bolt, turned a little as on any good spanner."""
            a = np.deg2rad(turn_)
            x, z = q[:, 0], (q[:, 2] - z0) * way
            u, w = x * np.cos(a) + z * np.sin(a), -x * np.sin(a) + z * np.cos(a)
            head = np.sqrt(u ** 2 + (w * .96) ** 2) - r
            bite = np.maximum(np.abs(u) - gap, w - .09 * r)
            return smax(head, -bite, .3)

        def tool(name, z0, r, wide, top):
            """The jaw at its foot, how wide its bar is, and what is over the hand: a ring or a second jaw."""
            def steel(P):
                q = (P - o) @ M
                x, y, z = q.T
                bar = cmax(np.abs(x) - wide * (1 + .25 * ramp(-20, z0 + 6, z)), np.maximum(z0 + .2 * r - z, z - (top[0] - .4 * top[1] if top else 9)), .3)
                groove = np.maximum(np.maximum(np.abs(x) - wide * .47, np.maximum(z0 + r + 3 - z, z + 14)), 1.05 - np.abs(y))
                body = smin(bar, jaw(q, z0, r, r * .39, 14), 2.0)
                if top:
                    body = smin(body, jaw(q, *top, top[1] * .39, 14, -1), 1.5)
                d = smax(cmax(body, np.abs(y) - 1.75 - .05 * r * ramp(z0 + r + 3, z0 + r - 4, z), .5), -groove, .2)
                ring = np.sqrt(x ** 2 + (z - 12.5) ** 2)
                return d if top else np.minimum(d, cmax(np.maximum(ring - 5.0, 2.3 - ring), np.abs(y) - 1.6, .4))

            def bands(P):
                q = (P - o) @ M
                spots = [(-12.5, wide + .8), (z0 + r + 4.5, wide + 1.2)] + ([(top[0] - top[1] - 2.5, wide + .8)] if top else [])
                return np.min([cmax(box(np.stack([q[:, 0], q[:, 1]], -1), arr(w, 2.4), .4), np.abs(q[:, 2] - z) - 1.1, .25) for z, w in spots], 0)
            hi, lo = (top[0] + top[1] if top else 18), z0 - r
            reach = np.abs(M) @ arr(r + 3, 4, (hi - lo) / 2 + 2)
            self.cast(steel, o + up * (hi + lo) / 2, reach, .30, self.plate, 'Tool', scars(.6, 44), name=name)
            self.cast(bands, o + up * (hi + lo) / 2, reach, .26, self.trim, 'Tool', name=name + ' bands')
        tool('short spanner', low * .66, 6.8, 1.5, None)
        tool('spanner', low + 11, 11.0, 2.0, None)
        tool('twin spanner', low + 13, 13.0, 2.5, (25., 8.2))
        tool('great spanner', low + 17, 13.5, 3.0, (33., 10.5))
        c = o + up * (low + 17)

        def gear(P):
            """A crown of teeth around the lower jaw, open where the jaw is."""
            x, y, z = ((P - c) @ M).T
            r, a = np.hypot(x, z), np.arctan2(x, z)
            teeth = r - 14.6 - 3.2 * ramp(-.25, .35, np.cos(a * 12))
            seat = cmax(np.abs(np.abs(y) - 1.8) - .8, np.abs(r - 5.6) - 1.2, .3)
            return np.minimum(np.maximum(cmax(np.abs(y) - 2.4, np.maximum(teeth, 12.0 - r), .4), 5.4 - np.abs(x * np.cos(.244) + z * np.sin(.244)) - 20 * ramp(-4, 0, z)), seat)
        self.cast(gear, c, np.abs(M) @ arr(19, 5, 19) + 1, .26, self.trim, 'Tool', name='great gear')
        self.crystal(c, flat, 5.2, 6.0, 6.0, 'great core', 'Tool')

        def wrap(P):
            q = (P - o) @ M
            t = ((q[:, 2] / 1.8 + np.arctan2(q[:, 0], q[:, 1]) / (2 * np.pi)) % 1.) - .5
            r = np.sqrt((q[:, 0] * .9) ** 2 + (q[:, 1] * 1.02) ** 2)
            return cmax(r - 1.95 - .16 * np.cos(t * np.pi), np.abs(q[:, 2]) - 7, .2)
        self.cast(wrap, o, (5, 5, 10), .22, WRAP, 'Tool', name='grip')

    def lit(self):
        """One charge in the hand, then three, then a bundle, and at last a bomb with a handle."""
        o = self.s.grip[FAR]
        up = norm(arr(.10, -.12, 1))
        self.held(FAR, 'Carry', up * 20)
        M = axes(up, (0, 1, 0))

        def sticks(name, spots, r):
            def paper(P):
                q = (P - o) @ M
                return np.min([cmax(length((q - c)[:, :2]) - r, np.abs(q[:, 2] - .8 * (i % 3)) - 9.0, .3) for i, c in enumerate(spots)], 0)

            def cordage(P):
                q = (P - o) @ M
                d = np.min([length((q - c)[:, :2]) - r for c in spots], 0)
                return np.min([np.maximum(np.abs(d - .25) - .35, np.abs(q[:, 2] - z) - .8) for z in (6.4, -5.8)], 0)
            self.cast(paper, o, np.abs(M) @ arr(6, 6, 12) + 1, .24, CHARGE, 'Carry', banded(o, M, 9), name=name)
            self.cast(cordage, o, np.abs(M) @ arr(6, 6, 9) + 1, .22, HIDE if name == 'stick' else self.trim, 'Carry', name=name + ' cord')
        sticks('stick', [arr(0, 0, 0)], 2.3)
        sticks('bundle', [arr(1.6 * np.sin(a), 1.6 * np.cos(a), 0) for a in np.arange(3) * 2 * np.pi / 3 + .4], 1.7)
        c = o + M @ arr(0, 0, 10.8)

        def shell(P):
            q = (P - c) @ M
            return np.minimum(length(q) - 7.4, cmax(length(q[:, :2]) - 2.2, np.abs(q[:, 2] + 11.4) - 6.6, .4))

        def straps(P):
            q = (P - c) @ M
            x, y, z = np.abs(q).T
            d = length(q) - 7.6
            band = cmax(np.abs(d) - .55, np.minimum(np.minimum(x, y), z) - .95, .25)
            boss = np.min([ball(np.abs(q), p, 1.7) for p in ((7.6, 0, 0), (0, 7.6, 0))], 0)
            neck = cmax(length(q[:, :2]) - 2.4, np.abs(q[:, 2] - 7.8) - 1.1, .3)
            foot_ = cmax(length(q[:, :2]) - 2.9, np.abs(q[:, 2] + 18.0) - 1.0, .4)
            return np.min([band, boss, neck, foot_], 0)
        self.cast(shell, c - up * 5, np.abs(M) @ arr(9, 9, 15) + 1, .25, IRON, 'Carry', scars(.8, 12), name='bomb')
        self.cast(straps, c - up * 5, np.abs(M) @ arr(10, 10, 16) + 1, .22, self.trim, 'Carry', name='bomb straps')
        wick = [o + M @ arr(*p) for p in ((0, 0, 8.5), (.1, 0, 14), (.4, .2, 19.2), (2.4, .8, 21.4), (4.8, 1.2, 22.6))]
        self.cast(lambda P: cord(P, wick, (.5,) * 5, 0, 6), (wick[0] + wick[-1]) / 2, (7, 6, 10), .18, FUSE, 'Carry', twined, name='fuse')
        tip = wick[-1]
        self.m.bone('Spark', tip, tip + arr(0, 0, 5), 'Carry')
        rays = [norm(w) * l for w, l in (((.2, .1, 1), 3.4), ((1, .2, .5), 2.8), ((-.8, .3, .6), 2.4), ((.3, -1, .4), 2.4), ((.5, .9, .2), 2.5), ((.6, -.2, -.8), 1.8), ((-.7, -.6, -.1), 1.9))]
        self.cast(lambda P: np.min([rod(P - tip, (0, 0, 0), w, .95, .06) for w in rays], 0), tip, (4.5, 4.5, 4.5), .18, SPARK, 'Spark', name='spark')

    def belongings(self):
        self.pouch('pouch', (-14.6, 8.6, 102.0), (-.70, .71, 0), (4.0, 4.3, 2.5))
        self.pouch('tin', (15.8, 6.4, 102.3), (.86, .5, 0), (3.4, 3.6, 2.2), self.plate, FAR)


def banded(o, M, long=4.):
    """Paper around powder, with a dark label."""
    def tint(q, n, col, m):
        z = np.abs((q - o) @ M[:, 2])
        label = ramp(.30, .26, z / long) * .55
        end = ramp(.86, .95, z / long) * .45
        return col * (1 - end)[:, None] * (1 - label[:, None]) + pigment(0xe0c48a) * label[:, None]
    return tint


def twined(q, n, col, m):
    return col * (1 + .22 * np.sin((q @ arr(3.1, 2.3, 5.2)) * 1.6))[:, None]
