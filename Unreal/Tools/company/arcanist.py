"""The Arcanist: a scholar of the places below, who came to read the walls.

The hood, the kerchief and the tall stone on the brow are the class's crest. The robe is
heavy, layered and full of writing. The staff carries a stone that nobody has fastened,
and a splinter of the same stone turns above the open hand. A recruit has a dull pebble in
a root and nothing on the hood. Prongs of copper and a short cape come next, then horns of
silver and a collar, and at last a crown of splinters that nothing holds up.
"""
import numpy as np

from fabrics import Fabric, Finish
from .weaves import cut

from .anatomy import FAR, NEAR, SIDE
from .figure import Stuff
from .soldier import HIDE, WRAP, Soldier, runes
from .forge import R, arr, axes, box, cmax, cord, length, norm, ramp, rod, smin

VIOLET = Stuff(0x6d49ac, 0x4b3b96, rough=.90, mottle=.13, scale=.045, deep=0x170f36)
NIGHT = Stuff(0x37306e, 0x2a3a72, rough=.92, mottle=.13, scale=.05, deep=0x0c0b22)
LILAC = Stuff(0x8668bf, 0x6459b0, rough=.90, mottle=.12, scale=.05, deep=0x1d1440)
SILK = Stuff(0x6fd0dc, 0x4ea4cc, rough=.6, metal=.1, mottle=.08, deep=0x123048)
ASH = Stuff(0x5b4a52, 0x3f3648, finish=Finish('Wood'), mottle=.22, scale=.12, deep=0x120c18)
STAR = Stuff(0x8fdcee, 0xd4f4fa, finish=Finish('Rune'), glow=.5, mottle=.05, deep=0x1a3a55)
RIBS = [((.5 + k / 14, .18), (.5 + k / 14, .90), .6) for k in (-5, -3, -1, 1, 3, 5)]  # Lines of light on a collar.
PAGES = Stuff(0xd8c79c, 0xb79e74, rough=.95, mottle=.14, scale=.1, deep=0x33241c)


