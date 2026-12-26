"""The forearms and hands of Rowan and Aspen.

A hand lives in its own frame: x out of its back, y toward the thumb, z from the wrist to
the fingertips. That frame is mirrored between the two sides, so everything below is drawn
once. Fingers are chains of real phalanges. A pose only says how far each joint bends.
"""
import numpy as np

from ..anatomy import NEAR, SIDE, Limb, joint, profile
from ..figure import Stuff
from ..forge import R, arr, blend, cmax, cord, egg, length, norm, plate, ramp, rod, smax, smin, spline

SKIN = Stuff(0xd99a72, 0xdba474, rough=.62, mottle=.05, scale=.10, deep=0x4a1d1a)
FAIR = Stuff(0xefc0a2, 0xeab396, rough=.60, mottle=.03, scale=.10, deep=0x5c2624)

# Centimeters. A finger: the joint in its knuckle, three phalanges (the last one to the very
# tip) and the radius at each joint. `square` is how flat the sides of a finger are,
# `sinew` how much bone and tendon shows, `girth` the size of the hand's flesh and `fore` the
# thickness of the forearm at places down its length.
ROWAN = dict(
    fingers=(((.26, 3.41, 9.77), (4.83, 2.94, 2.57), (1.28, 1.18, 1.01, .76)),
             ((.53, 1.1, 10.24), (5.25, 3.26, 2.62), (1.31, 1.2, 1.03, .78)),
             ((.37, -1.21, 9.77), (4.94, 3.04, 2.57), (1.26, 1.13, .98, .73)),
             ((-.11, -3.36, 8.87), (3.99, 2.42, 2.31), (1.16, 1.02, .88, .66))),
    thumb=((-.89, 2.42, 1.99), (5.15, 3.78, 3.36), (1.63, 1.45, 1.34, 1.03)),
    palm=[(-3.15, 3.15, 2.26), (0, 3.2, 2.23), (1.68, 3.41, 2.18), (3.57, 3.99, 2.05), (6.3, 4.57, 1.73), (9.45, 4.67, 1.47)],
    square=.42, sinew=1., girth=1.05, wrist=(2.23, 3.15),
    fore=((-2, 1.), (3, 1.14), (9, 1.14), (13.5, 1.08), (24, 1.05)),
    veins=(((-1.58, 1.68), (-1.99, 3.57), (-1.42, 5.46), (-2.31, 7.98)), ((-1.42, 5.46), (-.11, 8.29)), ((2.62, 2.94), (2.31, 5.04), (2.1, 7.56))))
ASPEN = dict(
    fingers=(((.20, 2.55, 8.1), (4.35, 2.7, 2.2), (.95, .85, .75, .56)),
             ((.40, .85, 8.5), (4.8, 3.0, 2.3), (.97, .87, .76, .57)),
             ((.28, -.88, 8.1), (4.5, 2.8, 2.25), (.93, .82, .72, .54)),
             ((-.08, -2.5, 7.35), (3.6, 2.15, 2.0), (.85, .74, .65, .48))),
    thumb=((-.7, 1.8, 1.7), (4.3, 3.3, 2.8), (1.2, 1.06, .97, .70)),
    palm=[(-3, 2.18, 1.55), (0, 2.22, 1.53), (1.6, 2.42, 1.52), (3.4, 2.95, 1.5), (6, 3.4, 1.28), (8, 3.45, 1.08)],
    square=.22, sinew=.35, girth=.735, wrist=(1.53, 2.18),
    fore=((-2, .70), (3, .71), (9, .69), (13.5, .69), (24, .70)), veins=())

# Degrees for each finger from the index to the little one: how far it leans to the thumb,
# how its curl turns to the wrist, and the bend of its three joints.
POSES = dict(
    rest=((3, 5, 15, 25, 13), (0, 1, 21, 30, 16), (-2, -5, 27, 35, 19), (-6, -12, 31, 38, 21)),
    open=((7, 3, 14, 20, 11), (1, 0, 17, 23, 13), (-5, -3, 21, 26, 15), (-14, -8, 24, 29, 17)),
    flat=((-1.8, 0, 3, 7, 4), (0, 0, 5, 7, 4), (1.8, 0, 6, 9, 5), (4, -2, 8, 12, 6)))
# The thumb: which way its three bones point, and which way its nail looks.
THUMBS = dict(
    rest=((-.36, .50, .79), (-.40, .22, .89), (-.42, .02, .91), (.42, .90, .1)),
    open=((-.42, .72, .56), (-.38, .60, .70), (-.30, .46, .84), (.60, .72, .1)),
    flat=((-.22, .56, .80), (-.16, .30, .94), (-.10, .14, .98), (.62, .78, .1)))


