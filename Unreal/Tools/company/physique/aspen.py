"""Aspen: tall and long in the leg, an hourglass with a high waist.

Her hips are as wide as her shoulders with the arms, and the waist is less than two thirds
of either. That ratio is what tells her from Rowan at any distance, so keep it.

Every mass is a loft, a stack of sections whose outer, inner, front and back half-widths
are drawn as curves, because that is where the character of a limb lives: no two of those
four outlines ever peak at the same height. Muscles that cross a joint are cords laid
over the lofts.
"""
from functools import cached_property

import numpy as np

from ..anatomy import Limb, joint
from ..figure import Stuff
from ..forge import R, arr, border, box, cmax, cord, egg, fibre, length, norm, plate, ramp, rim, rod, smax, smin, strap, turned
from .base import FAR, LEATHER, NEAR, SHIRT, SIDE, TROUSERS, Physique
from .cloth import Folds

HIDE = Stuff(0x5a3524, 0x3f2620, rough=.62, mottle=.18, scale=.09, deep=0x160b10)
BRASS = Stuff(0xc79a4e, 0xe3bf74, rough=.40, metal=.65, sky=.8, mottle=.12, deep=0x2a1712)
CORD = Stuff(0xd9c7a0, 0xb99f76, rough=.9, mottle=.10, deep=0x2a1c18)


class Loft:
    """A solid around the z axis. Rows are (z, +x, -x, +y, -y) half-widths, `power` above
    two squares the section. Returns a distance that holds on slopes as well."""
    STEP = .25

    def __init__(self, rows, power=2., soft=1.6):
        a = np.asarray(rows, np.float64)
        t = np.arange(a[0, 0], a[-1, 0] + self.STEP, self.STEP)
        w = np.exp(-.5 * (np.arange(-30, 31) * self.STEP / soft) ** 2)
        table = [np.convolve(np.pad(np.interp(t, a[:, 0], c), 30, mode='edge'), w / w.sum(), 'valid') for c in a[:, 1:].T]
        self.lo, self.power = a[0, 0], power
        self.table = np.stack(table, -1).astype(R)
        self.slope = np.gradient(self.table, self.STEP, axis=0).astype(R)

    def __call__(self, q):
        t = np.clip((q[:, 2] - self.lo) / self.STEP, 0, len(self.table) - 1.001).astype(R)
        i = t.astype(np.int32)
        f = (t - i)[:, None]
        r = self.table[i] * (1 - f) + self.table[i + 1] * f
        s = self.slope[i] * (1 - f) + self.slope[i + 1] * f
        x, y = q[:, 0], q[:, 1]
        rx, sx = np.where(x > 0, r[:, 0], r[:, 1]), np.where(x > 0, s[:, 0], s[:, 1])
        ry, sy = np.where(y > 0, r[:, 2], r[:, 3]), np.where(y > 0, s[:, 2], s[:, 3])
        u, v, p = np.abs(x) / rx, np.abs(y) / ry, self.power
        if p == 2:
            k = np.sqrt(u * u + v * v) + 1e-6
            gu, gv = u / k, v / k
        else:
            k = (u ** p + v ** p) ** R(1 / p) + 1e-6
            gu, gv = (u / k) ** (p - 1), (v / k) ** (p - 1)
        gx, gy, gz = gu / rx, gv / ry, gu * u * sx / rx + gv * v * sy / ry
        return (k - 1) / np.sqrt(gx * gx + gy * gy + gz * gz + 1e-8)


def both(q, soft=.35):
    """Fold left onto right. The crease in the middle stays a little round."""
    return np.column_stack([np.sqrt(q[:, 0] ** 2 + soft * soft), q[:, 1], q[:, 2]])


def bell(t, at, width):
    return np.exp(-((t - at) / width) ** 2)


def around(points, *pad):
    """The middle and half the size of a box that holds these points."""
    p = np.asarray(points, float)
    return (p.min(0) + p.max(0)) / 2, (p.max(0) - p.min(0)) / 2 + pad


def among(P, where, shape, other=1e3):
    """Work out a shape only for the points it can reach."""
    d = np.full(len(P), other, R)
    if where.any():
        d[where] = shape(P[where])
    return d


# Pelvis, waist and ribs up to the pit of the neck. The front leans one way below the
# ribs and the back the other, which is the S of a standing spine.
TRUNK = Loft([(84, 2.6, 2.6, 3.0, 3.6), (87, 9.0, 9.0, 6.2, 7.2), (90.5, 15.4, 15.4, 8.4, 9.8), (94, 17.7, 17.7, 9.6, 11.0), (99, 17.2, 17.2, 10.0, 10.6),
              (105, 15.0, 15.0, 10.0, 8.7), (111, 12.0, 12.0, 9.5, 7.0), (117, 10.4, 10.4, 9.0, 6.4), (123, 10.7, 10.7, 9.2, 7.0),
              (129, 11.9, 11.9, 9.9, 7.9), (136, 12.7, 12.7, 10.1, 8.6), (143, 11.6, 11.6, 9.7, 8.7), (148, 10.0, 10.0, 9.2, 8.3),
              (152, 7.4, 7.4, 7.6, 6.8), (156, 4.6, 4.6, 3.3, 5.8), (159, 3.7, 3.7, 2.0, 5.6)], 2.25)

THIGH = Loft([(-6, 6.6, 6.2, 5.8, 6.6), (0, 8.7, 8.2, 7.0, 8.5), (7, 9.1, 8.8, 7.6, 8.7), (14, 9.0, 8.4, 7.7, 8.1), (22, 8.2, 7.2, 7.2, 7.0),
              (30, 7.0, 5.9, 6.3, 5.8), (37, 5.2, 4.8, 5.1, 4.7), (42, 4.5, 4.8, 4.5, 4.4), (47, 4.4, 4.6, 4.3, 4.3), (52, 4.2, 4.4, 3.9, 4.3)], 2.15)

SHIN = Loft([(-5, 4.2, 4.4, 3.9, 4.3), (0, 4.5, 4.7, 4.3, 4.6), (5, 4.7, 4.6, 4.2, 5.0), (10, 5.2, 4.5, 4.1, 5.2), (14, 5.1, 4.8, 4.0, 5.5),
             (19, 4.7, 4.9, 3.9, 5.4), (25, 4.0, 4.2, 3.7, 4.6), (31, 3.4, 3.5, 3.4, 3.9), (37, 3.0, 3.1, 3.1, 3.4), (42, 3.0, 3.1, 3.1, 3.2),
             (48, 2.9, 2.9, 3.2, 2.8)], 2.15)

UPPER = Loft([(-6, 1.3, 3.2, 2.8, 2.8), (0, 2.5, 4.0, 3.7, 3.7), (6, 3.2, 4.0, 3.8, 3.8), (12, 3.4, 3.8, 3.7, 3.7), (18, 3.4, 3.5, 3.5, 3.5),
              (24, 3.1, 3.1, 3.2, 3.1), (29, 2.9, 2.9, 2.8, 2.8)])


def sunned(q, n, col, m):
    """Washed out on the shoulders and along the creases, dusty toward the hem."""
    pale = .16 * ramp(.1, .9, n[:, 2]) * ramp(120, 150, q[:, 2]) + .5 * np.clip(m['bend'], 0, .3)
    dust = .30 * ramp(97, 86, q[:, 2]) * np.clip(.6 + m['fine'] * 1.6, 0, 1)
    col = col * (1 + pale)[:, None]
    return col * (1 - dust)[:, None] + arr(.20, .15, .11) * dust[:, None]


def trodden(q, n, col, m):
    """Pale knees and mud above the boots."""
    knee = .22 * bell(q[:, 2], 54, 7) * ramp(.2, .9, -n[:, 0])
    mud = .45 * ramp(36, 20, q[:, 2]) * np.clip(.55 + m['blot'] * 1.8 + m['fine'], 0, 1)
    col = col * (1 + knee + .4 * np.clip(m['bend'], 0, .3))[:, None]
    return col * (1 - mud)[:, None] + arr(.13, .09, .065) * mud[:, None]


def scuffed(q, n, col, m):
    """Leather goes pale where it rubs and dark where it creases."""
    rub = np.clip(m['bend'] * 1.6 + .5 * m['fine'] * ramp(6, 1, q[:, 2]), 0, .35)
    return col * (1 + 1.1 * rub - .25 * np.clip(m['blot'], 0, 1))[:, None]


# How the shirt hangs: from the chest and the shoulder blades to the belt, then over the hips.
HANG = Loft([(80, 20.0, 20.0, 12.6, 13.8), (90, 19.6, 19.6, 12.4, 13.6), (97, 18.3, 18.3, 11.8, 12.6), (103, 16.2, 16.2, 11.2, 10.4),
             (108, 13.4, 13.4, 10.6, 8.4), (112, 11.5, 11.5, 10.2, 7.5), (115.5, 10.6, 10.6, 10.0, 7.2), (118, 10.5, 10.5, 10.6, 7.4), (120.5, 10.6, 10.6, 11.4, 7.6),
             (124, 11.0, 11.0, 12.8, 7.9), (128, 12.0, 12.0, 15.2, 8.5), (132.5, 13.1, 13.1, 18.3, 9.1), (137, 13.2, 13.2, 19.4, 9.4),
             (142, 12.3, 12.3, 16.6, 9.3), (147, 10.6, 10.6, 12.0, 8.6), (152, 8, 8, 9.0, 7.6)], 2.25, 1.)
