"""The Vanguard: the wall of the company.

Everything about this soldier says that they will not move. They stand between a
planted shield and a grounded hammer. The armor is folded into two planes with a keel
between them, on the helm, the breast, the knees and the shield, as it is in the class's
crest. A recruit has mail, an iron cap and a round shield. Copper plate comes next, then
the winged helm, the cape and the tower shield, and at last the great wings in gold.
"""
import numpy as np

from fabrics import Fabric, Finish
from .weaves import cut

from .anatomy import FAR, NEAR, SIDE, Fist, joint, profile, round_limb
from .figure import Stuff, fbm
from .helm import Helm
from .soldier import GRIP, HIDE, WRAP, Soldier, scars, tone, weave
from .forge import (R, arr, axes, ball, blend, border, cmax, cord, egg, length, nearest, norm, outline, plate, ramp, rim, rod, smax,
                    smin)

MAIL = Stuff(0x4b4d58, 0x64656e, finish=Finish('Mail'), sky=.5, deep=0x12131f)
CLOTH = Stuff(0xa52a2b, 0x7c1c30, rough=.93, mottle=.14, scale=.045, deep=0x2c0a1e)
QUILT = Stuff(0x5b2a33, 0x43223a, rough=.93, mottle=.14, deep=0x1a0c1c)
WOOD = Stuff(0x6b4630, 0x4a2f2c, finish=Finish('Wood'), mottle=.25, scale=.15, deep=0x1a0f14)
FIELD = Stuff(0xbe2f30, 0x9c2436, rough=.55, mottle=.16, scale=.05, deep=0x3a0f22)