def bend(z, d, degrees):
    """Turn two axes in their plane. Positive leads z away from d."""
    a = np.deg2rad(degrees)
    return z * np.cos(a) - d * np.sin(a), d * np.cos(a) + z * np.sin(a)


def slab(q, w, h, r):
    """A rounded bar along z, w to each side in y and h in x."""
    u = np.stack([np.abs(q[:, 0]) - h + r, np.abs(q[:, 1]) - w + r], -1)
    return length(np.maximum(u, 0)) + np.minimum(u.max(-1), 0) - r


def beside(a, b):
    """Two fingers that touch. A gap too narrow to cast closes to a crease."""
    return np.minimum(a, b) - .14 * ramp(.27, .19, a + b)


class Digit:
    """A finger or the thumb: joints, a frame for each bone (back, toward the thumb, along) and radii."""
    def __init__(self, at, ways, backs, longs, radii):
        self.joints, self.frames, self.longs, self.radii = [arr(*at)], [], longs, radii
        for way, back, long in zip(ways, backs, longs):
            z = norm(way)
            d = norm(np.asarray(back, R) - z * float(np.dot(back, z)))
            self.frames.append(np.column_stack([d, np.cross(z, d), z]).astype(R))
            self.joints.append(self.joints[-1] + z * long)

    def local(self, q, i):
        return (q - self.joints[i]) @ self.frames[i]