GIRD = 115.5  # The belt sits where she is narrowest.

SLEEVE = Loft([(-6, 1.3, 3.0, 3.0, 3.0), (0, 2.6, 3.9, 4.0, 4.0), (6, 3.5, 4.5, 4.5, 4.4), (12, 3.9, 4.8, 4.6, 4.5), (18, 4.0, 4.8, 4.6, 4.6),
               (23, 4.0, 4.5, 4.3, 4.4), (26, 3.7, 4.0, 3.9, 4.0), (32, 3.7, 3.7, 3.7, 3.7)])

FORE = Loft([(-4, 4.4, 4.4, 4.4, 4.4), (4, 4.8, 4.8, 4.9, 4.7), (10, 4.7, 4.7, 5.0, 4.5), (17, 4.3, 4.3, 4.7, 4.2), (21, 3.9, 3.9, 4.3, 4.1), (26, 3.5, 3.5, 3.9, 3.9)])

NAPE = Loft([(146, 9.8, 9.8, 9.3, 8.2), (151, 7.9, 7.9, 7.8, 6.4), (154, 6.3, 6.3, 6.3, 5.7), (157, 5.4, 5.4, 5.1, 5.4), (160, 5.2, 5.2, 4.9, 5.6)], 2., 1.)

# Below the knee the cloth stands off the calf and is pushed together by the boot.
SLACK = Loft([(-10, 4.0, 4.0, 4.0, 4.0), (0, 4.6, 4.7, 4.6, 4.8), (8, 5.4, 4.8, 4.7, 5.3), (15, 5.2, 5.2, 4.5, 5.6), (24, 4.9, 5.0, 4.6, 5.3),
              (30, 4.8, 4.9, 4.7, 5.2), (33, 4.2, 4.2, 4.2, 4.6), (38, 3.8, 3.8, 3.8, 4.2)])

# A boot along its length from heel to toe: outer, inner, top and bottom, around a line 2.6 above the ground.
LAST = Loft([(-7.0, .7, .7, .9, .8), (-6.2, 2.2, 2.2, 2.8, 1.6), (-4, 3.4, 3.4, 5.2, 1.6), (0, 3.7, 3.6, 7.7, 1.6), (4, 3.8, 3.5, 6.2, 1.6),
             (8, 4.3, 3.9, 4.2, 1.6), (12, 4.5, 4.5, 2.8, 1.6), (15, 3.8, 4.4, 2.0, 1.6), (17.5, 2.6, 3.5, 1.4, 1.5), (19.2, .8, 1.4, .7, .9)], 2.4, .5)
SHAFT = Loft([(22, 5.4, 5.4, 5.2, 5.8), (30, 4.8, 4.8, 4.7, 5.2), (36, 4.3, 4.3, 4.3, 4.7), (41, 4.4, 4.5, 4.5, 4.7), (47, 4.4, 4.5, 4.7, 4.8)])

# Where cloth is pulled: points, heights, width, lean. Upright coordinates of the trunk.
PULLS = [
    # From the armpits over the chest, and down past it.
    ([(-13.3, 5, 146.2), (-10.6, 11, 143.5), (-6, 15.5, 141.5)], (.75, .6, 0), 1.3, .4),
    ([(-13.2, 3, 142), (-12.2, 7.5, 137.5), (-11.2, 10.5, 133.5)], (.6, .6, 0), 1.4, -.4),
    ([(13.3, 5, 146.6), (11.0, 10.5, 144.5), (7, 15, 143.5)], (.7, .55, 0), 1.2, -.4),
    ([(13.2, 4, 143.2), (11.4, 10.5, 140.5), (7.5, 15.5, 139)], (.6, .6, 0), 1.4, .4),
    # From the fullest places down to the belt, where it bags. They lean toward the free leg.
    ([(-8.0, 16, 131), (-8.0, 14.5, 125), (-5.4, 12.2, 118.5)], (0, .6, 1.1), 2.2, .35),
    ([(-.4, 17, 130), (-1.2, 14.8, 124.5), (-.8, 12.4, 118.5)], (0, .4, .8), 1.7, -.3),
    ([(10, 13, 135), (7.8, 14.5, 127), (3.2, 12.4, 118.5)], (0, .8, 1.2), 2.5, -.35),
    ([(-11.4, 8, 129), (-10.6, 8, 123), (-9.0, 8.4, 118.3)], (0, .4, .7), 1.8, .3),
    ([(9.2, 10.5, 123), (7.8, 10.4, 118.3)], (.2, .9), 1.7, .2),
    # The side that carries the weight is shorter, so its cloth folds across.
    ([(11.2, 1, 122), (9.8, 9, 123), (6.3, 13.0, 126.5)], (.3, .6, 0), 1.3, .5),
    ([(11.8, -2, 126.5), (11.6, 4, 128), (10.2, 9, 131)], (.25, .45, 0), 1.2, .5),
    # Back: from the armpits, between the blades, and down off them.
    ([(-12.9, -4, 145.7), (-9.6, -9, 143.5), (-4, -10, 142.5)], (.75, .55, 0), 1.4, -.4),
    ([(12.9, -4, 146.2), (10.0, -9, 143), (6, -10, 138)], (.75, .6, 0), 1.4, .4),
    ([(-8.5, -9.5, 149.5), (0, -9.5, 147), (8.5, -9.5, 149.5)], (0, .5, 0), 1.4, .4),
    ([(-8.6, -10, 137), (-8.0, -9, 127), (-5.2, -8, 118.5)], (0, .7, 1.0), 2.1, .35),
    ([(8.8, -10, 136), (7.8, -9, 126.5), (4.6, -8, 118.5)], (0, .8, 1.1), 2.2, -.35),
    ([(.8, -9.4, 130), (-.4, -8.6, 124), (-.6, -8, 118.5)], (0, .3, .7), 1.6, .3),
    ([(-11.4, -4.5, 130), (-10.8, -5, 124), (-9.6, -5.2, 118.3)], (0, .35, .6), 1.7, .2),
    ([(11.0, -5, 126), (9.6, -5.2, 118.3)], (0, .6), 1.7, 0),
    # Below the belt it follows the hips and falls straight from there.
    ([(-8.6, 7.5, 112.5), (-11.6, 9, 101), (-13.4, 9.5, 84)], (.7, .4, .7), 2.6, .3),
    ([(-3.4, 10.4, 112.5), (-4.4, 12, 101), (-6.0, 12.8, 84)], (.6, .3, .5), 2.2, -.3),
    ([(1.4, 10.4, 112.5), (2.8, 12.1, 101), (3.4, 12.8, 84)], (.7, .4, .65), 2.6, .3),
    ([(7.6, 8.6, 112.5), (10.0, 10, 101), (11.6, 10.4, 84)], (.6, .3, .55), 2.3, .3),
    ([(-8.4, -5.2, 112.5), (-11.2, -8.8, 101), (-12.2, -9.8, 84)], (.7, .3, .55), 2.4, .3),
    ([(-2.4, -7.4, 112.5), (-3.6, -11, 101), (-5.0, -12.6, 84)], (.6, .3, .6), 2.5, -.3),
    ([(4.0, -7.4, 112.5), (4.8, -11, 101), (4.0, -12.6, 84)], (.6, .3, .65), 2.4, .3),
    ([(8.8, -5.2, 112.5), (11.8, -8.3, 101), (12.8, -9.3, 84)], (.6, .3, .5), 2.3, -.3),
]

# How much wider she is at each height than when these were drawn.
GROWN = (84, 101, 108, 113, 118, 130, 138, 142, 146, 150), (1.21, 1.19, 1.13, 1.06, 1.03, 1.05, 1.02, .92, .82, .80)

# The same for a sleeve, in the frame of the upper arm: outward, front, down.
CREASES = [
    ([(-5, 2.5, 3), (-1, 5.2, 7), (4, 4, 12)], (.8, .7, 0), 1.3, .4),
    ([(-5.5, 2, 7), (-2, 5.4, 12), (3.5, 4.4, 18)], (.7, .7, 0), 1.3, .4),
    ([(-5, -2.5, 3), (-1, -5.2, 7), (4, -3.6, 13)], (.8, .7, 0), 1.3, -.4),
    ([(-5.6, -2, 9), (-2, -5.4, 14), (3.6, -4, 19)], (.6, .7, .0), 1.3, -.4),
    ([(4.6, 1.5, 20.5), (0, 5.4, 22), (-5.4, 1.5, 20)], (.1, .8, .5), 1.2, .5),
    ([(-5.6, 0, 16), (-3, -5, 20), (3, -4.8, 22)], (.5, .7, .1), 1.2, .5),
]