class Vanguard(Helm, Soldier):
    CLOTH, UNDER = CLOTH, QUILT
    GEM = Stuff(0xf0401c, 0xff8a4a, finish=Finish('Crystal'), glow=.60, mottle=.08, deep=0x4a0c10)
    FABRICS = cut(Fabric('MilledWool', wear=.18), 'jack', 'jack skirt', 'wool')
    # Shield inlays and plumes take personal dye without a textile surface.
    DYED_PAINT = ('plume', 'great plume', 'round shield field', 'heater field', 'tower field')
    OWN = {'jack': 1, 'jack skirt': 1, 'sleeve': 1, 'wool': .9, 'trousers': .6, 'tabard': 1, 'plume': 1, 'great plume': 1, 'cape': .9, 'great cape': .9,
           'round shield field': 1.1, 'heater field': 1.1, 'tower field': 1.1}
    WORN = {'skullcap': 'C', 'aventail': 'C', 'jack': 'C', 'heart': 'C', 'boot': 'C', 'sole': 'C', 'bracer': 'C', 'round': 'C', 'sledge': 'C',
            'helm': 'URE', 'wool': 'URE', 'gorget': 'URE', 'throat': 'URE', 'breast': 'URE', 'couter': 'URE', 'vambrace': 'URE', 'gauntlet': 'URE', 'greave': 'URE',
            'poleyn': 'URE', 'sabaton': 'URE', 'toecap': 'URE', 'pommel': 'URE', 'spaulder': 'U', 'heater': 'U', 'hammer': 'U',
            'wing': 'R', 'plume': 'R', 'disc': 'R', 'pauldron': 'R', 'maul': 'R', 'cape': 'R', 'brooch': 'R', 'tower crest': 'R',
            'faulds': 'URE', 'mail skirt': 'URE', 'tasset': 'RE', 'cuisse': 'RE', 'rerebrace': 'RE', 'tower': 'RE',
            'great': 'E', 'crown': 'E', 'sunburst': 'E'}

    def wear(self):
        self.torso(), self.jack(), self.skirts(), self.collar()
        for side in (NEAR, FAR):
            self.leg(side), self.arm(side)
            self.pauldron(side, 'spaulder', .98, ((-40, 52, 1.0, 11.5), (44, 84, -.2, 11.0)), self.plate, guard=False, clear=.6)
            self.pauldron(side, 'pauldron', 1.12, ((-44, 66, 1.5, 13.2), (56, 98, .5, 12.8), (88, 133, -.5, 11.8)), self.plate, clear=.6)
            self.pauldron(side, 'great pauldron', 1.34, ((-46, 60, 1.6, 13.4), (50, 88, .7, 13.4), (78, 122, -.4, 12.4)), self.trim, guard=False, winged=True)
            self.disc(side)
        self.cap()
        self.helm(self.plate, scars(.8, 91))
        self.wings('great wing', ((40., 7, 4.6, -.6), (35., 21, 4.8, .4), (28., 37, 4.4, 1.4), (20.5, 55, 3.8, 2.3), (13.5, 76, 3.1, 3.0)))
        self.crown()
        self.plume('plume', 17, 1.), self.plume('great plume', 25, 1.5)
        self.shield()
        self.maul(), self.handle()
        self.cape(CLOTH, long=92., over=('breast', 'gorget'), tuck=False)
        self.cape(CLOTH, long=122., name='great cape', broad=21., spread=27., brooches=False, torn=0., over=('breast', 'gorget'), tuck=False)

    def torso(self):
        s, breast = self.s, self.breast
        lean = s.chest

        def bind(v):
            w = ramp(112, 124, v[:, 2])
            return {'Body': 1 - w, 'Chest': w}

        def hole(q):
            x = np.abs(q[:, 0])
            return 11.6 - length(np.stack([np.maximum(0, 15.5 - x), q[:, 1] + 1.5, (q[:, 2] - 149) * .86], -1))

        def shirt(P):
            q = lean(P)
            d = breast(q) + 2.2
            sleeve = np.minimum(rod(P, s.shoulder[NEAR], s.upper[NEAR].at(0, 0, 8), 8.1 * s.girth, 8.0 * s.girth), rod(P, s.shoulder[FAR], s.upper[FAR].at(0, 0, 8), 8.1 * s.girth, 8.0 * s.girth))
            d = smin(d, sleeve, 1.5)
            d = smin(d, rod(q, (0, -1.5, 152), (0, -.6, 163), 7.4, 6.6), 3)
            return np.maximum(smax(d, 104 - q[:, 2], .5) - .05 * np.sin(q[:, 2] * 4.) * np.sin((q[:, 0] + q[:, 1]) * 4.), q[:, 2] - 165)
        self.cast(shirt, (0, 0, 134), (32, 21, 34), .55, MAIL, bind, name='shirt')

        def upper(q):
            x, z = np.abs(q[:, 0]), q[:, 2]
            return np.maximum(np.maximum(z - 157, hole(q)), (120.5 - z))

        def lower(q):
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            top = np.where(y > -4, np.maximum(137.5 - 1.15 * x, 121.5), 126)
            return np.maximum((z - top) * .70, 108.5 - z)

        def steel(P):
            q = lean(P)
            d = breast(q)
            d1 = np.minimum(plate(d, upper(q), .15, 1.0), plate(d, lower(q), 1.05, 1.0, .25))
            # A shallow flute on either side of the keel catches a second light.
            x, z = np.abs(q[:, 0]), q[:, 2]
            along = np.clip((z - 125) / 19, 0, 1)
            flute = length(np.stack([x - 4.0 - 6.4 * along ** 1.3, (d - .85) * 1.1], -1)) - .50 * np.maximum(0, np.sin(np.pi * along)) ** .6
            fan = length(np.stack([x - 9.5 - 5.4 * along ** 1.3, (d - .85) * 1.1], -1)) - .44 * np.maximum(0, np.sin(np.pi * np.clip(along * 1.1, 0, 1))) ** .6
            return smax(d1, -np.maximum(np.minimum(flute, fan), -q[:, 1]), .25)
        self.cast(steel, (0, 0, 133), (26, 22, 27), .30, self.plate, bind, scars(), name='breast')

        def brass(P):
            q = lean(P)
            d = breast(q)
            x, z = np.abs(q[:, 0]), q[:, 2]
            a = border(d, lower(q), 1.0, 1.65, 1.6, .3)
            a = np.maximum(a, 116 - z)
            b = rim(d, hole(q), .35, .72)
            b = np.maximum(np.maximum(b, z - 153), 121 - z)
            keel = np.maximum(cmax(np.abs(d - 1.0) - .9, x - .75 - .25 * ramp(138, 150, z), .5), np.maximum(136 - z, z - 151))
            return np.minimum(np.minimum(a, b), np.maximum(keel, -q[:, 1]))
        self.cast(brass, (0, 0, 133), (26, 22, 27), .24, self.trim, bind, name='breast trim')

        def sunburst(P):
            """The crest of the class across an Elite's chest: a pair of wings that open from the stone."""
            q = lean(P)
            d, x, z = breast(q), np.abs(q[:, 0]), q[:, 2] - 133
            g = spread(x, z, d - 1.5, ((1.2, 4.0, 17.5, 14.5, 1.75), (1.6, -.6, 17.0, 7.6, 1.75), (2.2, -5.0, 14.5, 1.2, 1.6)), .6)
            return np.maximum(np.maximum(g, hole(q) + .8), -q[:, 1])
        self.cast(sunburst, (0, 8, 138), (22, 16, 18), .24, self.trim, bind, name='sunburst')

        self.girdle()
        self.pouch('pouch', (-15.5, 7.2, 102.5), (-.72, .69, 0))

    def jack(self):
        """What a recruit has over the mail: a red surcoat, and one iron plate on two straps."""
        s, breast = self.s, self.breast
        lean = s.chest

        def hole(q):
            return 10.6 - length(np.stack([np.maximum(0, 13.5 - np.abs(q[:, 0])), q[:, 1] + 1.5, (q[:, 2] - 149) * .86], -1))

        def cloth(P):
            q = lean(P)
            fold = .5 * np.sin(np.arctan2(q[:, 0], q[:, 1]) * 11 + .1 * q[:, 2]) * ramp(130, 110, q[:, 2])
            neck = 8.8 - length(np.stack([q[:, 0], q[:, 1] * .8, np.minimum(0, q[:, 2] - 154 + .4 * np.maximum(0, q[:, 1]))], -1))
            return plate(breast(q) + .4 - fold + 1.4 * ramp(117, 111, q[:, 2]), np.maximum(np.maximum(hole(q), neck), np.maximum(q[:, 2] - 160, 106 - q[:, 2])), .4, 1.1, .4)
        self.cast(cloth, (0, 0, 133), (27, 23, 29), .32, CLOTH, self.trunk_bones, weave, name='jack')
        o = 6.
        for _ in range(24):
            o += float(1.6 - breast(arr(0, o, 137)[None])[0]) * .8

        def iron(P):
            q = lean(P)
            r, d = np.hypot(q[:, 0], (q[:, 2] - 137) * .92), breast(q)
            dome = cmax(np.abs(d - 1.7 - .8 * ramp(8, 0, r)) - .55, r - 7.8, .3)
            return np.maximum(np.minimum(dome, np.maximum(np.sqrt((r - 7.2) ** 2 + (d - 1.9) ** 2) - .75, -9)), -q[:, 1])

        def straps(P):
            q = lean(P)
            x, z = np.abs(q[:, 0]), q[:, 2] - 137
            e = np.abs(x * .72 - np.abs(z) * .69) - 1.5
            return np.maximum(cmax(np.abs(breast(q) - 1.35) - .45, e, .25), np.maximum(np.abs(z) - 21, np.where(q[:, 1] > 0, 6 - np.hypot(x, z), -9)))
        self.cast(iron, lean.at(0, o - 2, 137), (11, 8, 11), .26, self.plate, 'Chest', scars(.9, 77), name='heart plate')
        self.cast(straps, (0, 0, 136), (26, 22, 23), .30, HIDE, self.trunk_bones, name='heart straps')
        self.skirt('jack skirt', CLOTH, -178, 178, 107, 68, flare=.17, pleats=7, deep=.9, lift=0., nu=130, sides=False)

    def collar(self):
        s, lean = self.s, self.s.chest

        def cone(q):
            """Off the shoulders and up around the neck."""
            x, y, z = np.abs(q[:, 0]), q[:, 1] + 1.0, q[:, 2]
            r = np.sqrt((x / 1.12) ** 2 + (y / np.where(y > 0, 1.05, .95)) ** 2)
            d = (r - profile(z, [(140, 19), (147, 15.4), (153, 11.8), (158, 9.8), (166, 9.9)])) * .80
            return smax(d, y * .85 + x * .52 - profile(z, [(138, 17.6), (147, 14.6), (154, 11.4), (160, 10.0), (168, 10.4)]) * .87, .8)

        def edges(q, k):
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            low = np.where(y > 0, 142.5 + 3.2 * k + .82 * np.minimum(x, 9) - .15 * np.maximum(x - 9, 0), 149.5 + 3 * k)
            high = 157.5 + 1.8 * k + .10 * x - .22 * np.maximum(0, y)
            return np.maximum((low - z) * .78, z - high)

        def steel(P):
            q = lean(P)
            d = cone(q)
            return np.minimum(plate(d, edges(q, 0), 1.7, .95), plate(d, edges(q, 1.25), 2.75, .95))

        def brass(P):
            q = lean(P)
            d = cone(q)
            return np.minimum(border(d, edges(q, 0), 1.7, 1.45, 1.25, .3), border(d, edges(q, 1.25), 2.7, 1.5, 1.1, .3))
        mid = lean.at(0, 0, 151)
        self.cast(steel, mid, (24, 22, 15), .30, self.plate, 'Chest', scars(.6, 9), name='gorget')
        self.cast(brass, mid, (24, 22, 15), .23, self.trim, 'Chest', name='gorget trim')
        self.diamond(lean.at(0, 17.9, 146.6), lean.frame @ arr(0, .93, .36), 3.7, 'Chest', 'throat')
        # Red wool between the collar and the helm keeps the steel off the neck.
        self.cowl(CLOTH)

    # Everything that hangs from the belt.
    @staticmethod
    def bell(q, z0, a, b, slope):
        z = q[:, 2]
        r = slope * (z0 - z)
        k = np.sqrt((q[:, 0] / (a + r)) ** 2 + ((q[:, 1] + .3) / (b + r)) ** 2)
        return (k - 1) * np.minimum(a + r, b + r) * .92

    def skirts(self):
        s, bell = self.s, self.bell

        def lames(P, which):
            q = s.hips(P)
            x = np.abs(q[:, 0])
            z = q[:, 2] + .30 * np.minimum(x, 9) - 2.2
            q = np.stack([q[:, 0], q[:, 1], z], -1)
            out = None
            for i in range(3):
                top = 107.2 - 4.4 * i
                d = bell(q, top, 13.9 + 1.55 * i, 12.0 + 1.25 * i, .46)
                edge = np.maximum(z - top, top - 6.3 - z)
                g = plate(d, edge, .3, .95, .2) if which == 0 else rim(d, top - 6.3 - z, .45, .55)
                out = g if out is None else np.minimum(out, g)
            return out
        near = s.hips.at(0, 0, 100)
        self.cast(lambda P: lames(P, 0), near, (24, 21, 12), .32, self.plate, 'Body', scars(.6, 5), name='faulds')
        self.cast(lambda P: lames(P, 1), near, (24, 21, 12), .28, self.trim, 'Body', name='faulds trim')

        def hem(P):
            q = s.hips(P)
            a = np.arctan2(q[:, 0], q[:, 1])
            fold = .7 * np.sin(a * 9) * ramp(98, 82, q[:, 2])
            d = bell(q, 98, 15.6, 13.4, .16) + fold
            jag = 87. + 1.1 * np.abs(((a * 7.) % 1.) - .5) * 2
            return cmax(np.abs(d) - .55, np.maximum(q[:, 2] - 99, jag - q[:, 2]), .2)

        def hang(v):
            w = ramp(97, 84, v[:, 2]) * .62
            x = ramp(-7, 7, v[:, 0])
            return {'Body': 1 - w, 'LegNear': w * (1 - x), 'LegFar': w * x}
        self.cast(hem, near + arr(0, 0, -10), (24, 21, 12), .42, MAIL, hang, name='mail skirt')

        for side, tag in SIDE.items():
            leg = s.thigh[side]
            # Two folded planes over the front of the thigh, turned a little outward.
            f = norm(leg.y * .90 + leg.x * .44)
            o = leg.at(0, 0, 0)
            down = norm(leg.z * 1. + f * .06)
            f = norm(f - down * (f @ down))
            across = np.cross(down, f)
            M = np.column_stack([across, down, f]).astype(R)
            shape = [(-7.6, -2.5), (7.6, -2.5), (8.6, 8), (6.6, 18), (0, 25.5), (-6.6, 18), (-8.6, 8)]

            def fold(P, M=M, o=o):
                q = (P - o) @ M
                return q, (q[:, 2] + .40 * np.abs(q[:, 0]) - 14.4 + .035 * np.maximum(q[:, 1] - 4, 0)) * .93

            def tasset(P):
                q, d = fold(P)
                e = outline(q[:, :2], shape)
                return np.minimum(plate(d, e, 0, .95, .25), np.maximum(cmax(np.abs(d - .45) - .4, np.abs(outline(q[:, :2], [(-4.2, 3), (4.2, 3), (3.6, 13), (0, 18.5), (-3.6, 13)])) - .32, .15), e))

            def edged(P):
                q, d = fold(P)
                e = outline(q[:, :2], shape)
                a = border(d, e, 0, 1.45, 1.35, .3)
                stud = np.maximum(nearest(np.stack([q[:, 0], q[:, 1], d * 1.2], -1), [(-5.9, 1.2, .7), (5.9, 1.2, .7), (0, 21.2, .7)], .72), -d)
                return np.minimum(a, stud)
            both = {'Body': .42, 'Leg' + tag: .58}
            mid = o + down * 11.5 + f * 12
            self.cast(tasset, mid, (15, 14, 17), .32, self.plate, both, scars(.6, 7 + side), name='tasset' + tag)
            self.cast(edged, mid, (15, 14, 17), .28, self.trim, both, name='tasset trim' + tag)

        self.tabard(CLOTH)

    def leg(self, side):
        s, tag = self.s, SIDE[side]
        T, S = s.thigh[side], s.shin[side]
        L, K, F = 'Leg' + tag, 'Leg' + tag + 'Shin', 'Leg' + tag + 'Foot'
        knee, ankle = s.knee[side], s.ankle[side]

        lo, hi = np.minimum(np.minimum(s.hip[side], knee), ankle) - 13, np.maximum(np.maximum(s.hip[side], knee), ankle) + 11
        self.hose(side, down=12)
        # The cloth stays under the mail and the lames around the hips.
        self.press(-1, lambda P: self.bell(s.hips(P), 98, 15.6, 13.4, .16), -1.3, lambda q: ramp(58, 86, q[:, 2]) ** 2)
        # And it ends inside the greave.
        bend = float(s.chest(knee[None])[0, 2])
        self.press(-1, lambda P: round_limb(S(P), [(0, 8.5), (5, 8.9), (13, 9.1), (22, 8.0)]), -1.6, lambda q: ramp(bend + 1, bend - 3, q[:, 2]))
        self.boot(side, HIDE, top=9, straps=(15, 26, 37))

        def cuisse_form(a):
            d = round_limb(a, [(0, 11.6), (10, 12.0), (22, 11.2), (36, 9.4), (50, 8.6)])
            return smax(d, a[:, 1] * .88 + np.abs(a[:, 0]) * .47 - profile(a[:, 2], [(0, 12.4), (10, 13.2), (24, 12.2), (38, 10.4), (50, 9.6)]) * .88, .7)

        def cuisse_edge(a):
            wrap = -(a[:, 1] + 3.5 + .32 * a[:, 0])
            return np.maximum(np.maximum(9 - a[:, 2], a[:, 2] - T.long + 5.2 - .28 * np.abs(a[:, 0])), wrap)
        self.m.cast(lambda P: plate(cuisse_form(T(P)), cuisse_edge(T(P)), .1, .95), lo, hi, .34 * self.fine, self.plate, L, scars(.5, 11 + side), name='cuisse' + tag)
        self.m.cast(lambda P: rim(cuisse_form(T(P)), cuisse_edge(T(P)), .3, .58), lo, hi, .30 * self.fine, self.trim, L, name='cuisse trim' + tag)

        def greave_form(b):
            d = round_limb(b, [(0, 8.5), (5, 8.9), (13, 9.1), (22, 8.0), (33, 6.3), (41, 6.2), (46, 6.8)])
            return smax(d, b[:, 1] * .87 + np.abs(b[:, 0]) * .50 - profile(b[:, 2], [(0, 10.0), (6, 10.0), (15, 9.4), (28, 8.2), (38, 7.5), (46, 8.4)]) * .87, .6)

        def greave_edge(b):
            return np.maximum(4.5 + .55 * np.abs(b[:, 0]) - b[:, 2], b[:, 2] - S.long + 1.2)

        def greave(P):
            b = S(P)
            d = greave_form(b)
            e = greave_edge(b)
            seam = np.abs(b[:, 1] + 1.0) - .16
            return smax(plate(d, e, .1, .95), -np.maximum(seam, .32 - d), .15)  # The seam is only a groove.

        def greave_trim(P):
            b = S(P)
            d = greave_form(b)
            band = border(d, np.maximum(greave_edge(b), S.long - 5.0 - b[:, 2]), .1, 1.7, 1.2, .25)
            keel = np.maximum(cmax(np.abs(d - .3) - .55, np.abs(b[:, 0]) - .55, .35), np.maximum(np.maximum(8 - b[:, 2], b[:, 2] - S.long + 5), -b[:, 1]))
            return np.minimum(np.minimum(rim(d, greave_edge(b), .3, .58), band), keel)
        self.m.cast(greave, lo, hi, .34 * self.fine, self.plate, K, scars(.5, 21 + side), name='greave' + tag)
        self.m.cast(greave_trim, lo, hi, .28 * self.fine, self.trim, K, name='greave trim' + tag)

        # The knee: a folded cop, a lame on either side of it and a fan toward the outside.
        front = norm(T.y + S.y * 1.0)
        down = norm(T.z + S.z)
        front = norm(front - down * (front @ down))
        M = np.column_stack([T.x if abs(T.x @ front) < .3 else np.cross(down, front), front, down]).astype(R)
        M[:, 0] = norm(np.cross(down, front)) * (1 if np.cross(down, front)[0] * side > 0 else -1)

        def cop(P):
            q = (P - knee) @ M / s.girth
            d = egg(q, (0, 1.4, 0), (9.6, 10.2, 9.4))
            x, z = np.abs(q[:, 0]), np.abs(q[:, 2])
            return q, smax(smax(d, q[:, 1] * .86 + x * .51 - 10.2, .4), q[:, 1] * .90 + z * .44 - 10.7, .4)

        def poleyn(P):
            q, d = cop(P)
            e = np.maximum(np.maximum(np.abs(q[:, 2]) - 5.6 + .25 * np.abs(q[:, 0]), -q[:, 1] - 1.5), -20)
            g = plate(d, e, .55, 1.0, .25)
            for k in (-1, 1):
                z = q[:, 2] * k
                g = np.minimum(g, plate(d, np.maximum(np.maximum(z - 8.4 + .25 * np.abs(q[:, 0]), 3.5 - z), -q[:, 1] - .5), -.2, .9))
            return np.minimum(g, plate(np.abs(q[:, 0] - 9.8 - .14 * q[:, 1]) - .0, outline(q[:, 1:], WING), 0, .9, .2))

        def poleyn_trim(P):
            q, d = cop(P)
            e = np.maximum(np.abs(q[:, 2]) - 5.6 + .25 * np.abs(q[:, 0]), -q[:, 1] - 1.5)
            w = np.sqrt((q[:, 0] - 9.8 - .14 * q[:, 1]) ** 2 + outline(q[:, 1:], WING) ** 2) - .5
            dia = np.abs(q[:, 0]) * 1.3 + np.abs(q[:, 2])
            boss = np.maximum((dia - 3.0) * .6, np.abs(d - 1.1) - .7)
            return np.minimum(np.minimum(rim(d, e, .8, .55), w), np.maximum(boss, -q[:, 1]))
        both = {L: .5, K: .5}
        self.cast(poleyn, knee, (14, 14, 13), .30, self.plate, both, scars(.7, 31 + side), name='poleyn' + tag)
        self.cast(poleyn_trim, knee, (14, 14, 13), .26, self.trim, both, name='poleyn trim' + tag)

        # A pointed iron shoe of overlapping lames.
        o, M2 = self.ground(side)
        t = s.toe[side]
        k = np.linalg.norm(M2[:, 1]) ** 2

        def shoe(q, grow=0.):
            y = q[:, 1]
            crest = profile(y, [(-8, 6.5), (-3, 11), (3, 10.5), (8, 7.4), (14, 5.2), (19, 3.9), (23, 1.9)]) + grow
            d = smax(self.shoe(q, grow), (q[:, 2] - .3 + .55 * np.abs(q[:, 0]) - crest) * .85, .5)
            return np.maximum(np.maximum(d, -8.3 - y), y - 23)

        def sabaton(P):
            q = (P - o) @ M2 / k
            y = q[:, 1]
            d = shoe(q)
            step = ((y + .22 * np.abs(q[:, 0]) - 3) / 3.7)
            lap = np.where((y > 2) & (y < 19.5), (step % 1.) * .55 - .1, 0)
            return cmax(d - lap * .8, .9 - q[:, 2], .2)

        def sole(P):
            q = (P - o) @ M2 / k
            return cmax(shoe(q, .45), np.maximum(q[:, 2] - 1.5, -q[:, 2]), .2)

        def toecap(P):
            q = (P - o) @ M2 / k
            d = shoe(q)
            a = np.maximum(np.abs(d - .3) - .45, np.maximum(16.4 - q[:, 1] - .22 * np.abs(q[:, 0]), .9 - q[:, 2]))
            b = np.sqrt((d - .2) ** 2 + (q[:, 1] - 2.2 + .22 * np.abs(q[:, 0])) ** 2) - .5
            return np.minimum(a, np.maximum(b, 1 - q[:, 2]))
        mid = o + t * 8.5 + arr(0, 0, 6)
        self.cast(sabaton, mid, (17, 19, 8), .32, self.plate, F, scars(.7, 41 + side), name='sabaton' + tag)
        self.cast(toecap, mid, (17, 19, 8), .28, self.trim, F, name='toecap' + tag)
        self.cast(sole, mid - arr(0, 0, 3), (17, 19, 5), .4, HIDE, F, name='sabaton sole' + tag)

    def arm(self, side):
        s, tag = self.s, SIDE[side]
        U, A = s.upper[side], s.fore[side]
        B, E, H = 'Bicep' + tag, 'Elbow' + tag, 'Hand' + tag
        elbow = s.elbow[side]
        lo = np.minimum(np.minimum(s.shoulder[side], elbow), s.grip[side]) - 13
        hi = np.maximum(np.maximum(s.shoulder[side], elbow), s.grip[side]) + 13

        def rere(a):
            return round_limb(a, [(8, 8.0), (18, 7.7), (30, 6.9)])

        def padding(P):
            """A quilted sleeve fills the plates. It shows at the armpit and inside the elbow."""
            u, a = U(P), A(P)
            d = blend(2.5, round_limb(u, [(4, 7.2), (12, 7.1), (20, 6.7), (30, 5.9)]), round_limb(a, [(0, 5.7), (6, 5.7), (9, 5.4)]))
            d = d - .22 * np.sin(np.where(a[:, 2] > 0, a[:, 2], u[:, 2] - U.long) * 1.5 + np.sin(np.arctan2(u[:, 1], u[:, 0])))
            return np.maximum(d, np.maximum(2 - u[:, 2], a[:, 2] - 8))
        self.m.cast(padding, lo, hi, .42 * self.fine, CLOTH, joint(U, B, E), weave, name='sleeve' + tag)

        def rere_edge(a):
            return np.maximum(12.5 - a[:, 2], a[:, 2] - U.long + 4.6)
        self.m.cast(lambda P: plate(rere(U(P)), rere_edge(U(P)), .1, .9), lo, hi, .32 * self.fine, self.plate, B, scars(.7, 51 + side), name='rerebrace' + tag)
        self.m.cast(lambda P: rim(rere(U(P)), np.maximum(rere_edge(U(P)), 0 * P[:, 0] + (U.long - 11 - U(P)[:, 2]) * 1.), .32, .58), lo, hi, .26 * self.fine, self.trim, B, name='rerebrace trim' + tag)

        # Elbow cop with a swept fan.
        out = norm(U.x * .75 - (A.z - U.z * (A.z @ U.z)) * .65)
        down = norm(U.z + A.z)
        out = norm(out - down * (out @ down))
        M = np.column_stack([np.cross(down, out), out, down]).astype(R)

        def cop(P):
            q = (P - elbow) @ M / s.girth
            d = egg(q, (0, .5, 0), (6.6, 7.0, 6.6))
            return q, smax(d, q[:, 1] * .86 + np.abs(q[:, 2]) * .51 - 7.0, .4)

        def couter(P):
            q, d = cop(P)
            e = np.maximum(np.abs(q[:, 2]) - 4.9, -q[:, 1] - 2.0)
            return plate(d, e, .35, .95, .25)

        def couter_trim(P):
            q, d = cop(P)
            e = np.maximum(np.abs(q[:, 2]) - 4.9, -q[:, 1] - 2.0)
            spike = np.maximum(np.abs(q[:, 0]) * .9 + np.abs(q[:, 2]) * .6 + (q[:, 1] - 11.6) * .45, 5.5 - q[:, 1])
            return np.minimum(rim(d, e, .55, .55), spike)
        both = {B: .5, E: .5}
        self.cast(couter, elbow, (12, 12, 12), .30, self.plate, both, scars(.7, 61 + side), name='couter' + tag)
        self.cast(couter_trim, elbow, (13, 13, 13), .26, self.trim, both, name='couter trim' + tag)

        def vam(a):
            d = round_limb(a, [(2, 6.1), (6, 6.4), (13, 5.7), (22, 4.7), (28, 4.7)])
            return smax(d, a[:, 0] * .88 + np.abs(a[:, 1]) * .47 - profile(a[:, 2], [(2, 6.8), (10, 6.6), (24, 5.2)]) * .88, .5)

        def vam_edge(a):
            return np.maximum(4.2 - a[:, 2], a[:, 2] - A.long + 3.6)

        def vambrace(P):
            a = A(P)
            return plate(vam(a), vam_edge(a), .1, .95)

        def vam_trim(P):
            a = A(P)
            d = vam(a)
            return np.minimum(np.maximum(rim(d, vam_edge(a), .35, .55), a[:, 2] - A.long + 9), cmax(np.abs(d - .1) - .85, np.abs(a[:, 2] - 12.2) - .9, .3))
        self.m.cast(vambrace, lo, hi, .32 * self.fine, self.plate, E, scars(.7, 71 + side), name='vambrace' + tag)
        self.m.cast(vam_trim, lo, hi, .26 * self.fine, self.trim, E, name='vambrace trim' + tag)
        self.bracer(side, HIDE)
        self.hand(side, H)

    def hand(self, side, bone):
        s, tag = self.s, SIDE[side]
        bar = self.haft()[1] if side == NEAR else arr(.05, -.10, 1)
        fist = Fist(s.grip[side], bar, s.grip[side] - s.wrist[side], arr(side, -.1, 0), 1.75, .96 if self.woman else 1.1)
        self.cast(lambda P: fist.glove(fist(P), fist(s.wrist[side][None])[0]) * fist.size, fist.at(0, -4, 1), (14, 15, 15), .24, GRIP, 'Hand' + tag, name='glove' + tag)
        A = s.fore[side]

        def cuff(P):
            a = A(P)
            d = round_limb(a, [(A.long - 11, 7.0), (A.long - 6, 5.5), (A.long - 1, 4.5), (A.long + 5, 4.5)])
            return d, np.maximum(A.long - 10.5 - .16 * a[:, 0] - a[:, 2], a[:, 2] - A.long - 1.5)

        def guard(P):
            q = fist(P)
            g = plate(*cuff(P), 0, .7)
            # The back of the hand, folded like the rest, and lames down every finger.
            d = egg(q, (1.6, -2.4, .1), (3.6, 5.6, 5.4))
            d = smax(d, q[:, 0] * .88 + np.abs(q[:, 2]) * .47 - 5.0, .3)
            g = np.minimum(g, plate(d, np.maximum(np.maximum(2.6 - q[:, 0], np.abs(q[:, 1] + 2.4) - 4.0), np.abs(q[:, 2]) - 4.3), .0, .6))
            for i in range(4):
                p, r = fist.finger(i)
                for (a, b), w in zip(zip(p[:-1], p[1:]), (1, .96, .9)):
                    a, b = arr(*a), arr(*b)
                    way = norm(b - a)
                    mid = (a + b) / 2
                    d2 = rod(q, a, b, r * w + .28, r * w + .22)
                    along = np.abs((q - mid) @ way) - np.linalg.norm(b - a) * .36
                    away = norm(np.array([mid[0], mid[1], 0]))
                    g = np.minimum(g, cmax(np.maximum(np.abs(d2) - .2, along), -((q - mid) @ away) + .25, .08))
            p, r = fist.thumb()
            for a, b, ra in ((p[1], p[2], 1.25), (p[2], p[3], 1.05)):
                a, b = arr(*a), arr(*b)
                way, mid = norm(b - a), (a + b) / 2
                away = norm(np.array([mid[0], mid[1], 0]) + arr(0, 0, 2.5))
                g = np.minimum(g, cmax(np.maximum(np.abs(rod(q, a, b, ra + .25)) - .2, np.abs((q - mid) @ way) - np.linalg.norm(b - a) * .38), -((q - mid) @ away) + .2, .08))
            return g

        def brass(P):
            q = fist(P)
            g = rim(*cuff(P), .1, .55)
            for i in range(4):
                a = fist.finger(i)[0][0]
                g = np.minimum(g, ball(q, (a[0] + 1.15, a[1] - .1, a[2]), .72))
            return g
        self.cast(guard, fist.at(0, -4, 3), (16, 18, 18), .21, self.plate, bone, name='gauntlet' + tag)
        self.cast(brass, fist.at(0, -4, 3), (16, 18, 18), .22, self.trim, bone, name='gauntlet trim' + tag)

    def disc(self, side):
        """A round plate that hangs over the gap under the arm."""
        s, tag = self.s, SIDE[side]
        small = .8 if self.woman else 1.
        c, f = s.chest.at(side * (17.8 if self.woman else 17.2), 9.4 if self.woman else 10.6, 143.5 if self.woman else 142.5), axes(s.chest.frame @ arr(side * .30, .94, .10))

        def flat(P):
            q = (P - c) @ f / small
            r = length(q[:, :2])
            return q, r, q[:, 2] + .035 * r * r

        def star(P):
            q, r, d = flat(P)
            a = np.arctan2(q[:, 0], q[:, 1])
            petal = np.maximum(np.abs(d - .45) - .45, r - 1.9 - 1.9 * np.abs(np.cos(a * 2)) ** 3)
            return np.minimum(np.sqrt((r - 5.7) ** 2 + d ** 2) - .72, petal)
        self.cast(lambda P: (lambda q, r, d: cmax(np.abs(d) - .42, r - 5.7, .1))(*flat(P)), c, (8, 5, 8), .26, self.plate, 'Chest', scars(.8, 95 + side), name='disc' + tag)
        self.cast(star, c, (8, 5, 8), .22, self.trim, 'Chest', name='disc trim' + tag)

    def cap(self):
        """A round iron cap with a band and a short guard for the nose, over a hood of mail."""
        G, local = self.G, self.local

        def dome(q):
            return egg(q, (0, -.8, .4), (12.6, 14.8, 16.6))

        def low(q):
            return 3.4 - .10 * q[:, 1] - q[:, 2]

        def iron(P):
            q = local(P)
            d = dome(q)
            nose = np.maximum(plate(d, np.maximum(np.abs(q[:, 0]) - 1.5 + .06 * (q[:, 2] - 3), -4.4 - q[:, 2]), .9, 1.0, .3), np.maximum(-q[:, 1], q[:, 2] - 6))
            return np.minimum(plate(d, low(q), .3, 1.0, .3), nose) * G

        def band(P):
            q = local(P)
            d, a = dome(q), np.arctan2(q[:, 0], q[:, 1])
            rivet = np.maximum(length(np.stack([(a / .42 - np.round(a / .42)) * 5.4, q[:, 2] - 4.9 + .10 * q[:, 1], d - 1.4], -1)) - .75, -9)
            ribs = np.maximum(np.minimum(np.abs(q[:, 0]), np.abs(q[:, 1] + 1)) - 1.0, np.abs(d - .8) - .7)
            return np.minimum(np.minimum(border(d, low(q), .5, 1.9, 2.6, .35), rivet), np.maximum(ribs, 5 - q[:, 2])) * G
        self.cast(iron, self.onhead(0, 0, 6), (17, 19, 16), .26, self.plate, 'Head', scars(1., 19), name='skullcap')
        self.cast(band, self.onhead(0, 0, 9), (17, 19, 12), .24, self.trim, 'Head', name='skullcap band')

        def hood(P):
            q = local(P)
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            r = np.sqrt((x / .98) ** 2 + ((y + 1.4) / 1.08) ** 2)
            d = (r - profile(z, [(-34, 21.5), (-27, 18.0), (-21, 13.2), (-15, 11.0), (-8, 11.2), (2, 11.9), (6, 11.6)])) * .86
            wide = profile(z, [(-17, 1.5), (-13, 5.4), (-7, 8.2), (0, 9.2), (6, 9.4)])
            hem = z + 31 - 1.6 * np.abs(np.sin(np.arctan2(x, y) * 8))
            return plate(d - .25 * np.sin(np.arctan2(q[:, 0], y) * 7 + 1) * ramp(-16, -26, z), np.maximum(np.where(y > 0, np.minimum(wide - x, z + 16.6), -9), np.maximum(-hem, z - 6)), 0, 1.0, .3) * G

        def bind(v):
            w = ramp(-9, -20, local(v)[:, 2])
            return {'Head': 1 - w, 'Chest': w}
        self.cast(hood, self.onhead(0, -1, -13), (24, 25, 22), .34, MAIL, bind, name='aventail')

    def crown(self):
        """The brow of an Elite's helm: rays of gold that stand up from it."""
        G, local = self.G, self.local
        rays = [(k * .42, 7.5 - 1.25 * abs(k)) for k in range(-3, 4)]

        def shape(P):
            q = local(P)
            d = egg(np.stack([np.abs(q[:, 0]), q[:, 1], q[:, 2]], -1), (0, -.6, .6), (11.9, 14.0, 17.2))
            a, z = np.arctan2(q[:, 0], q[:, 1]), q[:, 2] - 2.6 - .5 * np.abs(q[:, 0])
            e = np.min([np.maximum(np.abs(a - t) * 13 - 2.4 * np.clip(1 - z / long, 0, 1) ** .8, z - long) for t, long in rays], 0)
            out = d - 1.6 - .10 * np.maximum(0, z)
            return np.maximum(np.maximum(cmax(np.abs(out) - .7, e * .8, .3), -.8 - z), -q[:, 1]) * G
        self.cast(shape, self.onhead(0, 5, 9), (17, 14, 14), .22, self.trim, 'Head', name='crown')
        self.diamond(self.onhead(0, 14.2, 7.4), self.turn @ arr(0, .93, .36), 4.0, 'Head', 'crown jewel')

    # The crest of the class, forged.
    def plume(self, name, count, big):
        """Horsehair in a comb. It stands up at the brow and falls behind."""
        o, turn, G = self.o, self.turn, self.G
        rng = np.random.default_rng(7)
        locks = []
        for i in range(count):
            u = i / (count - 1)
            root = arr(rng.uniform(-.7, .7), 7.6 - 15.5 * u, 13.6 + 2.1 * np.sin(u * 2.6))
            long = (13.5 + 6 * np.sin(u * 3.0) + rng.uniform(-1, 1.5)) * big
            a = np.deg2rad(18 + 78 * u + rng.uniform(-5, 5))
            way = arr(rng.uniform(-.13, .13), -np.sin(a), np.cos(a))
            droop = arr(rng.uniform(-.8, .8), -3.4 - 2 * u, -2.6 - 3.2 * u) * big ** 2
            locks.append(([root, root + way * long * .42, root + way * long * .78 + droop * .5, root + way * long + droop * 1.5], list(np.array([1.25, 1.85, 1.25, .12]) * big ** .5)))

        def shape(P):
            q = (P - o) @ turn / G
            d = None
            for p, r in locks:
                c = cord(q, p, r, 0, 4)
                d = c if d is None else smin(d, c, .35)
            return d * G
        c = o + turn @ (arr(0, -8, 14) + arr(0, -2, 8) * big) * G

        def tint(q, n, col, m):
            p = (q - o) @ turn / G
            tip = ramp(8, 24 * big, length(p - arr(0, 0, 6)))
            hair = np.sin(p[:, 0] * 7 + p[:, 2] * 1.1 + m['blot'] * 9)
            return col * (.80 + .62 * tip + .10 * hair)[:, None] + (tip * .05)[:, None] * arr(1, .25, .1)
        self.cast(shape, c, np.array([8, 23, 21]) * big, .3, CLOTH, 'Head', tint, name=name)

    # What they carry.
    def maul(self):
        foot, up = self.haft()
        # The head stands on the ground, its faces toward the shoulders of the stance.
        way = norm(arr(-.80, .60, 0) - up * float(arr(-.80, .60, 0) @ up))
        M = np.column_stack([way, np.cross(up, way), up]).astype(R)
        self.m.bone('Maul', self.s.grip[NEAR], self.s.grip[NEAR] - up * 20, 'HandNear')
        self.m.bone('Impact', foot + up * 9.6, foot + up * 9.6 + arr(0, 8, 0), 'Maul')
        # Half the length, width and height of the head, how far its faces flare, and how far it reaches out.
        self.hammer('sledge', foot, M, (9.6, 4.6, 5.0), 0., 0., plain=True)
        self.hammer('hammer', foot, M, (13.0, 5.8, 6.4), .5, .5)
        self.hammer('maul', foot, M, (16.4, 6.4, 7.0), 1.6, 1.)
        self.hammer('great maul', foot, M, (20.5, 7.6, 9.0), 2.6, 4.5, great=True)

    def hammer(self, name, foot, M, half, flare, out, plain=False, great=False):
        (long, wide, high), up = half, M[:, 2]
        o = foot + up * (high + flare + 1.4)
        k = high / 7.

        def local(P):
            return (P - o) @ M - arr(out, 0, 0)

        def steel(P):
            q = local(P)
            x, y, z = np.abs(q[:, 0]), np.abs(q[:, 1]), np.abs(q[:, 2])
            core = cmax(cmax(y - wide, z - high, 1.8 * k), x - long * .6, .5)
            spread_ = flare + .13 * (x - long * .55)
            face_ = cmax(cmax(cmax(y - wide - spread_, z - high - spread_, 2.8 * k), x - long, 1.1), long * .55 - x, .5)
            nick = fbm(P * .35, 5) * .5 + fbm(P * .9, 8) * .2
            return np.minimum(core, face_) + (.7 if plain else .3) * np.clip(nick - .15, 0, 1)
        self.cast(steel, o + M[:, 0] * out, np.abs(M) @ arr(long, wide + flare, high + flare) + 4, .32, self.plate, 'Maul', scars(1., 101), name=name)

        def metal(P):
            q = local(P)
            x, y, z = np.abs(q[:, 0]), np.abs(q[:, 1]), q[:, 2]
            at = np.stack([length((q + arr(out, 0, 0))[:, :2]), z], -1)
            socket = np.maximum(at[:, 0] - profile(z, [(high - .5, 4.2), (high + 2.5, 3.1), (high + 10, 2.6)]), np.maximum(high - 1 - z, z - high - (5 if plain else 10)))
            if plain:
                return socket
            band = cmax(np.abs(x - long * .52) - 1.1 * k, np.maximum(y - wide - 1.6, np.abs(z) - high - 1.6), .5)
            band = np.maximum(band, cmax(y - wide - 1.3, np.abs(z) - high - 1.3, 2.8 * k))
            dia = x * .9 + np.abs(z)
            seat = np.maximum(np.maximum((dia - 5.6 * k) * .72, y - wide - .8), -(dia - 3.6 * k) * .72)
            g = np.min([band, seat, socket, np.sqrt((at[:, 0] - 2.8) ** 2 + (z - high - 10) ** 2) - .6], 0)
            if great:  # Ribs of gold run out to the faces, and wings stand on the head.
                rib = np.maximum(np.maximum(np.minimum(np.abs(np.abs(z) - 3.4) - .8, 9), y - wide - 1.2), np.maximum(x - long * .56, 9 * k - 2 - x))
                face_ = np.maximum(np.abs(x - long * .82) - 1.0, cmax(y - wide - flare - 1.7, np.abs(z) - high - flare - 1.7, 3.2 * k))
                wing = spread(x, z - high + 1.5, q[:, 1], ((3.0, 1.0, 17.5, 14.5, 2.6), (6.0, .5, 20.5, 7.5, 2.3)), .8)
                g = np.min([g, rib, face_, wing], 0)
            return g
        self.cast(metal, o + M[:, 0] * out + up * 4, np.abs(M) @ arr(long + 4, wide + flare + 2, high + 15) + 1, .28, self.trim, 'Maul', name=name + ' trim')
        if not plain:
            self.cast(lambda P: (lambda q: np.maximum((np.abs(q[:, 0]) * .9 + np.abs(q[:, 2]) - 3.9 * k) * .72, (np.abs(q[:, 1]) + .30 * (np.abs(q[:, 0]) + np.abs(q[:, 2])) - wide - 1.6 * k) * .9))(local(P)), o + M[:, 0] * out,
                      (12, 12, 9), .24, self.gem, 'Maul', name=name + ' stone')

    def handle(self):
        foot, up = self.haft()
        M = axes(up, (0, 1, 0))
        end = 104.
        self.cast(lambda P: cmax(length(((P - foot) @ M)[:, :2]) - 1.75, np.abs(((P - foot) @ M)[:, 2] - 56) - 46, .3), foot + up * 56, np.abs(up) * 46 + 4, .32,
                  WOOD, 'Maul', name='haft')

        def wrap(P):
            q = (P - foot) @ M
            a = np.arctan2(q[:, 0], q[:, 1]) / (2 * np.pi)
            turn = ((q[:, 2] / 2.3 + a) % 1.) - .5
            return cmax(length(q[:, :2]) - 2.02 - .26 * np.cos(turn * np.pi), np.maximum(80 - q[:, 2], q[:, 2] - end + 2), .2)
        self.cast(wrap, foot + up * 91, (5, 5, 14), .24, WRAP, 'Maul', name='wrap')

        def pommel(P):
            q = (P - foot) @ M
            r, z = length(q[:, :2]), q[:, 2]
            d = np.minimum(np.sqrt((r - 2.2) ** 2 + (z - 80) ** 2) - .6, np.sqrt((r - 2.2) ** 2 + (z - end + 2) ** 2) - .6)
            dia = np.maximum(np.abs(q[:, 0]), np.abs(q[:, 1])) + np.abs(z - end - 2.2) * .8
            return np.minimum(d, np.maximum((dia - 3.3) * .75, end - 2.2 - z))
        self.cast(pommel, foot + up * 93, (6, 6, 17), .24, self.trim, 'Maul', name='pommel')

    def shield(self):
        """A recruit has a round board, then comes a short pointed shield, and then the wall."""
        self.m.bone('Guard', self.s.grip[FAR], self.s.grip[FAR] + arr(0, 0, 12), 'HandFar')
        ring = [(26.5 * np.sin(a), 26.5 * np.cos(a)) for a in np.arange(40) * np.pi / 20]
        self.board('round shield', ring, -9., lambda x, y: .010 * (x * x + y * y) - 2.5)
        short = [(0, 31), (12, 28.5), (21.5, 30), (22.5, 20), (21.5, 2), (17.5, -15), (10, -28), (0, -37), (-10, -28), (-17.5, -15), (-21.5, 2), (-22.5, 20), (-21.5, 30), (-12, 28.5)]
        self.board('heater', short, -24., lambda x, y: .24 * x + .0055 * x * x + .0014 * (y - 2) ** 2 - 3.)
        tall = [(0, 52), (13, 46.5), (25.5, 48.5), (27.5, 38), (25.8, 6), (23.5, -20), (14, -41), (0, -54), (-14, -41), (-23.5, -20), (-25.8, 6), (-27.5, 38), (-25.5, 48.5), (-13, 46.5)]
        self.board('tower', tall, -43.5, lambda x, y: .27 * x + .0052 * x * x + .0012 * (y - 4) ** 2 - 4.)

    def board(self, name, SHAPE, drop, bend):
        face_ = norm(arr(.42, .90, .07))
        M = axes(face_)  # Side, up, forward.
        o = self.s.grip[FAR] + face_ * 7.0 + arr(3.0, 0, drop)
        plain, tower = name == 'round shield', name == 'tower'
        high = max(y for _, y in SHAPE)
        cy, cs = (0., 1.) if plain else (8., 1.) if tower else (4., .72)  # Where the crest sits, and its size.

        def local(P):
            q = (P - o) @ M
            x = np.abs(q[:, 0])
            return q, x, (q[:, 2] + bend(x, q[:, 1])) * .95

        def back(P):
            q, x, d = local(P)
            return cmax(np.abs(d + .5) - .8, outline(q[:, :2], SHAPE), .3)

        def fields(P):
            q, x, d = local(P)
            e = outline(q[:, :2], SHAPE)
            if plain:  # Boards side by side.
                return cmax(d - .7 + .5 * ramp(.35, .1, np.abs((q[:, 0] / 8.8 + .5) % 1. - .5) * 8.8), np.maximum(e + 1.5, -d - 1.), .4)
            gap = np.abs(q[:, 1] - cy + .55 * x) * .87 - 1.1
            # Four painted panels, slightly pillowed, around a cross of steel.
            inner = np.maximum(e + 3.4, np.maximum(1.5 - x, -gap))
            return cmax(d - .95 - .03 * np.minimum(-inner, 6), np.maximum(inner, -d - 1.), .45)

        def edge(P):
            q, x, d = local(P)
            e = outline(q[:, :2], SHAPE)
            r = border(d, e, .2, 2.4 if plain else 2.8, 2.2 if plain else 3.2, .55, .4)
            if plain:  # An iron boss over the hand.
                far = length(q[:, :2])
                boss = np.minimum(cmax(np.abs(d - 4.4 * np.sqrt(np.clip(1 - (far / 7.4) ** 2, 0, 1))) - .8, far - 7.4, .3), cmax(np.abs(d - .9) - .6, far - 9.8, .3))
                return np.minimum(r, boss)
            bar = np.maximum(cmax(np.abs(d - .6) - .9, np.minimum(x - 1.35, np.abs(q[:, 1] - cy + .55 * x) * .87 - 1.0), .35), e + 1)
            return np.minimum(r, bar)

        def studs(P):
            q, x, d = local(P)
            v = np.asarray(SHAPE, float)
            pts = [(*(p * .955 + (.0, .3)), 1.35) for i in range(len(v)) for p in (v[i], (v[i] + v[i - 1]) / 2)]
            return np.maximum(nearest(np.stack([q[:, 0], q[:, 1], d], -1), pts, .9), -d)

        def crest(P, wings, over=0.):
            """The crest of the class in the middle: a winged diamond."""
            q, x, d = local(P)
            y = q[:, 1] - cy
            dia = x * 1.35 + np.abs(y)
            seat = cmax(np.abs(d - 1.9) - 1.3, np.maximum(dia - 11.5 * cs, 7.4 * cs - dia) * .62, .4)
            return np.minimum(seat, spread(x, y, d - 1.75 - over, wings, .95)) if wings else seat

        def stone(P):
            q, x, d = local(P)
            dia = x * 1.35 + np.abs(q[:, 1] - cy)
            return np.maximum(np.maximum((dia - 8.2 * cs) * .6, d + .34 * dia - 5.0 * cs), -d)
        span = np.abs(np.asarray(SHAPE)).max(0)
        half = np.abs(M) @ np.array([span[0] + 1.5, span[1] + 1.5, 9]) + 1
        mid = o + face_ * -1

        def worn(q, n, col, m):
            p, x, d = local(q)
            col = tone(col, 1.12 - .30 * ramp(high * .6, -high, p[:, 1]))
            if not plain:  # Somebody paints it again after every trip.
                return col, dict(rough=.62)
            chip = ramp(.16, .30, m['fine'] * .45 + m['blot'] * .10 + .30 * ramp(-8, -3.4, outline(p[:, :2], SHAPE)) - .02)
            line = np.abs(p[:, 0] * .55 + p[:, 1] * .83 - 12 - 2 * m['blot']) < .35
            line |= np.abs(p[:, 0] * .75 - p[:, 1] * .66 + 21) < .30
            cut = np.maximum(chip * .85, (line & (np.abs(p[:, 0]) < 22) & (m['blot'] > -.15)) * .75)[:, None]
            return col * (1 - cut) + WOOD.base * cut, dict(rough=.62 - .1 * cut[:, 0])
        self.cast(back, mid, half, .5, WOOD if plain else HIDE, 'Guard', name=name + ' back')
        self.cast(fields, mid, half, .38, FIELD, 'Guard', worn, name=name + ' field')
        self.cast(edge, mid, half, .34, self.trim, 'Guard', scars(.5, 111), name=name + ' rim')
        if not plain:
            self.cast(studs, mid, half, .30, self.plate, 'Guard', name=name + ' studs')
            self.cast(stone, o + M @ arr(0, cy, 4), (9, 9, 11), .3, self.gem, 'Guard', name=name + ' stone')
        if name == 'heater':
            self.cast(lambda P: crest(P, ()), mid, half, .30, self.trim, 'Guard', name=name + ' crest')
        if tower:
            self.cast(lambda P: crest(P, ((5.0, -1.5, 19.5, 25, 3.6), (7.4, -6.5, 22.0, 12.5, 3.2), (7.0, -12.5, 20.0, 0., 2.7))), mid, half, .30, self.trim, 'Guard', name='tower crest')
            # An Elite's wings are larger than the shield.
            wide = ((5.5, -1.0, 25.5, 58, 4.8), (9.5, -4.5, 35.0, 45, 4.8), (12.5, -9.0, 39.0, 30, 4.4), (14.0, -14.0, 38.0, 15, 3.8))
            self.cast(lambda P: crest(P, wide, .5), mid + M @ arr(0, 8, 0), np.abs(M) @ arr(40, 66, 14) + 1, .32, self.trim, 'Guard', name='great crest')

        # Straps for the arm that has to carry it.
        def strap(P):
            q, x, d = local(P)
            loop = np.abs(length(np.stack([q[:, 0] * .55, d + 2], -1)) - 5.2) - .4
            return cmax(np.maximum(loop, d + .9), np.minimum(np.abs(q[:, 1] + drop), np.abs(q[:, 1] + drop + (12 if plain else 21.5))) - 1.9, .2)
        self.cast(strap, mid, half, .45, HIDE, 'Guard', name=name + ' straps')


def spread(x, y, d, feathers, thick):
    """Flat feathers side by side: each one is where it starts, where it ends and how broad it is."""
    out = None
    for a, b, c, w, broad in feathers:
        long = np.hypot(c - a, w - b)
        way = arr(c - a, w - b) / long
        u, v = (x - a) * way[0] + (y - b) * way[1], (y - b) * way[0] - (x - a) * way[1]
        f = np.maximum(np.abs(v) - broad * np.interp(u / long, [0, .25, .55, .8, 1], [.55, .95, 1, .72, 0]).astype(R), np.maximum(-u, u - long))
        barbs = .13 * np.abs(np.sin((u - 1.4 * np.abs(v)) * 1.15)) * ramp(.4, 1.2, np.abs(v)) * ramp(0, -.8, f)
        g = np.maximum(f * .85, np.abs(d + .16 * np.abs(v) + barbs) - thick)
        out = g if out is None else np.minimum(out, g)
    return out


WING = [(-9.0, -7.5), (-3.0, -5.6), (4.0, -3.4), (6.0, 0), (4.0, 3.4), (-3.0, 5.4), (-8.0, 5.4), (-5.4, 0)]