class Arcanist(Soldier):
    CLOTH, UNDER = NIGHT, NIGHT
    GEM = Stuff(0x2fb9d6, 0x7fe9f6, finish=Finish('Crystal'), glow=.38, mottle=.05, deep=0x0d3a55)
    EYES = 0x4fc4dc
    FOOT = (-45, 29, 0)
    FABRICS = {
        **cut(Fabric('MilledWool'), 'belt', 'tunic', 'robe', 'gown', 'under', 'peplum', 'bell',
              'shoulder', 'great shoulder'),
        **cut(Fabric('Satin'), 'ribbon', 'collar', 'high collar'),
        **cut(Fabric('Braid'), 'under hem', 'gown hem', 'peplum hem', 'tabard hem'),
    }
    OWN = {'gown': 1, 'robe': 1, 'bell': 1, 'bare shirt': 1, 'cloak': .7, 'great cloak': .7}
    MOVES = dict(wrist_near=(-41, 14.5, 131), grip_near=(-43, 22.5, 135), wrist_far=(38.5, 15.5, 121.5), grip_far=(39.5, 24.5, 123))
    BEARD = 5.
    WORN = {'bare': 'C', 'lappet': 'C', 'chip': 'C', 'root': 'C', 'scroll': 'C', 'sleeve': 'URE', 'mantle': 'URE', 'throat': 'URE', 'book': 'URE', 'peplum': 'URE', 'crest': 'URE',
            'prong': 'U', 'claw': 'U', 'splinter': 'U', 'horn': 'R', 'collar': 'R', 'shoulder': 'R', 'crescent': 'R', 'cloak': 'R', 'moon': 'R', 'shard': 'R',
            'crown': 'E', 'high collar': 'E', 'great': 'E'}

    def wear(self):
        self.shoulders(VIOLET)
        self.hem = SILK  # The robe is sewn with silk. What lies over it is edged with metal.
        self.robe()
        self.hem = self.trim
        for side in (NEAR, FAR):
            self.sleeve(side, caped=False), self.sleeve(side)
            self.bell(side, VIOLET)
            self.boot(side, HIDE, top=20)
        self.hand(NEAR)
        self.hand(FAR, 'open')
        self.mantle(VIOLET, low=((0, 128), (8, 137), (16, 138), (26, 132)), back=130, lift=2.2, fold=1.2)
        self.mask(VIOLET)
        self.hood(VIOLET)
        self.lappets(VIOLET)
        self.diamond(self.rest(0, 141, 4.4, self.yoke), self.s.chest.frame @ arr(0, .95, .30), 3.8, 'Chest', 'throat')
        self.brow(), self.horns(), self.crown()
        self.collar('collar', 19., 7.), self.collar('high collar', 36., 15.)
        self.crescents('shoulder', 'crescent', 1.0), self.crescents('great shoulder', 'great crescent', 1.32)
        behind = float(self.trunk.around(np.pi, 146)) - 15.5
        self.cape(NIGHT, 96., 'cloak', brooches=False, broad=15., spread=14., out=behind, over=('gown', 'peplum'))
        self.stars(self.cape(NIGHT, 126., 'great cloak', brooches=False, torn=0., broad=17., spread=27., out=behind, over=('gown', 'peplum')))
        self.staff()
        self.splinters()
        self.scroll()
        self.book()

    def robe(self):
        self.vest(VIOLET, open_=((96, .5), (108, 1.2), (122, 3.6), (134, 5.5), (150, 8), (156, 9)), name='robe', panels=True)
        self.vest(NIGHT, lift=.1, thick=.9, open_=((90, -5), (156, -5)), name='tunic', band=.6)
        self.girdle(NIGHT, stitch=0x6fd0dc)
        # Three layers, each longer than the one above it.
        self.skirt('under', NIGHT, -182, 182, 106, 16, flare=.155, pleats=8, deep=1.6, lift=-.6, nu=150, nv=64, seed=2., sides=False)
        for k, (a0, a1, hem) in enumerate(((20, 106, 25), (97, 178, 22), (182, 263, 22), (254, 340, 25))):
            self.skirt(f'gown{k}', VIOLET, a0, a1, 107, hem, flare=.19, pleats=6, deep=1.6, lift=.4 + 1.2 * (k in (0, 3)), swing=2, seed=k * 2.1)
        for k, (a0, a1) in enumerate(((34, 112), (248, 326))):
            self.skirt(f'peplum{k}', LILAC, a0, a1, 108, 78, flare=.26, pleats=7, deep=1.0, lift=3.0, point=9, nu=44, nv=36, seed=k * 3.)
        self.tabard(NIGHT, width=13.5, hem=32, grow=4, flare=.17, signs=runes(2.0, 6, 5, .10, .86))

    def brow(self):
        """The stone in the crest, in a seat of metal where the hood is folded."""
        at, up = self.onhead(*self.onhood(0, 14.2, 2.4)[0]), self.turn @ arr(0, -.34, 1)
        self.crystal(at, up, 2.7, 13.0, 7.0, 'crest stone', 'Head')
        self.crystal(self.onhead(*self.onhood(0, 12.6, 1.4)[0]), up, 1.7, 3.4, 3.4, 'chip', 'Head')
        f = axes(norm(up), (0, 1, 0))

        def seat(P):
            q = (P - at) @ f
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            # A thin lozenge behind the stone and a claw from each side.
            e = x / 4.6 + np.where(z > 0, z / 14.5, -z / 9.8) - 1
            back = cmax(np.abs(y + 1.1) - .55, e * 3.6, .25)
            ring = np.maximum(np.abs(e * 3.4 + .55) - .55, np.abs(y + .3) - 1.0)
            claw = rod(np.stack([x, y, z], -1), (3.1, -.8, -.4), (1.7, 2.3, .2), .75, .4)
            return np.minimum(np.minimum(back, ring), claw)
        self.cast(seat, at + self.turn @ arr(0, 0, 1), (8, 9, 17), .2, self.trim, 'Head', name='crest seat')
        for k in (-2, -1, 1, 2):
            o, slope = self.onhood(k * 3.7, 13.4 - 1.5 * abs(k), 1.5)
            self.feather(f'prong{k}', self.onhead(*o) - self.turn @ arr(0, 0, 3.), self.turn @ arr(k * .28, -.34, .92), self.turn @ slope, 19. - 4.5 * abs(k), 1.9, self.trim, 'Head', bend=1., thick=.9, cut=0.)

    def horns(self):
        """They grow from the temples of the hood, out and up."""
        line = [(8.0, 1.0, 8.5), (14.0, .8, 9.6), (20.0, -.4, 14.2), (22.6, -1.8, 22.6), (20.0, -2.6, 31.5)]

        def shape(P):
            q = self.local(P)
            p = np.stack([np.abs(q[:, 0]), q[:, 1], q[:, 2]], -1)
            along = np.hypot(p[:, 0] - 8, p[:, 2] - 8)
            ring = cmax(np.abs(p[:, 0] - 11.6 - .2 * (p[:, 2] - 9)) - 1.3, length(p[:, 1:] - arr(.8, 9.2)) - 4.0, .4)
            return np.minimum(cord(p, line, (3.4, 3.2, 2.7, 1.8, .2), 0, 6) + .22 * np.sin(along * 2.1) * ramp(24, 14, along), ring) * self.G
        self.cast(shape, self.onhead(0, 0, 20), (28, 8, 16), .24, self.trim, 'Head', name='horns')

    def crown(self):
        """Seven splinters float in a fan around the hood of an Elite, over an arc of gold."""
        for k in range(-3, 4):
            a = np.deg2rad(k * 27.)
            way = arr(np.sin(a), 0, np.cos(a))
            self.crystal(self.onhead(*(arr(0, -5.0, 4.5) + way * (27.5 - .6 * abs(k)))), self.turn @ way, 2.9 - .2 * abs(k), 12.5 - 2.0 * abs(k), 5.2, f'crown shard{k}', 'Head')

        def arc(P):
            q = self.local(P) - arr(0, -5.0, 4.5)
            x, y, z = q.T
            r, a = np.hypot(x, z), np.degrees(np.arctan2(x, z))
            near = np.abs(a - np.clip(np.round(a / 27.), -3, 3) * 27.) * r * np.pi / 180
            ring = cmax(np.abs(y) - .9, np.abs(r - 18.6) - np.interp(np.abs(a), [0, 96], [1.7, .35]).astype(R), .4)
            cup = cmax(np.abs(y) - .75, np.abs(r - 18.6 - .55 * near ** 1.2) - .85, .3)
            return np.maximum(np.minimum(ring, np.maximum(cup, near - 3.2)), (np.abs(a) - 96) * .3) * self.G
        self.cast(arc, self.onhead(0, -5, 10), (26, 4, 20), .24, self.trim, 'Head', name='crown')

    def collar(self, name, high, wide):
        """A fan behind each side of the hood. The point of the hood comes out between them."""
        for side in (NEAR, FAR):
            def surface(u, v, side=side):
                a = 62 + 92 * u
                rise = 4 + (high - 4) * np.exp(-((a - 112) / 38) ** 2)
                r = 14.8 + wide * v ** 1.3 * rise / high
                return np.stack([side * np.sin(np.deg2rad(a)) * r, np.cos(np.deg2rad(a)) * r - 2.0, 152 + rise * v], -1)
            self.hang(name + SIDE[side], surface, VIOLET, 'Chest', self.s.chest, nu=44, nv=36, thick=1.0, signs=RIBS if high > 20 else ())

    def crescents(self, name, horn, big):
        """Cloth over the shoulder under a moon of metal that points away from the head."""
        for side in (NEAR, FAR):
            self.pauldron(side, name, big, ((-24, 48, 2.6, 11.0), (40, 76, 1.6, 11.4), (68, 108, .6, 10.6)), VIOLET, guard=False, chest=.60)
            o, M, k = *self.onshoulder(side), big * (.75 if self.woman else 1.)
            line = [(-4.0, 0, 13.6), (5.0, 0, 16.0), (13.0, 0, 18.4), (19.0, 0, 24.5), (19.6, 0, 33.0)]

            def moon(P, o=o, M=M):
                q = (P - o) @ M / k
                blade = cord(q * arr(1, .42, 1), line, (.3, 1.7, 2.3, 1.7, .1), 0, 6)
                spur = cord(q * arr(1, .5, 1), [(9.0, 0, 13.5), (18.0, 0, 13.2), (25.0, 0, 18.5)], (1.6, 1.4, .1), 0, 5)
                return np.minimum(blade, spur) * k
            self.cast(moon, o + M @ arr(11, 0, 22) * k, arr(20, 11, 17) * k, .26, self.trim, {'Chest': .60, 'Bicep' + SIDE[side]: .40}, name=horn + SIDE[side])
            if big > 1.2:
                self.crystal(o + M @ arr(13.5, 0, 31.0) * k, M @ arr(.15, 0, 1), 2.6, 6.4, 5.4, horn + ' stone' + SIDE[side], {'Chest': .60, 'Bicep' + SIDE[side]: .40})

    def stars(self, grid, count=34):
        """The sky over the ruins, as it was when they were built: stars with four points, sewn on the
        cloak that was cast last."""
        bind, half = next(p[4] for p in self.m.parts if p[0] == 'great cloak'), grid.shape[0] * grid.shape[1]

        def on(i, j):
            a, b = np.clip(i, 0, 108).astype(int), np.clip(j, 0, 118).astype(int)
            s, t = (i - a)[:, None], (j - b)[:, None]
            return (grid[a, b] * (1 - s) + grid[a + 1, b] * s) * (1 - t) + (grid[a, b + 1] * (1 - s) + grid[a + 1, b + 1] * s) * t
        v, faces, near = [], [], []
        for k in range(count):
            i, j, r = 7 + 95 * ((k * .618 + .1) % 1), 24 + 84 * (k + .5) / count, (1.5, 3.1, 2.2)[k % 3]
            c, east, south = on(np.array([i, i + 1, i]), np.array([j, j, j + 1]))
            east, south = east - c, south - c
            out = norm(np.cross(south, east))
            a = np.arange(8) * np.pi / 4
            long = r * np.where(np.arange(8) % 2, .27, np.where(np.arange(8) % 4, .72, 1.))
            ring = on(i + np.sin(a) * long / np.linalg.norm(east), j + np.cos(a) * long / np.linalg.norm(south))
            faces += [(9 * k, 9 * k + 1 + m, 9 * k + 1 + (m + 1) % 8) for m in range(8)]
            v += [c + out * .55, *(ring + out * .25)]
            near += [half + int(round(i)) * grid.shape[1] + int(round(j))] * 9
        self.m.fixed['great stars'] = 1e9
        self.m.add(np.array(v, R), faces, STAR, {b: w[near] for b, w in bind.items()}, name='great stars')

    def staff(self):
        foot, up = self.haft()
        o = self.s.grip[NEAR]
        M = axes(up, (0, 1, 0))
        self.held(NEAR, 'Tool', up * 20)
        self.m.bone('Staff', (0, 0, 0), (0, 0, 6), 'Company')
        top = 74.
        low = -float((o - foot) @ up)
        self.m.bone('Impact', o + up * (top + 9), o + up * (top + 15), 'Tool')

        def local(P):
            return (P - o) @ M
        mid, long = (low + top) / 2, top - low

        def wood(P):
            q = local(P)
            z = q[:, 2]
            a = np.arctan2(q[:, 0], q[:, 1])
            # A root that grew around itself.
            twist = .30 * np.cos(2 * a - z * .13) * ramp(8, 22, np.abs(z)) + .10 * np.sin(5 * a + z * .3)
            bend = arr(.5) * np.sin(z * .045 + 1) * ramp(8, 30, np.abs(z))
            r = np.sqrt((q[:, 0] - bend) ** 2 + (q[:, 1] - .4 * bend) ** 2)
            return np.maximum(r - 1.55 - .25 * ramp(20, top, z) - twist, np.maximum(low + 5 - z, z - top)) * .85
        self.cast(wood, o + up * mid, np.abs(M) @ arr(4, 4, long / 2 + 1) + 1, .30, ASH, 'Tool', name='staff')

        def wrap(P):
            q = local(P)
            turn_ = ((q[:, 2] / 1.7 + np.arctan2(q[:, 0], q[:, 1]) / (2 * np.pi)) % 1.) - .5
            return cmax(length(q[:, :2]) - 1.75 - .16 * np.cos(turn_ * np.pi), np.abs(q[:, 2]) - 8, .2)
        self.cast(wrap, o, (5, 5, 11), .22, WRAP, 'Tool', name='staff grip')

        def rings(P):
            q = local(P)
            z, r = q[:, 2], length(q[:, :2])
            g = np.min([cmax(r - 2.8, np.abs(z - p) - .9, .4) for p in (12.5, -12.5, low + 26)], 0)
            return np.minimum(g, cmax(r - np.interp(z, [low, low + 8], [.7, 2.2]).astype(R), np.maximum(low - z, z - low - 8), .2))
        self.cast(rings, o + up * mid, np.abs(M) @ arr(5, 5, long / 2 + 2) + 1, .25, self.trim, 'Tool', name='staff rings')

        def head(name, stuff, strands, flat=1.25, socket=0., more=None):
            """Strands of (points, radii) rise from the top of the wood. They hold a stone and never touch it."""
            def shape(P):
                q = local(P)
                g = None
                for p, w in strands:
                    c = cord(q * arr(1, flat, 1), [(x, y, top + z) for x, y, z in p], w, 0, 5)
                    g = c if g is None else smin(g, c, .8)
                if socket:
                    g = np.minimum(g, cmax(length(q[:, :2]) - socket, np.abs(q[:, 2] - top + 11) - 3.4, .4))
                return np.minimum(g, more(q - arr(0, 0, at_))) if more else g
            self.cast(shape, o + up * (top + 10), np.abs(M) @ arr(25, 6, 28) + 1, .25, stuff, 'Tool', name=name)
        at_, both = top + 9.5, (-1, 1)
        head('root', ASH, [([(.4, 0, -6), (4.4, .5, 0), (6.0, .4, 7), (3.6, 0, 14.5)], (1.9, 1.7, 1.3, .3)), ([(0, 0, -6), (-3.4, -.4, 1), (-4.4, 0, 8.5)], (1.8, 1.3, .3)), ([(0, 0, -5), (.4, -3.0, 1), (1.0, -3.6, 6)], (1.6, 1.1, .3))], 1.)
        head('claw', self.trim, [([(k * 1.2, 0, -9), (k * 4.0, 0, -2), (k * 6.4, 0, 6), (k * 5.2, 0, 15.5)], (1.5, 1.6, 1.3, .2)) for k in both], socket=3.4)
        head('moon', self.trim, [([(k * 1.2, 0, -9), (k * 5.0, .3, -3), (k * 10.6, 0, 6), (k * 10.4, -.3, 18), (k * 4.4, 0, 27)], (1.6, 1.9, 1.8, 1.4, .25)) for k in both]
             + [([(k * 8.0, 0, 1), (k * 13.6, 0, 2.5), (k * 16.4, .2, 9.5)], (1.2, 1.0, .15)) for k in both], socket=3.7)

        def sun(q):
            """A moon that is open at the top, with rays around it."""
            x, y, z = q.T
            r, a = np.hypot(x, z), np.degrees(np.arctan2(np.abs(x), -z))
            hoop = cmax(np.abs(y) - 1.35, np.abs(r - 15.0 + .012 * a) - np.interp(a, [0, 152], [3.0, .2]).astype(R), .5)
            i = np.clip(np.round((a - 20) / 32), 0, 3)
            near = np.abs(a - 20 - 32 * i) * r * np.pi / 180
            ray = np.maximum(cmax(np.abs(y) - 1.0, near - 2.6 * np.clip(1 - (r - 16) / 8.5, 0, 1), .3), np.maximum(15 - r, r - 24.5))
            return np.minimum(np.maximum(hoop, (a - 152) * .25), ray)
        head('great moon', self.trim, [([(k * 1.2, 0, -10), (k * 2.2, 0, -7), (k * 3.0, 0, -4)], (1.8, 1.7, 1.2)) for k in both], socket=4.0, more=sun)
        at = o + up * at_
        self.m.bone('FloatNear', at, at + up * 8, 'Tool')
        for name, r, high, deep in (('root stone', 2.5, 4.4, 4.4), ('claw stone', 3.2, 7.4, 6.6), ('moon stone', 4.8, 13.0, 10.0), ('great stone', 6.0, 20.0, 11.5)):
            self.crystal(at, up, r, high, deep, name, 'FloatNear')
        for k in both:
            self.crystal(at + up * 17 + M @ arr(k * 8.0, 0, 0), up + M @ arr(k * .25, 0, 0), 1.7, 5.2, 4.0, f'great splinter{k}', 'FloatNear')

        # A strip of the robe, tied on for luck.
        side = norm(arr(-.72, .69, 0))

        def ribbon(u, v):
            p = o + up * (top - 15.5 - 27 * v)[:, None] + ((u - .5) * (3.4 + 1.6 * v))[:, None] * arr(.69, .72, 0)
            return p + side * (2.6 + 3.6 * v + 1.3 * np.sin(v * 8) + .5 * np.sin(u * 8 + v * 5))[:, None]
        self.hang('ribbon', ribbon, VIOLET, 'Tool', lean=False, nu=12, nv=44, thick=.35, piping=.5)

    def splinters(self):
        """What turns above the open hand."""
        at = self.s.grip[FAR] + arr(1.0, 3.0, 15.5)
        hand = self.held(FAR, 'Carry')
        self.m.bone('FloatFar', at, at + arr(0, 0, 8), hand)
        self.crystal(at, (.10, .05, 1), 2.0, 4.6, 4.2, 'splinter', 'FloatFar')
        self.crystal(at, (.10, .05, 1), 3.2, 7.8, 6.6, 'shard', 'FloatFar')
        self.crystal(at + arr(0, 0, 2), (.10, .05, 1), 4.2, 11.5, 8.0, 'great shard', 'FloatFar')
        for k, (x, y, z, r, lean) in enumerate(((6.4, 1.5, -1.5, 1.1, .5), (-4.6, 4.2, 2.6, .95, -.6), (-2.2, -5.2, -3.4, .85, .3))):
            self.crystal(at + arr(x, y, z), (lean, .2, 1), r, r * 2.7, r * 2.3, f'shard chip{k}', 'FloatFar')
        o, f = at + arr(0, 0, 1), axes(norm(arr(.42, .30, 1)))

        def orbit(P):
            """A ring of gold with a bead on it, tilted like the path of a star."""
            q = (P - o) @ f
            r = length(q[:, :2])
            return np.minimum(cmax(np.abs(r - 10.2) - .55, np.abs(q[:, 2]) - .8, .2), length(q - arr(7.2, 7.2, 0)) - 1.7)
        self.cast(orbit, o, (13, 13, 9), .22, self.trim, 'FloatFar', name='great orbit')

    def scroll(self):
        """All that a recruit has to read."""
        o, f = self.s.grip[FAR] + arr(.6, 1.0, 3.2), axes(norm(arr(1, -.30, .05)))

        def paper(P):
            q = (P - o) @ f
            r, a = length(q[:, :2]), np.arctan2(q[:, 0], q[:, 1])
            return cmax(np.abs(r - 1.75 - .10 * a) - .30, np.abs(q[:, 2]) - 9.5, .15)

        def core(P):
            q = (P - o) @ f
            r, z = length(q[:, :2]), np.abs(q[:, 2])
            return np.minimum(np.minimum(cmax(r - .6, z - 11.0, .2), cmax(r - 1.15, np.abs(z - 11.2) - .7, .3)), cmax(np.abs(r - 2.1) - .45, z - 1.1, .2))
        self.cast(paper, o, (12, 7, 5), .22, PAGES, 'Carry', name='scroll')
        self.cast(core, o, (14, 8, 5), .22, HIDE, 'Carry', name='scroll core')

    def book(self):
        """Too heavy to carry and too good to leave: it hangs on a chain at the shield side."""
        o, f = self.s.hips.at(21.5, 2.0, 88), axes(norm((1, .22, -.08)))
        half = arr(8.2, 10.6, 2.5)
        bind = {'Body': .55, 'LegFar': .45}

        def cover(P):
            q = (P - o) @ f
            boards = np.minimum(box(q - arr(0, 0, 2.15), half * arr(1, 1, .22), .3), box(q + arr(0, 0, 2.15), half * arr(1, 1, .22), .3))
            spine = cmax(np.sqrt((q[:, 0] + 6.9) ** 2 + (q[:, 2] * .82) ** 2) - 2.35, np.abs(q[:, 1]) - 10.6, .3)
            return np.minimum(boards, np.maximum(spine, q[:, 0] + 6.6))

        def pages(P):
            q = (P - o) @ f
            leaf = .10 * np.sin(q[:, 2] * 9)
            return box(q - arr(.1, 0, 0), half * arr(.90, .94, .74), .25) + leaf * ramp(5, 7, np.abs(q[:, 0]))

        def metal(P):
            q = (P - o) @ f
            x, y, z = np.abs(q[:, 0]), np.abs(q[:, 1]), np.abs(q[:, 2])
            corner = np.maximum(box(np.stack([x, y, z], -1), half * arr(1.05, 1.04, 1.12), .4), 14.6 - x - y)
            clasp = np.maximum(box(q - arr(8.2, 0, 0), arr(.6, 1.6, 2.9), .3), -9 - q[:, 0])
            ring = np.sqrt((length(q[:, :2]) - 4.7) ** 2 + (z - 2.75) ** 2) - .42
            return np.minimum(np.minimum(corner, clasp), ring)
        reach = np.abs(f) @ (half + 2)
        self.cast(cover, o, reach, .28, VIOLET, bind, name='book')
        self.cast(pages, o, reach, .28, PAGES, bind, name='book pages')
        self.cast(metal, o, reach, .24, self.trim, bind, name='book metal')
        self.crystal(o + f @ arr(0, 0, 2.7), f @ arr(0, 1, 0), 1.7, 3.2, 3.2, 'book stone', bind)
        a, b = self.s.hips.at(16.5, 3.5, 107), o + f @ arr(-2, 10.4, 0)
        way, long = norm(b - a), float(np.linalg.norm(b - a))
        G = axes(way, (0, 1, 0))

        def chain(P):
            q = (P - a) @ G
            t = q[:, 2] / 2.3
            k = np.floor(t)
            z = (t - k - .5) * 2.3
            even = (k % 2) == 0
            x, y = np.where(even, q[:, 0], q[:, 1]), np.where(even, q[:, 1], q[:, 0])
            link = np.sqrt((np.sqrt(x ** 2 + (np.maximum(0, np.abs(z) - .75)) ** 2) - .75) ** 2 + y ** 2) - .32
            return np.maximum(link, np.maximum(-q[:, 2], q[:, 2] - long))
        self.cast(chain, (a + b) / 2, np.abs(b - a) / 2 + 2.5, .2, self.trim, bind, name='book chain')