# In a long sleeve, first above the elbow, then below it.
ELBOW = [
    (True, [(-4.6, 2, 25), (0, 5.2, 27), (4.6, 2.4, 25)], (.3, .9, .3), 1.2, .5),
    (False, [(-4.6, 2.5, 3), (0, 5.2, 4), (4.6, 2, 7)], (.4, .8, .2), 1.2, -.5),
    (False, [(4.6, -1, 5), (3.5, 3.5, 11), (-3, 4, 16)], (.6, .6, 0), 1.3, .4),
    (False, [(-4.4, 0, 18), (0, 4.4, 19.5), (4, 1, 18.5)], (.2, .7, .3), 1.0, .5),
]

# And for a trouser leg, first along the thigh, then along the shin.
THIGH_PULLS = [
    ([(-5, 5.6, 8), (-1, 8, 12), (6, 6.5, 19)], (0, .8, 0), 1.7, .4),
    ([(-5.8, 4, 14), (-2.5, 7, 21), (2.5, 7.5, 31)], (.2, .75, 0), 1.7, .4),
    ([(-5, -5.0, 11), (-1, -7.5, 15), (5, -6, 24)], (0, .8, 0), 1.7, -.4),
    ([(6, 0, 34), (3.0, 5.0, 37.5), (-2.5, 5.6, 37)], (.5, .8, 0), 1.3, .5),
    ([(4.8, -3, 41), (0, -5.4, 42.5), (-4.8, -3, 41)], (.4, .8, .4), 1.1, .5),
]
SHIN_PULLS = [
    ([(4.8, -3, 1.5), (0, -5.6, 2.5), (-4.8, -3, 1)], (.4, .85, .5), 1.1, -.5),
    ([(-5.2, -1, 4), (-1.5, -6, 9), (4, -5, 15)], (.9, .9, 0), 1.5, .4),
    ([(5.2, 0, 5), (3, 4.4, 11), (-2.5, 4.6, 17)], (.8, .8, 0), 1.4, .4),
    ([(5.2, -2, 20.5), (1, -6, 22.5), (-4.6, -4, 21)], (.2, .7, .2), 1.3, .5),
    ([(-5.2, 0, 22.5), (-1.5, 4.8, 24.5), (4, 3.6, 23)], (.4, .8, .2), 1.2, .5),
    ([(5, 2.5, 26), (5, -2, 27), (0, -5.6, 28), (-4.4, -3.2, 27)], (.2, .8, .8, .3), 1.1, .5),
    ([(-4.8, -1.5, 29), (-3.5, 3.4, 29.5), (1.5, 4.8, 28.5), (5, 1.5, 30)], (.5, .8, .7, .3), 1.0, .4),
]