class Hand:
    BAR = arr(.05, -.10, 1)

    def __init__(self, m, s, side, pose='rest', bar=None, thick=1.75, turn=0., fine=1.):
        self.m, self.s, self.side, self.pose, self.fine = m, s, side, pose, fine
        self.kin, self.thick = ASPEN if s.woman else ROWAN, thick
        self.soft = 1 - self.kin['sinew']  # Under more flesh the knobs of the elbow stand out less.
        self.tag = SIDE[side]
        A, self.o = s.fore[side], s.wrist[side]
        aim = norm(s.grip[side] - s.wrist[side])
        if pose == 'grip':
            self.seize(self.BAR if bar is None else norm(bar), turn)
        elif pose == 'rest':
            # It hangs, so it drops at the wrist and its back turns a little to the front.
            self.point(A.z, 24 + turn, 12, 7)
        elif pose == 'open':
            self.point(aim, turn - 84, 0, 14)
        else:
            self.point(aim, turn, 0, 0)
        # The forearm ends where the hand begins, and it turns with the hand.
        self.arm = Limb(s.elbow[side], self.o, (0, .5, 1), side)
        d = self.frame[:, 0] @ self.arm.frame
        self.roll = float(np.arctan2(d[1], d[0]))
        self.digits = [self.curl(i) for i in range(4)]
        self.digits.append(self.oppose())

    # Where the hand is.
    def point(self, way, roll, drop, bow):
        """Along a direction, rolled from thumb-up toward palm-down, then dropped to the little finger and bowed to the palm."""
        A = self.s.fore[self.side]
        z = norm(way)
        t, d = bend(A.y, A.x, roll)
        d = norm(d - z * float(d @ z))
        t = norm(t - z * float(t @ z) - d * float(t @ d))
        z, t = bend(z, t, drop)
        z, d = bend(z, d, bow)
        self.frame = np.column_stack([d, t, z]).astype(R)

    def seize(self, bar, turn):
        """Close around a bar at the grip. The bar may lie slanted in the palm, as a staff does,
        and what the wrist cannot give is taken up by the forearm."""
        s, side = self.s, self.side
        A, G = s.fore[side], s.grip[side]
        # A bar has two ends, and an arm can bring the thumb to only one of them.
        if bar @ (A.y - .5 * A.x) < 0:
            bar = -bar
        middle = self.kin['palm'][4][2]
        self.sunk = middle + self.thick - .35
        deep = self.kin['fingers'][1][0][2] - .9
        v = s.wrist[side] - G
        lean = float(np.clip(v @ bar / deep, -.45, .45))
        flat = (1 - lean * lean) ** .5
        u = norm(v - bar * float(v @ bar))
        across = -side * np.cross(bar, u)
        reach = deep * flat
        ahead, out = -reach * u - self.sunk * across, self.sunk * u - reach * across
        ahead, out = bend(norm(ahead), norm(out), turn)
        self.frame = np.column_stack([out, bar * flat + ahead * lean, ahead * flat - bar * lean]).astype(R)
        self.bar = arr(0, flat, -lean)
        self.hold = arr(-self.sunk, 0, deep)
        # It may also close a little higher or lower on the bar.
        self.o = G - self.frame @ self.hold + bar * float(np.clip(v @ bar - deep * lean, -2.2, 2.2))

    def local(self, P):
        return (P - self.o) @ self.frame

    def facing(self, n):
        """Where a painted point looks. The finished mesh is turned to face -X, and so are its normals."""
        return np.stack([n[:, 1], -n[:, 0], n[:, 2]], -1) @ self.frame

    # Fingers.
    def curl(self, i):
        at, longs, radii = self.kin['fingers'][i]
        if self.pose == 'grip':
            return self.curl_on(i)
        lean, roll, *bends = POSES[self.pose][i]
        if self.side == NEAR and self.pose == 'rest':
            bends = [b * (.86 + .05 * i) for b in bends]  # No two hands hang alike.
        z, t = bend(arr(0, 0, 1), arr(0, 1, 0), -lean)
        d, _ = bend(arr(1, 0, 0), t, -roll)
        ways, backs = [], []
        for b in bends:
            z, d = bend(z, d, b)
            ways.append(z), backs.append(d)
        return Digit(at, ways, backs, longs, radii)

    def wrap(self, p, longs, reach, rows):
        """Each bone lies against the bar, so it follows a line that touches a circle of `reach`
        around it. `rows` is where along the bar each bone should end."""
        B, out = self.bar, arr(1, 0, 0)
        ahead = np.cross(out, B)
        ways, backs = [], []
        for long, near, row in zip(longs, reach, rows):
            off = p - self.hold
            high = float(off @ B)
            off = off - B * high
            rho = float(np.linalg.norm(off))
            u = off / rho
            on = u[0] * ahead - float(u @ ahead) * out
            near = min(1., near / rho)
            way = norm(on * near - u * np.sqrt(1 - near * near) + B * np.clip((row - high) / long, -.55, .55))
            ways.append(way)
            mid = off + way * long * .5
            backs.append(mid - B * float(mid @ B))
            p = p + way * long
        return ways, backs

    def curl_on(self, i):
        """A finger of the fist. They close side by side however the bar lies."""
        at, longs, radii = self.kin['fingers'][i]
        have = [float((self.knuckle(k) - self.hold) @ self.bar) for k in range(4)]
        wide = [f[2][1] * 1.96 for f in self.kin['fingers']]
        want = np.array([-sum(wide[:k]) - (wide[k] - wide[0]) / 2 for k in range(4)])
        want += np.mean(have) - want.mean()
        reach = [self.thick + (radii[j] + radii[j + 1]) * .5 - .08 for j in range(3)]
        rows = have[i] + (want[i] - have[i]) * arr(.7, 1, 1)
        return Digit(at, *self.wrap(arr(*at), longs, reach, rows), longs, radii)

    def oppose(self):
        at, longs, radii = self.kin['thumb']
        if self.pose != 'grip':
            *ways, nail = THUMBS[self.pose]
            return Digit(at, ways, [nail] * 3, longs, radii)
        # Around the bar from the other side. Its tip crosses the first finger, or lies beside
        # it if the bar is too thick for that. How far around each bone gets is a matter of its length.
        B, thick, r, tip, first = self.bar, self.thick, radii[1], radii[3], self.digits[0]
        index, under = float((first.joints[2] - self.hold) @ B), first.radii[2]
        spots = ((1.15 * r, 1.4 * r), (1.5 * r, .85 * r), (1.8 * under + .8 * tip, -.5 * r)) if thick < 2.3 else ((r, 1.5 * r), (r, 1.6 * r), (tip, under + 1.1 * tip))
        turns = np.deg2rad(np.arange(60, 260))[:, None]
        circle = np.cos(turns) * arr(1, 0, 0) - np.sin(turns) * np.cross(arr(1, 0, 0), B)
        p, ways, backs, start = arr(*at), [], [], 0
        for (far, high), long in zip(spots, longs):
            ring = self.hold + circle * (thick + far) + B * (index + high)
            best = start + int(np.argmin(np.abs(length(ring[start:] - p) - long)))
            way, start = norm(ring[best] - p), best
            mid = p + way * long * .5 - self.hold
            ways.append(way), backs.append(mid - B * float(mid @ B))
            p = p + way * long
        return Digit(at, ways, backs, longs, radii)

    def knuckle(self, i):
        return arr(*self.kin['fingers'][i][0])

    def finger(self, i):
        """Joints in space from the knuckle to the tip, and the radius at each."""
        g = self.digits[i]
        return [self.o + self.frame @ p for p in g.joints], g.radii

    def thumb(self):
        return self.finger(4)

    # Shapes, in the frame of the hand.
    def bone(self, q, g, i, gloved=False):
        """One phalanx: round at its joints, flat-sided and slimmer between them, with a pad toward the palm."""
        u, long, tip = g.local(q, i), g.longs[i], i == 2
        ra, rb = g.radii[i], g.radii[i + 1]
        end = long - (rb * .92 if tip else 0)
        s = np.clip(u[:, 2], 0, end)
        t = s / end
        waist = np.sin(np.pi * t) ** 2
        r = ra + (rb - ra) * t * t * (3 - 2 * t) - (0 if tip else .07 * ra) * waist
        flat = r * self.kin['square'] * (.35 + .65 * (np.maximum(waist, t > .5) if tip else waist)) * (1 - .55 * t * tip)
        w = np.stack([np.abs(u[:, 0] * (1.04 + .14 * t * tip)) - flat, np.abs(u[:, 1]) - flat], -1)
        e = np.abs(u[:, 2] - s)
        d = np.sqrt((np.maximum(w, 0) ** 2).sum(-1) + e * e) + np.minimum(w.max(-1), 0) * np.maximum(0, 1 - e / (r - flat)) - (r - flat)
        if tip:
            pad = egg(u, (-ra * .34, 0, long * .54), (ra * .72, ra * .84, long * .43))
        else:
            pad = egg(u, (-ra * .36, 0, long * .5), (ra * .74, ra * .84, long * .38))
        d = smin(d, pad, .3 * ra)
        if gloved:
            # A welt runs along both sides and over the tip. The leather wrinkles where it bends.
            d = d - .075 * np.exp(-((u[:, 0] + .1 * ra) / .12) ** 2)
            for off, r in ((u[:, 2], ra), (u[:, 2] - long, rb))[i == 0:2 - tip]:
                d = d - .055 * np.cos(off * 7.5 / r) * np.exp(-(off / (.75 * r)) ** 2)
        elif tip:
            edge = self.nail(u, g)
            top = ramp(.1, .4, u[:, 0] / ra)
            d = d - top * (.085 * ramp(.06, -.10, edge) * ramp(.36, .60, t) - .04 * np.exp(-((edge - .04) / .11) ** 2) * ramp(long, long - rb, u[:, 2])) * (rb / .8) ** .5
        return d

    @staticmethod
    def nail(u, g):
        """The distance to the edge of the nail, seen from above."""
        rb, long = g.radii[3], g.longs[2]
        wide, lo, hi = rb * .84, long * .38, long - rb * .20
        r = wide * .6
        e = np.stack([np.abs(u[:, 1]) - wide + r, np.abs(u[:, 2] - (lo + hi) / 2) - (hi - lo) / 2 + r], -1)
        return length(np.maximum(e, 0)) + np.minimum(e.max(-1), 0) - r

    def digit(self, q, i, gloved=False):
        """The root that belongs to the palm, and the whole digit."""
        g = self.digits[i]
        root, middle, tip = (self.bone(q, g, j, gloved) for j in range(3))
        k = g.radii[1] * .36
        return root, smin(smin(root, middle, k), tip, k)

    def block(self, q):
        """The hand without digits: a slab that is arched across and thins toward the knuckles."""
        K = np.array(self.kin['palm'])
        w, h = profile(q[:, 2], K[:, (0, 1)]), profile(q[:, 2], K[:, (0, 2)])
        g = self.kin['girth']
        p = q + np.stack([.030 / g * q[:, 1] ** 2 * ramp(0, 6, q[:, 2]) - .10, 0 * w, 0 * w], -1)
        d = slab(p, w, h, h * .86)
        far = profile(q[:, 1], [(f[0][1], f[0][2]) for f in self.kin['fingers'][::-1]])
        return smax(d, q[:, 2] - far - .2, 1.6 * g)

    def closed(self, i):
        """How far a knuckle is bent, from 0 to 1."""
        return float(np.clip(-self.digits[i].frames[0][0, 2] * 1.1, 0, 1))

    def knuckles(self, q, d, k=.7):
        for i in range(4):
            p, r = self.knuckle(i), self.digits[i].radii[0]
            up = self.closed(i)
            d = smin(d, egg(q, p + arr(.02 + .30 * up, 0, -.22 + .12 * up), (r * (.90 + .16 * up), r * .90, r * (1.35 - .25 * up))), k * r * (1 - .35 * up))
        return d

    def palm(self, q, gloved=False):
        """Everything between the wrist and the fingers."""
        c, g = self.kin, self.kin['girth']
        d = self.block(q)
        z = c['fingers'][1][0][2] / 9.75
        # The ball of the thumb, the heel of the hand and the cushions under the fingers.
        root, top, turn = self.digits[4].joints[0], self.digits[4].joints[1], self.digits[4].frames[0]
        ball = egg(q, root * .52 + top * .48 + arr(-.50, -.50, 0) * g, (1.55 * g, 1.75 * g, 3.1 * z), turn)
        heel = egg(q, (-1.10 * g, -2.25 * g, 3.8 * z), (1.75 * g, 1.75 * g, 3.8 * z))
        d = smin(d, heel, 1.3 * g)
        for i in range(3):
            a, b = self.knuckle(i), self.knuckle(i + 1)
            d = smin(d, egg(q, (a + b) / 2 + arr(-1.05 * g, 0, -.75 * z), (1.0 * g, 1.15 * g, 1.75 * z)), .8 * g)
        d = smin(d, ball, .6 * g)
        # The muscle that fills the fork of thumb and first finger.
        web = egg(q, self.knuckle(0) * arr(.2, .62, .62) + top * arr(0, .33, 0) + arr(.05, 0, .4), (1.15 * g, 1.25 * g, 2.7 * z))
        d = self.knuckles(q, smin(d, web, 1.1 * g), 1.0)
        return d - (self.darts(q) if gloved else self.relief(q))

    def relief(self, q):
        """Tendons that fan over the back to the knuckles, and the valleys between the bones."""
        g, x, y = self.kin['girth'], q[:, 1], q[:, 2]
        up = 0.
        rows = [self.knuckle(i) for i in range(4)]
        for i, p in enumerate(rows):
            t = y / p[2]
            line = p[1] * (.30 + .70 * t)
            up = up + (.09, .10, .09, .07)[i] * (1 + self.closed(i)) * np.exp(-((x - line) / (.30 * g ** .5)) ** 2) * ramp(.15, .55, t) * ramp(1.02, .86, t)
            if i < 3:
                o = (p + rows[i + 1]) / 2
                t = y / o[2]
                up = up - (.08 + .12 * self.closed(i)) * np.exp(-((x - o[1] * (.30 + .70 * t)) / (.42 * g ** .5)) ** 2) * ramp(.5, .9, t) * ramp(1.15, .98, t)
        return up * self.kin['sinew'] * ramp(.2, .9, q[:, 0] / g)

    def veins(self, q):
        """From 0 to 1 over the veins on the back of an older, harder hand. They are only painted:
        relief this fine turns into splinters when the hand is thinned."""
        out = np.zeros(len(q), R)
        for line in self.kin['veins']:
            out = np.maximum(out, np.exp(-(cord(q * arr(0, 1, 1), [(0, *p) for p in line], 0., n=3) / .17) ** 2))
        return out.astype(R) * ramp(1.6, 3.4, q[:, 2])

    def darts(self, q):
        """Three raised seams on the back of a glove, between the bones."""
        up = 0.
        for i in range(3):
            o = (self.knuckle(i) + self.knuckle(i + 1)) / 2
            t = q[:, 2] / o[2]
            up = up + .11 * np.exp(-((q[:, 1] - o[1] * (.45 + .55 * t)) / .14) ** 2) * ramp(.36, .42, t) * ramp(.98, .92, t)
        return up * ramp(.2, .9, q[:, 0] / self.kin['girth'])

    def flesh(self, q, gloved=False, lift=0.):
        """The whole hand from the wrist on."""
        d, whole = self.palm(q, gloved), None
        g = self.kin['girth']
        for i in range(5):
            root, full = self.digit(q, i, gloved)
            d = smin(d, root, (1.0 if i == 4 else .7) * g)
            whole = full if whole is None else beside(whole, full)
        # Skin spans the forks between the fingers.
        for i in range(3):
            a, b = self.digits[i], self.digits[i + 1]
            p, q_ = (x.joints[0] * .62 + x.joints[1] * .38 - x.frames[0][:, 0] * x.radii[0] * .25 for x in (a, b))
            d = smin(d, rod(q, p, q_, a.radii[0] * .5), .55 * g)
        d = smin(d, whole, .10)
        if self.pose == 'grip':
            off = q - self.hold
            off = off - (off @ self.bar)[:, None] * self.bar
            d = smax(d, self.thick - .04 - length(off) + lift, .12)
        return d

    # Forms, in space.
    def hand(self, P):
        q = self.local(P)
        return smax(self.flesh(q), -2 - q[:, 2], .8)

    def back(self, P):
        q = self.local(P)
        return smax(self.knuckles(q, self.block(q), 1.1), -2 - q[:, 2], .8)

    def around(self, P):
        """Places along the forearm: outward, toward the thumb and down its length, turned with the wrist."""
        a = self.arm(P)
        w = self.roll * ramp(3, self.arm.long * .94, a[:, 2])
        c, n = np.cos(w), np.sin(w)
        return np.stack([a[:, 0] * c + a[:, 1] * n, a[:, 1] * c - a[:, 0] * n, a[:, 2]], -1)

    def forearm(self, P):
        a = self.arm(P)
        return smax(self.fore(P), a[:, 2] - self.arm.long - 1, .8)

    def fore(self, P):
        a, c, L = self.around(P), self.kin, self.arm.long
        g, (h, w), f, z = c['girth'], c['wrist'], L / 26.6, a[:, 2]
        thick = profile(z, c['fore'])

        def strand(*keys):
            """A muscle: places across the arm, the distance down it, and a radius."""
            row = np.array(keys) * (1, 1, f, 1)
            row[0, [0, 1, 3]] *= 1 - .7 * self.soft
            row[:, 3] *= 1 - .20 * self.soft  # Her muscles lie under the skin instead of on it.
            row = spline(row, 8).astype(R)
            t = np.clip(z, row[0, 2], row[-1, 2])
            x, y, r = (np.interp(t, row[:, 2], row[:, k]).astype(R) * thick for k in (0, 1, 3))
            return length(np.stack([a[:, 0] - x, a[:, 1] - y, z - t], -1)) - r

        def tube(*keys):
            return profile(z, keys) * thick
        core = slab(a, tube((0, 3.5), (8 * f, 3.2), (17 * f, 2.7), (L - 2, w / g)), tube((0, 3.5), (8 * f, 3.0), (17 * f, 2.25), (L - 2, h / g)), tube((0, 3.2), (L, h / g * .86)))
        core = smax(core, -z, 2.)
        # Bellies below the elbow that turn into tendons halfway down. The outer ones start and end higher.
        outer = strand((2.9, .6, -1, 1.5), (3.1, .2, 4.5, 2.3), (2.6, -.3, 10, 1.9), (1.8, -.3, 16, 1.1), (1.4, 0, 21, .5))
        thumb = strand((1.9, 1.8, -2.5, 1.7), (2.0, 2.9, 3.5, 2.35), (1.2, 3.0, 9, 1.95), (.4, 2.5, 15, 1.1), (0, 2.1, 21, .6))
        inner = strand((-2.5, -.6, -.5, 1.6), (-2.7, .1, 6, 2.5), (-2.1, .2, 12, 2.0), (-1.4, .3, 18, 1.0), (-1.1, .4, 22, .5))
        under = strand((-1.0, -2.6, 0, 1.5), (-1.3, -3.0, 7.5, 2.0), (-1.0, -2.7, 13.5, 1.5), (-.6, -1.9, 21, .6))
        ulna = strand((.6, -3.3, -.5, 1.3), (1.0, -3.35, 7, .95), (1.05, -2.7, 16, .85), (.9, -1.9, 23, .75))
        k = (1.9 - .8 * c['sinew']) * g
        d = blend(k, core, inner, outer, under)
        d = smin(smin(d, thumb, .8 * k), ulna, .8 * k)
        # The end of the ulna, and two tendons inside the wrist.
        d = smin(d, egg(a, (h * .55, -w * .60, L - 2.0), (1.25 * g, 1.2 * g, 1.6 * g)), .8 * g)
        for y in (.12, .42) if c['sinew'] > .5 else ():  # Under more flesh they do not show.
            d = smin(d, rod(a, (-h * .80, w * y, L - 9), (-h * .90, w * y, L + .3), .28 * g, .34 * g), .45 * g)
        return smin(d, self.elbow(P), (1.6 + 2.5 * self.soft) * g)

    def elbow(self, P):
        """The joint itself and the end of the upper arm that goes into the sleeve."""
        E, A, g = self.s.elbow[self.side], self.arm, self.kin['fore'][0][1]
        far, k = 1 - .3 * self.soft, 1 + 1.5 * self.soft
        up = -self.s.upper[self.side].z
        behind = norm(-(up + A.z) - .15 * A.y)
        d = rod(P, E + up * 1.2 * self.soft, E + up * 7, 4.35 * g * (1 - .20 * self.soft), 4.45 * g * (1 - .06 * self.soft))
        d = smin(d, rod(P, E - A.x * 2.9 * g * far, E + A.x * 2.7 * g * far, 1.75 * g * far), 1.4 * g * k)
        point = E + behind * 3.15 * g * far + up * .6 * g
        return smin(d, rod(P, point, point + A.z * 2.5 * g, 1.25 * g * far, 1.1 * g * far), g * k)

    def skin(self, P):
        """Forearm and hand in one. Both have the same section at the wrist, so one turns into the other."""
        w = ramp(-2.2, 1.6, self.local(P)[:, 2])
        d, inner, outer = np.empty(len(P), R), w > 0, w < 1
        d[inner] = self.flesh(self.local(P[inner])) * w[inner]
        d[~inner] = 0
        d[outer] += self.fore(P[outer]) * (1 - w[outer])
        return d

    # Casting.
    def box(self, forearm=False):
        g = self.kin['girth']
        p = np.array([self.o] + [v for i in range(5) for v in self.finger(i)[0]])
        lo, hi = p.min(0) - 3.4 * g, p.max(0) + 3.4 * g
        if forearm:
            E = self.s.elbow[self.side]
            p = np.array([E, E - self.s.upper[self.side].z * 7])
            lo, hi = np.minimum(lo, p.min(0) - 6.5 * g), np.maximum(hi, p.max(0) + 6.5 * g)
        return lo, hi

    def turning(self, v):
        """How much of a point goes with the hand. The rest stays with the forearm."""
        return ramp(-4, 1.2, self.local(v)[:, 2])

    def cast(self, skin=None, forearm=True):
        """One unbroken surface from inside a rolled sleeve to the fingertips, or the hand
        alone, to go into a cuff. Two parts would come apart at the wrist once they are thinned."""
        skin = skin or (FAIR if self.s.woman else SKIN)
        shape, bind, tag = self.hand, 'Hand' + self.tag, self.tag
        if forearm:
            U = self.s.upper[self.side]

            def shape(P):
                return np.maximum(self.skin(P), U.long - 6.5 - U(P)[:, 2])

            def bind(v):
                hand, w = self.turning(v), joint(U, 'Bicep' + tag, 'Elbow' + tag)(v)
                return {'Bicep' + tag: w['Bicep' + tag], 'Elbow' + tag: w['Elbow' + tag] * (1 - hand), 'Hand' + tag: w['Elbow' + tag] * hand}
        self.m.cast(shape, *self.box(forearm), .20 * min(self.fine, 1.5), skin, bind, self.complexion, name='hand' + tag)

    def glove(self, stuff, cuff=None, lift=.25):
        """Leather over the same hand, drawn in at the wrist, with a stiff cuff that opens over the
        forearm. `cuff` is the lining that rolls over its edge."""
        E, H, tag, g = 'Elbow' + self.tag, 'Hand' + self.tag, self.tag, self.kin['girth']
        high = 9.5  # From the wrist to the edge of the cuff, on the back of the arm.

        def leather(P):
            q = self.local(P)
            a = np.arctan2(q[:, 1] / 1.4, q[:, 0])
            # The gathers are deepest under the strap and die out over the hand.
            pleat = np.sin(a * 13 + .8 * np.sin(a * 3)) * .10 * np.exp(-((q[:, 2] - .9) / 1.3) ** 2)
            d = self.flesh(q, True, lift) - lift - pleat
            return np.maximum(d, -2.5 - q[:, 2])

        def sleeve(P):
            """The cuff as a solid, how far above the wrist, and its edge."""
            a = self.around(P)
            z = self.arm.long - a[:, 2]
            d = slab(a, self.kin['wrist'][1] + .1, self.kin['wrist'][0] + .1, self.kin['wrist'][0] * .95)
            flare = lift + .35 + np.maximum(0, z) * .30 * g ** .5 + .012 * np.maximum(0, z) ** 2
            top = z - high - .25 * a[:, 0]
            return (d - flare) * .94, z, top

        def cone(P):
            d, z, top = sleeve(P)
            welt = .09 * np.exp(-((top + 1.1) / .16) ** 2) * (1 if cuff is None else 0)
            side = .10 * np.exp(-(self.around(P)[:, 0] / .15) ** 2)
            return plate(d - welt - side, np.maximum(top, -.4 - z), 0, .42, .12)

        def strap(P):
            d, z, _ = sleeve(P)
            return cmax(np.abs(d - .05) - .32, np.abs(z - .35) - .62, .15)

        def fleece(P):
            d, z, top = sleeve(P)
            tuft = .10 * np.sin(P[:, 0] * 3.1) * np.sin(P[:, 1] * 3.4) * np.sin(P[:, 2] * 2.9)
            inside = plate(d + .42, np.maximum(top, 3 - z), 0, .5, .2)
            roll = length(np.stack([d + .02, (top + .35) * .62], -1)) - .62
            return smin(inside, roll, .3) - tuft

        def bind(v):
            w = self.turning(v)
            return {E: 1 - w, H: w}
        lo, hi = self.box()
        self.m.cast(leather, lo, hi, .18 * min(self.fine, 1.5), stuff, H, self.wear, name='glove' + tag)
        mid, half = self.o - self.arm.z * high * .5, np.full(3, high * .5 + 7.5 * g)
        self.m.cast(lambda P: np.minimum(cone(P), strap(P)), mid - half, mid + half, .22 * self.fine, stuff, bind, name='cuff' + tag)
        if cuff is not None:
            self.m.cast(fleece, mid - half, mid + half, .25 * self.fine, cuff, bind, name='lining' + tag)

    def wear(self, q, n, col, m):
        """Leather gets light where it rubs and dark along its seams."""
        q, n = self.local(q), self.facing(n)
        rub, seam = np.zeros(len(q), R), 1.6 * self.darts(q) / .11
        for g in self.digits:
            for j in range(3):
                away = length(q - g.joints[j]) / g.radii[j]
                rub = np.maximum(rub, np.exp(-(away / 1.3) ** 2) * ramp(0, .8, n @ g.frames[j][:, 0]) * (1. if j else 1.2))
            u = g.local(q, 2)
            rub = np.maximum(rub, ramp(.6, 1., u[:, 2] / g.longs[2]) * ramp(g.radii[2] * 1.6, g.radii[2] * 1.2, length(u[:, :2])) * .8)
        grip = ramp(-.2, -.9, n[:, 0]) * ramp(1, 4, q[:, 2])
        return col * (1 + .42 * np.clip(rub, 0, 1) - .22 * grip - .25 * np.clip(seam, 0, 1))[:, None], dict(rough=np.clip(.72 - .12 * rub - .08 * grip, .3, 1))

    def complexion(self, q, n, col, m):
        """Sun on the outside, blood in the joints and tips, lines where skin folds. All of it
        works on the given color, so it fits every person."""
        tone = np.ones((len(q), 3), R)
        q, n = self.local(q), self.facing(n)

        def wash(w, *by):
            nonlocal tone
            tone = tone * (1 - np.clip(w, 0, 1)[:, None] * (1 - arr(*by)))
        wash(ramp(-1, 2, q[:, 2]) * ramp(.1, -.7, n[:, 0]) * .8, 1.10, 1.0, .98)
        if self.kin['veins']:
            # Rowan's hands have worked outdoors for years: sun and veins.
            wash(ramp(-.2, .7, n[:, 0]) * np.clip(m['fine'] * 1.4 + .25, 0, 1) * .45, .90, .80, .72)
            wash(self.veins(q) * ramp(.3, .9, n[:, 0]) * .5, .86, .92, 1.0)
        for g in self.digits:
            for j in range(3):
                p, r, Z = g.joints[j], g.radii[j], g.frames[j]
                away = length(q - p)
                fold = norm(Z[:, 2] + g.frames[max(0, j - 1)][:, 2])
                line = np.abs((q - p) @ fold)
                back = n @ norm(Z[:, 0] + g.frames[max(0, j - 1)][:, 0])
                wash(ramp(-.1, .8, back) * np.exp(-(away / (r * 1.45)) ** 2) * (1.0 if j else .75), 1.0, .68, .60)
                if j:
                    close = ramp(r * 1.9, r * 1.4, away)
                    wash(close * ramp(.3, .9, back) * np.exp(-(line / .16) ** 2) * .30, .62, .42, .40)
                    wash(close * ramp(-.2, -.8, back) * np.exp(-(line / .16) ** 2) * .55, .66, .44, .40)
            u, r = g.local(q, 2), g.radii[3]
            on = ramp(r * 1.8, r * 1.4, length(q - g.joints[2] - g.frames[2] @ arr(0, 0, 1) * np.clip(u[:, 2], 0, g.longs[2] - r)[:, None]))
            wash(on * ramp(.35, .95, u[:, 2] / g.longs[2]) * .8, 1.04, .74, .68)
            edge, over = self.nail(u, g), ramp(.15, .5, n @ g.frames[2][:, 0]) * on
            wash(over * np.exp(-((edge - .07) / .12) ** 2) * .5, .66, .46, .42)
            wash(over * ramp(.07, -.13, edge), 1.24, 1.36, 1.44)
        return np.clip(col * tone, 0, 1)