class Aspen(Physique):
    hanging = staticmethod(HANG)

    def __init__(self, m, s, fine=1.):
        super().__init__(m, s, fine)
        self.thigh = {k: Limb(s.hip[k], s.knee[k], (k * .30, .95, 0), k) for k in (NEAR, FAR)}
        self.shin = {k: Limb(s.knee[k], s.ankle[k], s.toe[k], k) for k in (NEAR, FAR)}
        self.arm = {k: Limb(s.shoulder[k], s.elbow[k], (0, 1, 0), k) for k in (NEAR, FAR)}
        self.fore = {k: Limb(s.elbow[k], s.wrist[k], (0, .5, 1), k) for k in (NEAR, FAR)}
        # Where a foot stands: outward, along the toes, up from the ground.
        self.sole = {}
        for k in (NEAR, FAR):
            toe = s.toe[k]
            self.sole[k] = s.ankle[k] * arr(1, 1, 0), np.column_stack([norm(arr(toe[1], -toe[0], 0)) * k * np.sign(toe[1]), toe, arr(0, 0, 1)]).astype(R)

    # Frames in true centimeters. Those in Stance are scaled to fit armor.
    def ribs(self, P):
        c = self.s.chest
        return (P - c.pivot) @ c.frame + c.pivot

    def pelvis(self, P):
        h = self.s.hips
        return (P - h.pivot) @ h.frame + h.pivot

    def spine(self, P):
        """Upright coordinates that turn from the hips to the ribs on the way up."""
        w = ramp(100, 124, P[:, 2])[:, None]
        return self.pelvis(P) * (1 - w) + self.ribs(P) * w

    def place(self, points):
        """From the upright coordinates of the trunk back into space."""
        q = np.atleast_2d(np.asarray(points, R))
        P = q.copy()
        for _ in range(6):
            P = P + q - self.spine(P)
        return P if np.ndim(points) > 1 else P[0]

    def ground(self, side, P):
        at, frame = self.sole[side]
        return (P - at) @ frame

    @cached_property
    def reach(self):
        out = {}
        for k in (NEAR, FAR):
            at = self.arm[k].at
            out[k] = ([self.place((k * 7.6, -7.0, 145)), self.place((k * 10.6, -5.2, 146.2)), at(1.1, -2.6, 6)],
                      [self.place((k * 8.8, -6.2, 138)), self.place((k * 10.6, -4.8, 141.8)), at(-2.0, -2.0, 8)],
                      [self.place((k * 7.6, 7.0, 145)), self.place((k * 10.3, 3.4, 146.2)), at(.5, 2.7, 8)])
        return out

    # Forms.
    def torso(self, P):
        q = self.spine(P)
        d = smax(TRUNK(q), np.maximum(86 - q[:, 2], q[:, 2] - 158), 2.)
        a = both(q)
        z = q[:, 2]
        d = smin(d, among(a, z > 106, self.girdle), 1.6)
        d = smin(d, among(a, z < 116, self.seat), 2.0)
        return d + among(a, (z > 100) & (z < 156), self.furrows, 0)

    def girdle(self, a):
        """What hangs on the ribs, drawn for one side."""
        lat = fibre(a, [(113, 5.4, -4.8, 1.6), (122, 7.5, -4.4, 2.2), (132, 9.6, -3.6, 2.5), (140, 9.9, -3.2, 2.3), (146, 10.5, -2.8, 2.0)])
        yoke = cord(a, [(0, -.2, 147.6), (6, .2, 148.3), (12.7, -1.4, 148.8)], [5.6, 4.6, 2.7], 0, 5)
        slope = cord(a, [(1.8, -3.8, 156.2), (5.0, -4.0, 152.6), (8.6, -3.4, 150.7), (12.7, -2.2, 149.2)], [2.1, 2.2, 1.9, 1.6], 0, 4)
        d = smin(smin(lat, among(a, a[:, 1] < 5, self.behind), 1.6), yoke, 2.)
        d = smin(d, among(a, a[:, 1] > -7, self.before), 3.)
        return smin(d, slope, 2.2)

    def behind(self, a):
        """The shoulder blade follows the raised arm outward. Its ridge shows through the sheet that covers it."""
        blade = egg(a, (7.7, -5.2, 141.0), (4.8, 3.8, 8.2), turned(yaw=-20, roll=-14))
        ridge = cord(a, [(4.6, -6.8, 146.2), (8.4, -6.2, 148.4), (12.3, -3.0, 149.7)], [1.5, 1.6, 1.5], 0, 4)
        sheet = strap(a, [(.2, -4.6, 119), (1.6, -7.0, 130), (3.6, -7.2, 140), (6.0, -6.2, 147.6), (9.8, -3.6, 150.4)], [.8, 2.6, 3.8, 4.2, 2.8], .45, (.25, -1, .1), 0, 3)
        return smin(blade, smin(ridge, sheet, 2.4), 2.2)

    def before(self, a):
        chest = egg(both(a, 3.6), (4.9, 5.4, 136.0), (8.4, 11.0, 9.9))
        pec = cord(a, [(2.4, 7.0, 145.3), (7.0, 6.0, 146.0), (11.0, 1.2, 147.0)], [2.1, 3.0, 2.4], 0, 5)
        collar = cord(a, [(1.7, 5.8, 150.8), (5.2, 6.0, 151.3), (8.9, 3.0, 151.0), (11.8, -.5, 150.2)], [1.1, .95, .95, 1.0], 0, 4)
        return smin(smin(pec, chest, 5.), collar, 1.5)

    def seat(self, a):
        gluteal = egg(both(a, 2.2), (7.0, -3.8, 94.0), (10.6, 8.7, 10.6))
        side = egg(a, (12.7, -.8, 91.5), (6.4, 7.8, 13.5))
        oblique = egg(a, (7.8, .2, 107.5), (4.6, 6.6, 6.4))
        return smin(smin(gluteal, side, 3.), oblique, 2.5)

    def furrows(self, a):
        """The spine lies in a valley between its two muscles, the belly has three."""
        x, y, z = a.T
        behind, before = ramp(-1, -4, y), ramp(2, 6, y)
        spine = .95 * np.exp(-(x / 1.5) ** 2) - .55 * bell(x, 3.4, 1.9)
        d = behind * spine * ramp(101, 110, z) * ramp(155, 144, z)
        middle = .38 * np.exp(-(x / 1.0) ** 2) * ramp(103, 111, z) * ramp(133, 126, z)
        flank = .40 * bell(x, 6.6 + .10 * (z - 116), 1.3) * ramp(102, 109, z) * ramp(130, 123, z)
        arch = .45 * bell(z, 127.5 - .10 * x * x, 1.7) * ramp(9.5, 6, x)
        return d + before * (middle + flank + arch)

    def upper(self, side, P):
        return among(P, self.close(side, P), lambda p: self.bare_arm(side, p))

    def close(self, side, P):
        limb = self.arm[side]
        return rod(P, limb.a, limb.b, 18) < 0

    def bare_arm(self, side, P):
        q, f = self.arm[side](P), self.fore[side](P)
        long = self.arm[side].long
        d = smax(UPPER(q), np.maximum(-2 - q[:, 2], q[:, 2] - long + 1), 3.)
        # Three heads of the deltoid run together where biceps and triceps part.
        front = fibre(q, [(-4, -2.4, 1.4, .5), (-1, -.8, 2.3, 1.5), (3, .5, 2.8, 2.0), (7, 1.9, 2.1, 1.8), (16.5, 2.7, .3, .5)])
        middle = fibre(q, [(-3.5, -2.3, .2, .5), (-1, -.5, .2, 1.5), (2.5, .6, .1, 2.2), (7, 1.4, .1, 2.2), (17, 2.4, .3, .7)])
        back = fibre(q, [(-4, -2.2, -1.6, .5), (-1, -.6, -2.3, 1.5), (3, .6, -2.7, 1.9), (7, 1.9, -2.0, 1.8), (16.5, 2.7, .3, .5)])
        d = smin(d, smin(smin(front, middle, .7), back, .7), .7)
        biceps = fibre(q, [(3, -1.5, 1.3, 1.3), (11, -.9, 2.0, 2.3), (17, -.7, 2.1, 2.4), (23, -.6, 2.0, 1.8), (30, -.4, 1.7, .7)])
        outer = fibre(q, [(5, 1.3, -1.7, 1.3), (12, 1.6, -2.0, 2.1), (17, 1.3, -2.1, 2.0), (25, .4, -2.5, .7)])
        inner = fibre(q, [(3, -1.7, -1.3, 1.5), (13, -1.6, -1.9, 2.3), (19, -1.2, -2.1, 1.9), (26, 0, -2.5, .7)])
        d = smin(d, smin(biceps, smin(outer, inner, .5), .5), .6)
        # The shoulder grows out of the trunk: back and chest both reach over to the arm.
        rear, low, breast = self.reach[side]
        d = smin(d, smin(cord(P, rear, [1.8, 2.2, 1.7], 0, 5), cord(P, low, [2.0, 2.4, 1.6], 0, 5), 2.), 1.8)
        d = smin(d, cord(P, breast, [2.1, 2.3, 1.4], 0, 5), 1.8)
        # At the elbow it slips under the skin of the forearm (hands.py), which goes up to there.
        d = smin(d, rod(q, (0, 0, long - 7), (0, 0, long), 3.4, 3.1), 2.)
        return smin(d, rod(f, (0, 0, 0), (0, 0, 3.2), 3.0, 2.6), 1.5)

    def leg(self, side, P):
        return among(P, (P[:, 0] * side > -6) & (P[:, 2] < 112), lambda p: self.bare_leg(side, p))

    def bare_leg(self, side, P):
        t, c = self.thigh[side](P), self.shin[side](P)
        thigh = smax(THIGH(t), np.maximum(-5 - t[:, 2], t[:, 2] - 50), 3.)
        # Quadriceps: one straight down the middle, one high outside, the teardrop low inside.
        straight = fibre(t, [(-4, 2.2, 2.4, 1.6), (4, 2.0, 4.2, 3.2), (15, 1.7, 5.1, 3.6), (27, 1.0, 4.6, 3.2), (36, .5, 4.0, 2.0), (43, .1, 3.4, .9)])
        outer = fibre(t, [(0, 4.6, .1, 3.2), (14, 4.4, 1.0, 3.8), (26, 4.1, 1.8, 3.1), (35, 3.5, 2.4, 2.2), (43, 2.2, 2.7, .8)])
        tear = fibre(t, [(18, -1.6, 2.8, 1.4), (29, -2.7, 3.0, 2.7), (36.5, -3.3, 2.8, 3.1), (41.5, -2.8, 2.6, 2.0), (46, -1.8, 2.7, .7)])
        thigh = smin(thigh, smin(smin(straight, outer, .6), tear, .6), .8)
        # Behind: two hamstrings that part above the hollow of the knee.
        long = fibre(t, [(2, 1.6, -3.8, 3.0), (17, 2.2, -3.8, 3.6), (31, 3.2, -3.1, 2.4), (40, 3.9, -2.4, 1.2), (47, 4.1, -1.8, .7)])
        slim = fibre(t, [(2, -1.8, -3.8, 3.0), (17, -2.0, -3.6, 3.4), (31, -2.9, -3.0, 2.3), (40, -3.6, -2.3, 1.2), (48, -3.8, -1.6, .7)])
        inside = fibre(t, [(0, -3.8, .2, 3.2), (12, -3.6, .2, 3.4), (26, -3.0, -.2, 2.2), (38, -3.2, -.8, 1.0)])
        thigh = smin(thigh, smin(smin(long, slim, .6), inside, 1.), .9)

        shin = smax(SHIN(c), np.maximum(-3 - c[:, 2], c[:, 2] - 47), 3.)
        lateral = fibre(c, [(-1, 1.9, -2.2, 1.5), (7, 2.7, -2.6, 2.7), (12, 2.7, -2.8, 2.9), (18, 1.9, -2.9, 2.1), (26, .5, -3.1, .8)])
        medial = fibre(c, [(-1, -1.9, -2.2, 1.5), (9, -2.3, -2.6, 2.7), (15, -2.4, -3.0, 3.0), (21, -1.9, -3.1, 2.3), (30, -.4, -3.2, .8)])
        tendon = fibre(c, [(23, 0, -3.0, 1.4), (33, 0, -3.0, .85), (40, 0, -3.0, .85), (46, 0, -2.6, 1.2)])
        front = fibre(c, [(3, 1.8, 1.6, 1.4), (11, 2.2, 2.0, 2.3), (20, 1.6, 1.9, 1.9), (32, .6, 2.1, 1.0), (42, -.4, 2.4, .7)])
        shin = smin(shin, front, .7)
        shin = smin(shin, smin(smin(lateral, medial, .5), tendon, 1.4), .9)
        # The inner face of the shin is bone under skin, flat, with a blade for its front edge.
        flat = c[:, 0] * -.62 + c[:, 1] * .78 - 3.9
        shin = smax(shin, flat - 2.2 * ramp(22, 5, c[:, 2]) - 6 * ramp(30, 40, c[:, 2]), .7)
        ankles = np.minimum(length(c - arr(-2.5, .5, 43.2)) - 1.2, length(c - arr(2.4, -.7, 44.8)) - 1.15)
        shin = smin(shin, ankles, 1.0)

        d = smin(thigh, shin, 2.0)
        # Kneecap, the tendon under it and the bump where that ends.
        k = self.shin[side].at
        way = norm(self.thigh[side].y + self.shin[side].y)
        cap = self.s.knee[side] + way * 2.9
        d = smin(d, egg(P, cap, (2.5, 2.1, 3.2)), 2.2)
        return smin(d, cord(P, [cap - arr(0, 0, 2), k(0, 3.2, 4.0), k(-.2, 2.6, 8), k(-.5, 1.0, 14)], [1.0, 1.0, .9, .4], 0, 5), 2.)

    def foot(self, side, P):
        return among(P, P[:, 2] < 16, lambda p: self.bare_foot(self.ground(side, p)))

    def bare_foot(self, q):
        heel = egg(q, (.1, -2.9, 3.6), (2.7, 3.5, 3.9))
        ankle = rod(q, (0, .1, 11), (.1, -.4, 6), 3.0, 2.9)
        ridge = cord(q, [(-.2, .8, 8.0), (-.6, 5.4, 5.2), (-.8, 9.8, 3.2), (-.8, 13.2, 2.2)], [2.7, 2.3, 1.8, 1.3], .8, 4)
        edge = cord(q, [(1.2, -1.0, 3.2), (1.7, 4.6, 2.7), (2.0, 9.2, 2.1), (1.5, 13.0, 1.7)], [2.2, 1.9, 1.6, 1.1], .8, 4)
        ball = egg(q, (-.4, 10.8, 2.1), (3.9, 3.7, 1.7))
        toes = cord(q, [(-2.0, 12.4, 1.9), (-1.8, 15.2, 1.6), (-1.6, 16.6, 1.5)], [1.4, 1.2, 1.0], .5, 3)
        rest = cord(q, [(.4, 13.2, 1.6), (-.2, 15.6, 1.4)], [1.4, 1.0], .5, 3)
        small = cord(q, [(2.2, 11.4, 1.5), (1.8, 13.6, 1.3)], [1.2, .9], .5, 3)
        d = smin(smin(heel, ankle, 2.), smin(ridge, edge, 1.6), 1.6)
        d = smin(d, ball, 1.4)
        d = smin(d, smin(smin(toes, rest, .5), small, .5), .9)
        return smax(d, .9 - q[:, 2], .6)

    # Garments.
    @cached_property
    def linen(self):
        """The whole shirt as one cloth, so that a fold may run across a seam."""
        rows = [(self.place([(x * float(np.interp(z, *GROWN)), y, z) for x, y, z in p]), *rest) for p, *rest in PULLS]
        for side in (NEAR, FAR):
            rows += [([self.arm[side].at(*x) for x in p], *rest) for p, *rest in CREASES]
        folds = Folds(self.drape, rows)

        def cloth(P):
            # The belt presses everything flat.
            waist, z = self.waist(P)
            w = np.where(z > 0, ramp(3.6, 2.2, z), ramp(7.5, 2.4, -z))
            return (self.drape(P) - folds(P)) * (1 - w) + waist * w
        return cloth

    def waist(self, P):
        """The cloth under the belt, and how far up or down from its middle."""
        q = self.spine(P)
        z = q[:, 2] - GIRD + .05 * q[:, 0]
        d = self.hanging(np.column_stack([q[:, :2], GIRD + z * .25]))
        return smin(d, among(P, np.abs(z) < 8, self.torso) - .3, .3), z

    def drape(self, P):
        """The shirt without a fold: what lies on the body, and what hangs free of it."""
        q, body = self.spine(P), self.whole(P)
        d = smin(self.hanging(q), body - .45 - .25 * ramp(122, 138, P[:, 2]), 1.2)
        for side in (NEAR, FAR):
            d = smin(d, self.tube(side, P), 1 + 3 * ramp(23, 17, np.abs(q[:, 0])))
        # On top of the shoulders cloth has nothing to hang from, so it lies on the body.
        d = smax(d, body - .6 - 3 * ramp(152.5, 144, q[:, 2]) - 12 * ramp(144, 136, q[:, 2]), .6)
        return smax(d, 78 - P[:, 2], 1.)

    def tube(self, side, P):
        """A sleeve without a fold."""
        def shape(p):
            q = self.arm[side](p)
            return smax(smin(smax(SLEEVE(q), -5 - q[:, 2], 2.), self.bare_arm(side, p) - .55, 1.), q[:, 2] - 29, 2.)
        return among(P, self.close(side, P), shape)

    def longer(self, side, P):
        """The lower half of a long sleeve."""
        q, f = self.arm[side](P), self.fore[side](P)
        above = smax(SLEEVE(q), np.maximum(18 - q[:, 2], q[:, 2] - 32), 2.)
        d = smin(above, smax(FORE(f), np.maximum(-2 - f[:, 2], f[:, 2] - 24), 2.), 3.)
        point = self.s.elbow[side] + norm(self.arm[side].z - self.fore[side].z) * 2.4
        return smin(d, length(P - point) - 2.6, 2.5)

    def armhole(self, side, P):
        """Where the sleeve is set in. Positive on the arm. Under the arm it follows the crease."""
        q = self.ribs(P)
        plane = (q[:, 0] * side - 13.7) * .98 + (q[:, 2] - 148) * .20
        crease = among(P, plane > -4, lambda p: (self.hanging(self.spine(p)) - np.minimum(self.tube(side, p), 8)) * .5 + 5 * ramp(145, 150, p[:, 2]), -4)
        return smin(plane, crease, 1.5)

    def follow(self, v):
        v = v.astype(R)
        chest = ramp(108, 124, v[:, 2])
        out = {'Body': 1 - chest, 'Chest': chest}
        for side in (NEAR, FAR):
            w = ramp(-3.5, 4.5, self.armhole(side, v))
            out = {k: x * (1 - w) for k, x in out.items()} | {'Bicep' + SIDE[side]: w}
        legs, x = .5 * ramp(98, 86, v[:, 2]), ramp(-7, 7, v[:, 0])
        return {k: w * (1 - legs) for k, w in out.items()} | {'LegNear': legs * (1 - x), 'LegFar': legs * x}

    @staticmethod
    def slit(q):
        """The opening at the neck. Negative inside."""
        wide = np.interp(q[:, 2], (145.5, 147, 151, 155, 160, 166), (-.8, .25, 1.0, 2.2, 3.6, 5.0)).astype(R)
        return np.maximum(np.abs(q[:, 0]) - wide, 2 - q[:, 1])

    def tuck(self, P):
        P = P.astype(R)
        for _ in range(4):
            low = np.flatnonzero((P[:, 2] < 156) & (self.slit(self.spine(P)) > .1))
            p, d = P[low], self.linen(P[low])
            depth = 1.1 * ramp(.1, 1.6, self.slit(self.spine(p)))
            slope = np.column_stack([self.linen(p + arr(*(.3 * (k == i) for k in range(3)))) - d for i in range(3)])
            P[low] = p - slope / np.maximum(length(slope), .05)[:, None] * np.maximum(d + depth, 0)[:, None]
        return P

    @staticmethod
    def hem(q):
        """Above it there is cloth. It rises to a short vent on either hip."""
        x, y = np.abs(q[:, 0]), q[:, 1]
        return 87.4 - .8 * ramp(2, -8, y) + 1.6 * ramp(11, 20, x) + 4.6 * bell(y, .5, 2.0) * (x > 14) - q[:, 2]

    def shirt(self, stuff=SHIRT):
        def cloth(P):
            q, d = self.spine(P), self.linen(P)
            edge = self.hem(q)
            d = d + .14 * bell(edge, -1.5, .22)
            d = smax(d, edge, .25)
            # Below the belt it is a skirt, so there is room for the legs in it. A coarse cast tears a thin wall.
            wall = .95 * max(1, .85 * self.fine)
            low = np.flatnonzero(P[:, 2] < 100)
            d[low] = smax(d[low], -smax(d[low] + wall, P[low, 2] - 96, 1.), .2)
            # The slit, and the hole for the neck. The collar stands on the edge of that.
            neck = NAPE(P + arr(0, 1.7, 0))
            d = smax(d, -np.minimum(self.slit(q), neck + .35 + 9 * ramp(154, 152, P[:, 2])), .25)
            d = np.maximum(d, -np.maximum(neck - .1, 153.3 - P[:, 2]))
            d = np.maximum(d, P[:, 2] - self.brink(P) + .9 - .6 * np.maximum(neck, 0))
            for side in (NEAR, FAR):
                # Shirt and sleeve overlap a little with round edges, so the seam is a shallow furrow.
                d = smax(d, self.armhole(side, P) - .15, .6)
            return d
        self.cast(cloth, (.5, 1, 121), (23, 22, 39), .46, stuff, self.follow, sunned, name='shirt')
        self.collar(stuff)
        self.belt()

    @staticmethod
    def brink(P):
        """How high the collar stands. It follows the slope of the shoulders, so it is highest behind."""
        return 155.8 + 2.7 * ramp(7, -4, P[:, 1])

    def collar(self, stuff):
        def bands(P):
            """A low standing collar, and the facing of the slit."""
            q = self.spine(P)
            n, cut = NAPE(P + arr(0, 1.7, 0)), self.slit(q)
            # Worn open, its corners fall outward.
            out = .5 + (.03 + .10 * ramp(3.5, 0, cut)) * np.maximum(P[:, 2] - 154, 0) ** 1.4
            # Its foot runs out into the shirt. The facing lies on the shirt and goes on up the edge of the collar.
            stand = n - out - .31 + .9 * np.maximum(155.4 - P[:, 2], 0)
            face, high = smin(self.linen(P), stand, 1.2), P[:, 2] - self.brink(P)
            a = plate(face, np.maximum(np.maximum(high, -5.6 - high), np.maximum(n - 1.5, .25 - cut)), -.40, .62, .25)
            b = border(face, -cut, .05, .62, 1.5, .22)
            return np.minimum(a, smax(b, np.maximum(high - .1, 143.8 - q[:, 2]), .25))
        self.cast(bands, (0, 2, 151), (9, 16, 9.5), .24, stuff, 'Chest', sunned, name='shirt collar')

        def eye(x, z, out=.55):
            """A place on the facing, `out` of the cloth."""
            p = self.place((x, 12, z))
            for _ in range(8):
                p = p - arr(0, 1, 0) * (float(self.linen(p[None])[0]) - out) * .8
            return p
        rows = [(1.25, 147.6), (1.75, 150.2), (2.4, 152.8)]
        laces = []
        for (x, z), (x2, z2) in zip(rows[:-1], rows[1:]):
            for k in (-1, 1):
                mid = (eye(k * x, z) + eye(-k * x2, z2)) / 2 + arr(0, .25 + .2 * k, 0)
                laces.append(([eye(k * x, z, .3), mid, eye(-k * x2, z2, .3)], .20))
        x, z = rows[0]
        laces.append(([eye(-x, z, .3), eye(0, z - .3, .6), eye(x, z, .3)], .20))
        for k, drop in ((-1, 6.5), (1, 5.0)):
            x, z = rows[-1]
            laces.append(([eye(k * x, z, .3), eye(k * (x + .3), z - 1.2, .7), eye(k * (x + .5), z - drop * .6, .45), eye(k * (x + .1), z - drop, .4)], (.20, .20, .18, .24)))
        self.cast(lambda P: np.minimum.reduce([cord(P, p, r, 0, 6) for p, r in laces]), eye(0, 149.5), (4.5, 4.5, 5.5), .16, CORD, 'Chest', name='shirt lace')

    def belt(self):
        def leather(P):
            q = self.spine(P)
            d, z = self.waist(P)
            a = plate(d, np.abs(z) - 2.0, .05, .9, .2)
            # The end goes through the buckle, under the belt and falls.
            x = q[:, 0] + 5.0 + .10 * (z + 9)
            tail = smax(np.abs(x) - 1.35, np.maximum(-12.5 - z + .55 * np.abs(x), z + 1), .3)
            hang = plate(among(P, P[:, 2] < GIRD + 3, self.linen), tail, .45, .8, .2)
            keep = plate(d, box(np.column_stack([q[:, 0] - 4.6, z]), (.55, 2.4), .2), .5, .8, .2)
            front = 4 - q[:, 1]
            return np.minimum(a, np.maximum(np.minimum(hang, keep), front))
        self.cast(leather, (0, 1, GIRD - 4), (14.5, 14.5, 9.5), .30, HIDE, 'Body', scuffed, name='belt')

        def buckle(P):
            q = self.spine(P)
            d, z = self.waist(P)
            u = np.column_stack([q[:, 0] + .2, z])
            ring = np.abs(box(u, (2.35, 2.55), .7)) - .34
            pin = np.maximum(np.abs(u[:, 1]) - .24, np.abs(u[:, 0]) - 2.3)
            return np.maximum(np.minimum(cmax(np.abs(d - .6) - .42, ring, .18), cmax(np.abs(d - .7) - .3, pin, .12)), 4 - q[:, 1])
        self.cast(buckle, self.place((0, 11, GIRD)), (4, 3, 4), .16, BRASS, 'Body', name='belt buckle')

    def sleeve(self, side, stuff=SHIRT, long=False):
        limb, fore, tag = self.arm[side], self.fore[side], SIDE[side]
        end = 26.
        bend = Folds(lambda P: self.longer(side, P), [([(self.arm if up else self.fore)[side].at(*x) for x in p], *rest) for up, p, *rest in ELBOW]) if long else None

        def whole(P):
            """Down to the wrist, with a narrow cuff."""
            a, f = self.armhole(side, P), fore(P)
            d = smin(self.linen(P), self.longer(side, P) - bend(P), 1.)
            d = smax(smax(d, -a - .15, .6), f[:, 2] - 23.5, .35)
            r = length(f[:, :2] / arr(.88, 1.08))
            cuff = cmax(np.abs(r - 3.5) - .4, np.abs(f[:, 2] - 23.2) - 1.9, .3)
            return np.minimum(np.maximum(d, -np.maximum(r - 3.0, 21.6 - f[:, 2])), cuff)

        def cloth(P):
            q, a = limb(P), self.armhole(side, P)
            d = smax(self.linen(P), -a - .15, .6)
            d = smax(d, q[:, 2] - end, .4)
            # Turned up twice, a little uneven, and hollow.
            z = q[:, 2] - end + .10 * q[:, 1] + .06 * q[:, 0]
            turn = np.arctan2(q[:, 1], q[:, 0])
            r = length((q[:, :2] + arr(.15, 0)) / arr(1.0, 1.02))
            first = cmax(np.abs(r - 4.4 - .12 * np.sin(2 * turn + side)) - .5, np.abs(z + .8) - 1.7, .4)
            second = cmax(np.abs(r - 4.1 + .10 * np.sin(3 * turn)) - .45, np.abs(z - .9) - 1.5, .35)
            return np.minimum(d, np.minimum(first, second))

        def bind(v):
            w = self.follow(v)
            low = ramp(limb.long - 6, limb.long + 3, limb(v.astype(R))[:, 2]) * (1 if long else .5)
            return {k: x * (1 - low) for k, x in w.items()} | {'Elbow' + tag: low}
        if long:
            self.cast(whole, *around([limb.a, limb.b, fore.b], 7.5, 7.5, 7.5), .42, stuff, bind, sunned, name='sleeve' + tag)
        else:
            self.cast(cloth, *around([limb.a, limb.b], 7, 7, 7), .42, stuff, bind, sunned, name='sleeve' + tag)

    # Trousers.
    @cached_property
    def hose(self):
        made = {}
        for side in (NEAR, FAR):
            rows = [([limb.at(*x) for x in p], *rest) for limb, pulls in ((self.thigh[side], THIGH_PULLS), (self.shin[side], SHIN_PULLS)) for p, *rest in pulls]
            made[side] = Folds(lambda P, side=side: self.breeches(side, P), rows)
        return lambda side, P: self.breeches(side, P) - made[side](P) * ramp(91, 85, P[:, 2])

    def breeches(self, side, P):
        c = self.shin[side](P)
        lift = .5 - .35 * ramp(84, 91, P[:, 2])  # Flat under the skirt.
        d = smin(self.leg(side, P) - lift, smax(SLACK(c), np.maximum(-6 - c[:, 2], c[:, 2] - 37), 3.), 1.5)
        return smin(d, among(P, P[:, 2] > 76, self.torso) - lift, 2.)

    def panel(self, side, P):
        """A second layer over the knee. Negative inside its outline."""
        t, c = self.thigh[side](P), self.shin[side](P)
        down = np.where(P[:, 2] > self.s.knee[side][2], t[:, 2] - self.thigh[side].long, c[:, 2])
        out = np.where(P[:, 2] > self.s.knee[side][2], t[:, 0], c[:, 0])
        front = np.where(P[:, 2] > self.s.knee[side][2], t[:, 1], c[:, 1])
        return np.maximum(box(np.column_stack([out, down - .5]), (4.5, 8.5), 2.6), -front - .5)

    def trousers(self, side, stuff=TROUSERS):
        T, C, tag = self.thigh[side], self.shin[side], SIDE[side]

        def cloth(P):
            d = self.hose(side, P)
            t, c, e = T(P), C(P), self.panel(side, P)
            d = d - .34 * ramp(.2, -.2, e) + .14 * bell(e, -.85, .25)
            # A flat seam runs down the outside.
            y = np.where(P[:, 2] > self.s.knee[side][2], t[:, 1], c[:, 1])
            seam = np.where((np.where(P[:, 2] > self.s.knee[side][2], t[:, 0], c[:, 0]) > 2) & (e > 0), np.abs(y + .4), 9)
            d = d - .13 * ramp(.75, .5, seam)
            return np.maximum(d, np.maximum(-P[:, 0] * side, np.maximum(P[:, 2] - 101, c[:, 2] - 37)))

        def bind(v):
            w = joint(T, 'Leg' + tag, 'Leg' + tag + 'Shin')(v)
            hip = ramp(92, 104, v[:, 2]) * .8
            return {k: x * (1 - hip) for k, x in w.items()} | {'Body': hip}
        self.cast(cloth, *around([T.at(10, 0, 0) * arr(1, 1, 0) + arr(0, 0, 97), (0, 0, 97), T.b, C.at(0, 0, 37)], 7, 12, 7), .5, stuff, bind, trodden, name='trousers' + tag)

    # Boots.
    def boot(self, side, P):
        q, c = self.ground(side, P), self.shin[side](P)
        along = np.column_stack([q[:, 0] + .10 * ramp(4, 18, q[:, 1]) * 6, q[:, 2] - 2.6, q[:, 1]])
        last = smax(LAST(along), np.maximum(-7 - q[:, 1], q[:, 1] - 19.2), .5)
        shaft = smax(SHAFT(c), np.maximum(28 - c[:, 2], c[:, 2] - 46), 1.)
        # Soft leather: where the foot is wider than the last, it gives.
        foot = among(P, P[:, 2] < 16, lambda p: smin(self.leg(side, p), self.foot(side, p), 1.)) - .35
        return smin(smin(last, shaft, 2.2), foot, .8), q, c

    def shoe(self, side, stuff=LEATHER):
        C, tag = self.shin[side], SIDE[side]
        s, top = self.s, 33.5
        rows = [([C.at(*x) for x in p], *rest) for p, *rest in (
            ([(4.4, 0, 38.5), (1, 4.8, 40), (-4.4, 1, 38.5)], (.2, .6, .2), 1.0, .5),
            ([(4.4, 1.5, 42), (0, 5.4, 43), (-4.4, 1.5, 42)], (.2, .6, .2), 1.0, .5),
            ([(4, -2, 40), (0, -4.8, 41), (-4, -2, 40)], (.1, .45, .1), .9, .4))]
        folds = Folds(lambda P: self.boot(side, P)[0], rows)

        def upper(P):
            d, q, c = self.boot(side, P)
            d = d - folds(P)
            # Toe cap and heel piece are second layers.
            cap = 12.6 - .10 * q[:, 0] ** 2 - q[:, 1]
            back = q[:, 1] + 2.6 - .5 * q[:, 2] + 100 * (q[:, 2] > 7)
            d = d - .16 * np.maximum(ramp(.15, -.15, cap), ramp(.15, -.15, back))
            d = np.maximum(d, np.maximum(top - c[:, 2], .8 - q[:, 2]))
            d = np.maximum(d, -np.maximum(d + .7, c[:, 2] - top - 3))
            # The top is turned down, with a notch on the outside.
            shaft = SHAFT(c)
            low = 4.4 + .35 * np.sin(np.arctan2(c[:, 1], c[:, 0]) * 2) - np.maximum(0, 2.6 - 1.5 * np.abs(c[:, 1])) * (c[:, 0] > 0)
            flare = .5 + .09 * np.maximum(0, c[:, 2] - top)
            cuff = plate(shaft, np.maximum(c[:, 2] - top - low, top - .3 - c[:, 2]), flare, .75, .2)
            return np.minimum(d, np.minimum(cuff, rim(shaft, c[:, 2] - top, .15, .60)))

        def bind(v):
            w = ramp(8, 13, v[:, 2])
            return {'Leg' + tag + 'Foot': 1 - w, 'Leg' + tag + 'Shin': w}
        at, toe = self.sole[side][0], s.toe[side]
        self.cast(upper, *around([at - toe * 4, at + toe * 17, C.at(0, 0, top)], 7, 7, 3), .32, stuff, bind, scuffed, name='shoe' + tag)

        def ankle(P):
            d, q, c = self.boot(side, P)
            z = c[:, 2] - 41.2 + .22 * c[:, 1]
            return d, q, c, z

        def band(P):
            d, _, c, z = ankle(P)
            keep = np.maximum(np.abs(z) - 1.35, np.abs(c[:, 1] - 2.6) - .45 + 9 * (c[:, 0] < 0))
            return np.minimum(plate(d, np.abs(z) - .95, .45, .75, .18), plate(d, keep, .75, .75, .18))
        self.cast(band, C.at(0, .4, 41.2), (7.5, 7.5, 3.6), .26, HIDE, 'Leg' + tag + 'Shin', name='shoe strap' + tag)

        def clasp(P):
            d, _, c, z = ankle(P)
            u = np.column_stack([c[:, 1] - .3, z])
            ring = np.abs(box(u, (1.15, 1.4), .4)) - .24
            pin = np.maximum(np.abs(z) - .17, np.abs(u[:, 0]) - 1.15)
            return np.maximum(cmax(np.abs(d - .95) - .32, np.minimum(ring, pin), .14), -c[:, 0])
        self.cast(clasp, C.at(4.8, .3, 41.2), (2.6, 2.6, 2.6), .15, BRASS, 'Leg' + tag + 'Shin', name='shoe buckle' + tag)

        def tread(P):
            q = self.ground(side, P)
            along = np.column_stack([q[:, 0] + .10 * ramp(4, 18, q[:, 1]) * 6, np.full(len(q), -.1, R), q[:, 1]])
            foot_print = smax(LAST(along), np.maximum(-7 - q[:, 1], q[:, 1] - 19.2), .5) - .32
            sole = cmax(foot_print, np.abs(q[:, 2] - .95) - .55, .15)
            heel = cmax(cmax(foot_print, q[:, 1] + .6, .15), np.abs(q[:, 2] - .7) - .7, .15)
            ball = cmax(cmax(foot_print, 5.0 - q[:, 1], .5), np.abs(q[:, 2] - .7) - .7, .15)
            return np.minimum(sole, np.minimum(heel, ball))
        self.cast(tread, *around([at - toe * 4, at + toe * 17], 6, 6, 2.2), .28, HIDE, 'Leg' + tag + 'Foot', name='shoe sole' + tag)


class LegSection(Limb):
    """Put the knee and ankle landmarks of a loft at the joints of the posed leg."""
    def __init__(self, limb, long):
        super().__init__(limb.a, limb.b, limb.y, 1 if limb.x[0] > 0 else -1)
        self.girth[2] = self.long / long
        self.long = long

    def at(self, out, front, down):
        return super().at(out, front, down * self.girth[2])


class Traveler(Aspen):
    """Aspen in the hero rig. The company has its own stances and fitted armor."""
    def __init__(self, m, s, fine=1.):
        super().__init__(m, s, fine)
        self.thigh = {k: LegSection(limb, 45.) for k, limb in self.thigh.items()}
        self.shin = {k: LegSection(limb, 44.) for k, limb in self.shin.items()}

    @staticmethod
    def calf(t, across):
        """Let the inner head descend farther than the outer one.
        The trouser follows this same contour in its own leg frame."""
        inside = ramp(4., -4., across)
        swell = bell(t, .321 + .043 * (inside - .5), .236)
        # The calf sits slightly outside the shin in both the cloth and skin.
        shift = .49 * bell(t, .39, .304) * ramp(0., .18, t)
        return .166 * across * swell * ramp(-.01, .18, t) + shift

    @staticmethod
    def shoulders(points):
        """Fan the collar into the deltoid. Carry the change through
        the armhole and out across the sleeve, clear of the elbow."""
        x, y, z = points.T
        side = abs(x)
        reach = np.hypot(side - 15., z - 181.)
        shoulder = bell(reach, 4., 17.1) * ramp(10., 20., side) * ramp(145., 163., z)
        crest = bell(side, 7.5, 8.5) * ramp(168., 185., z) * ramp(197., 184., z) * ramp(16., 6., y)
        rounding = bell(side, 17.6, 7.8) * ramp(173., 184., z) * ramp(191., 186., z)
        width = 3.86 * shoulder + .5 * crest * ramp(2., 12., side) + .31 * rounding
        # Round the upper back from the ribs up to the base of the neck.
        blade = ramp(2., -8., y) * ramp(23., 12., side) * bell(z, 177., 16.)
        depth = y + .135 * shoulder * (y - 2.5) - 2.82 * blade
        return np.column_stack((x + np.sign(x) * width, depth, z + 3.12 * crest + .69 * rounding))

    @staticmethod
    def profile(points, cloth=False):
        """Shape the skin and shirt in the same open guard, before posing.
        The shirt already bridges the sternum and tucks inside the belt."""
        x, y, z = points.T
        side = abs(x)
        out = points.copy()
        # Lift the front over the ribs without raising the underarm seam.
        front = ramp(23., 14., side) * ramp(1., 13., y) * ramp(141., 154., z) * ramp(188., 161., z)
        arch = bell(z, 162., 13.5)
        out[:, 2] += 7.96 * front * (.9 + .1 * arch)
        out[:, 1] += .91 * front * arch
        out[:, 1] -= 2.33 * bell(z, 180., 7.5) * ramp(6., 15., y) * ramp(19., 9., side)
        out[:, 1] += 2.15 * bell(z, 151., 10.) * ramp(.4, 11., y) * ramp(21., 12., side)
        ribs = bell(z, 165., 11.) * ramp(3., 12., side) * ramp(23., 15., side)
        out[:, 0] *= 1. + .021 * ribs + .037 * bell(z, 156., 8.4) * ramp(22., 15., side)
        # The back of the hip starts to round above the pelvis. Blend it
        # into the thigh below and ease the small of the back into the ribs.
        back = ramp(2.6, -10.1, y) * ramp(27., 16., side)
        seat = bell(z, 125.8, 17.8) + .22 * bell(z, 104., 14.) + .065 * bell(z, 139., 16.)
        out[:, 1] += 1.28 * ramp(-2., 11., y) * ramp(26., 15., side) * bell(z, 118., 12.3)
        out[:, 1] -= 1.95 * bell(z, 128., 25.) * ramp(32., 26., side)
        contour = .61 + 1.31 * ramp(154., 143., z) if cloth else .61
        out[:, 1] -= contour * bell(z, 158., 22.) * ramp(1., -7., y) * ramp(22., 13., side)
        # Draw the lumbar curve between the shoulder blades and the
        # hip. Stop at the belt on the back panel of the shirt.
        hollow = 3.72 * bell(z, 152., 13.)
        if cloth:
            hollow *= ramp(144., 151., z)
        out[:, 1] += back * (hollow - 8.75 * seat)
        # Follow the natural curve under the ribs into the lower back.
        curve = bell(z, 150., 15.8) * ramp(21., 14., side)
        out[:, 1] += 1.42 * curve * (ramp(143., 151., z) if cloth else 1.)
        if cloth:
            # Leave ease for the upper chest. Take up slack below it while
            # keeping the waist free to turn underneath the strap.
            loose = .064 * bell(z, 167.5, 10.) + .068 * bell(z, 132., 9.)
            loose += .026 * bell(z, 149., 3.45) * ramp(1., 9., y)
            out[:, 0] *= 1. + loose * ramp(3., 12., side)
            out[:, 1] += 1.91 * ramp(7., 16., y) * bell(z, 165., 10.)
            drape = 1.10 + .95 * bell(side, 9., 6.8)
            out[:, 1] += drape * bell(out[:, 2], 159.55, 4.3) * ramp(5., 15., y)
            out[:, 1] += 3.45 * bell(z, 126., 11.) * ramp(16., 7., side) * ramp(1., 10., y)
            out[:, 1] -= .46 * ramp(138., 148., z) * ramp(161., 149., z) * ramp(3., 15., y)
            # Gather the back of the shirt under the belt. The band turns
            # with the chest while the coat below it follows the pelvis.
            flank = ramp(2., 10., abs(out[:, 0]))
            band = .115 * ramp(128., 138., z) * ramp(153., 144., z)
            hem = .15 * ramp(114., 125., z) * ramp(138., 127., z)
            tuck = band * (.42 + .58 * flank) + hem * (.20 + .80 * flank)
            out[:, :2] *= (1. - tuck * ramp(8., -3., out[:, 1]))[:, None]
            # Gather the lining behind the travel belt and stop it above
            # the hem of the shorter riding coat as the leg comes forward.
            level = out[:, 2]
            gather = ramp(122., 135., level) * ramp(154., 140., level)
            flank = ramp(4.8, 12., abs(out[:, 0]))
            out[:, 0] *= 1. - .24 * gather * (.10 + .90 * flank)
            out[:, 1] *= 1. - .16 * gather * (.02 + .98 * flank)
            out[:, 2] += .65 * np.maximum(125. - level, 0.)
        return out

    def before(self, a):
        # The chest wall stays continuous across the sternum. The collar sweeps
        # out and back toward the shoulder, above a shallow pectoral plane.
        pec = cord(a, [(.8, 5.6, 144.6), (5.1, 5.55, 145.5), (10.3, 2.4, 146.9)], [2.69, 3.28, 2.91], 0, 5)
        collar = cord(a, [(1.05, 7.12, 149.3), (5.3, 6.77, 150.), (8.7, 4.3, 150.7), (12.2, .42, 150.45)], [1.5, 1.38, 1.36, 1.35], 0, 5)
        root = egg(a, (7.6, 4.31, 140.), (5.45, 5.42, 8.86), turned(roll=12, yaw=-21))
        return smin(smin(pec, collar, 3.3), root, 3.14)

    @staticmethod
    def breast(q):
        # Two roots on the curved ribs. The upper part spreads toward the
        # armpit. The lower part rounds back into the ribs over a shorter arc.
        x, y, z = q.T
        upper = ramp(131.5, 146.5, z)
        dx = np.sqrt(x * x + .29) - 6.61 - .85 * upper
        up = z - 133.56
        width = np.where(dx < 0, 6.18, 6.80) * (1 - .09 * upper)
        high = np.where(up < 0, 6.53, 11.65)
        depth = y - 8.52 + 3.44 * upper + .134 * dx
        r = np.sqrt((dx / width) ** 2 + (depth / 7.46) ** 2 + (up / high) ** 2)
        return (r - 1) * 6.6

    def torso(self, P):
        # Join the paired forms last, so the broad blends at the shoulders
        # and the back cannot fill the plane between them.
        q = self.spine(P)
        z = q[:, 2]
        breast = among(q, (z > 121) & (z < 153) & (q[:, 1] > -4), self.breast)
        return smin(super().torso(P), breast, 1.66 + 2.27 * ramp(126.5, 141, z))

    def behind(self, a):
        blade = egg(a, (7., -4.12, 140.7), (5.15, 4.21, 9.23), turned(yaw=-18, roll=-14))
        back = egg(a, (3.95, -5.9, 136.7), (4.6, 3.12, 12.9), turned(roll=-9))
        ridge = cord(a, [(3.85, -5.58, 146.2), (8., -5.67, 147.6), (12.4, -2.55, 149.4)], [1.99, 1.75, 1.58], 0, 5)
        return smin(blade, smin(ridge, back, 3.4), 3.)

    NAVEL = 118.24

    @staticmethod
    def navel(q):
        """Shape and colour the folds together in the frame of the ribs."""
        x, y, z = q.T
        h = (z - Traveler.NAVEL) / 1.223
        u = x / .846 + .083 * h
        # The upper edge is rounder and wider than the lower end. Keep the
        # crest short so it cannot turn into a raised ring in a side light.
        cap = h + .112 * u + .245 * np.minimum((u / .81) ** 2, 3.)
        taper = .72 + .29 * ramp(-.82, .215, h)
        r = np.hypot((u + .039 * bell(h, -.26, .38)) / taper, (h - .023) / 1.05)
        base = bell(u, 0., 1.5) * bell(h, -.02, 1.45)
        heart = bell(u, .012 - .074 * h, .497) * bell(h, .112, .665)
        ridge = bell(u, -.008, .734) * bell(cap, .603, .241)
        hood = bell(u, 0., .653) * bell(cap, .274, .131)
        # A short crease passes over the small inner fold. The lower wall
        # returns to the surrounding skin over a much longer arc.
        wave = h + .065 + .414 * u
        lift = bell(u, -.154 + .09 * h, .259) * bell(wave, -.16, .284)
        line = bell(u, .023, .397) * bell(wave, .028, .106)
        lip = bell(u, -.233, .49) * bell(h - .264 * u, -.71, .236)
        end = bell(u, .035 - .083 * h, .198) * bell(h, -.489, .307)
        depth = .861 * (.112 * base + .249 * bell(r, 0., 1.) + .137 * heart + .046 * end)
        depth += .066 * hood + .062 * line - .063 * ridge - .121 * lift - .069 * lip
        front = ramp(3., 7., y)
        warmth = .16 * bell(r, 0., 1.39) + .071 * base
        shade = .841 * (.45 * bell(r, 0., .81) + .152 * heart + .261 * hood
                          + .177 * line - .212 * lift + .105 * end)
        light = 1.09 * (.58 * lip + .296 * lift + .246 * ridge)
        return depth * front, warmth * front, shade * front, light * front

    def furrows(self, a):
        x, y, z = a.T
        rib = .34 * bell(x, 7.5, 2.85) * bell(z, 126.4 - .18 * (x - 5.) ** 2, 3.5)
        belly = .47 * bell(x, 1.4, 5.96) * bell(z, 110.8, 6.2)
        # The crest rounds the side of the hip. Fade it into the back
        # before the lumbar plane rolls over the pelvis.
        flank = ramp(5.5, 12.5, x) * ramp(94., 110., z) * (.62 + .38 * ramp(-8., 3., y))
        front = ramp(2., 7., y)
        contour = .97 * bell(z, 106.2, 6.25) + .53 * bell(z, 113., 5.6) - .39 * bell(z, 121.3, 3.4)
        abdomen = .83 * bell(x, 1.25, 5.75) * bell(z, 111.5, 6.) - .29 * bell(x, 0., 5.) * bell(z, 120.5, 3.)
        pelvis = .31 * bell(x, 10., 2.9) * bell(z, 109. + .50 * (x - 9.), 2.5)
        return .74 * super().furrows(a) - ramp(2., 6.2, y) * (rib + belly) - contour * flank - front * (abdomen + pelvis)

    def seat(self, a):
        seat = egg(both(a, 1.75), (7.64, -4.92, 94.55), (9., 8.48, 10.7), turned(roll=5))
        lateral = egg(a, (12., -.8, 93.8), (6.16, 7.71, 13.91))
        oblique = egg(a, (7.4, .25, 107.2), (4.7, 6.46, 6.57))
        return smin(smin(seat, lateral, 4.1), oblique, 3.)

    def bare_foot(self, q):
        x, y, z = q.T
        heel = egg(q, (.12, -2.7, 3.85), (2.86, 3.66, 3.8))
        ankle = rod(q, (0., .08, 12.7), (.08, -.6, 5.5), 2.59, 2.66)
        # The lower leg supplies both ankle bones at different heights.
        instep = cord(q, [(-.24, .88, 7.6), (-.6, 5.43, 5.7), (-.8, 9.54, 3.39), (-.67, 13.1, 2.36)], [2.94, 2.38, 1.94, 1.34], .77, 5)
        side = cord(q, [(1.2, -1.4, 3.55), (1.69, 4.8, 2.97), (2.22, 9.55, 2.17), (1.92, 13., 1.64)], [2.1, 1.85, 1.6, 1.19], .77, 4)
        foot = smin(smin(heel, ankle, 1.9), smin(instep, side, 2.1), 1.83)
        foot = smin(foot, egg(q, (-.07, 10.85, 2.14), (4.20, 3.64, 1.94)), 1.74)
        for root, end, radius in [(-2.67, 16.75, 1.08), (-.68, 16.45, .85), (.86, 15.79, .73), (2.14, 14.94, .67), (3.25, 14.04, .58)]:
            toe = rod(q, (root * .95, 11.6, 1.98), (root * 1.055, end, radius + .33), radius * 1.15, radius)
            toe = smax(toe, z - 1.09 * radius - 1.11 - .34 * ramp(end, end - 1.55, y), .46)
            foot = smin(foot, toe, .145 + 1.17 * ramp(end - .7, 12., y))
        return smax(foot, .21 - z + .93 * bell(y, 5.3, 3.5) * ramp(2., -2., x), .61)

    @staticmethod
    def hanging(q):
        # Across the sternum the shirt spans the gap. At the sides and along
        # the lower curve, drape() lets the actual body carry the cloth.
        x, y, z = q.T
        taut = ramp(117., 135., z) * ramp(150., 137., z) * ramp(1., 8., y)
        return HANG(np.column_stack([x, y * (1 + .225 * taut), z]))
