"""Rowan: broad and strong, a warrior in his thirties. A big chest and heavy shoulders over
a solid waist, built by work and not for show.

The trunk is drawn once, upright, for the side at +X. `out` is away from the middle.
"""
from functools import cached_property

import numpy as np

from ..anatomy import FAR, NEAR, SIDE, joint
from ..figure import Stuff
from ..forge import (R, arr, ball, blend, border, box, cmax, cord, egg, fibre, length, norm, outline, ramp, rod, smax, smin, spline, strap,
                     turned)
from .base import LEATHER, SHIRT, TROUSERS, Physique
from .cloth import Folds, loft, settle
from .hands import SKIN

BRASS = Stuff(0xb08a4a, 0x8a6236, rough=.42, metal=.7, sky=.8, mottle=.2, deep=0x2a1712)
CORD = Stuff(0xb99c74, 0x9a7a58, rough=.9, mottle=.15, deep=0x2c1a18)
SOLES = Stuff(0x4a2f24, 0x35222a, rough=.8, mottle=.2, deep=0x120a10)

# The chest muscle from in front: down the breastbone, out along the ribs, up to the arm and back along the collar bone.
# It starts beyond the middle, because it is still thin there.
CHEST = spline([(-1.4, 153), (-1.6, 144), (.6, 137.2), (6.4, 133.4), (12, 133.0), (18, 136.4), (24, 141), (27, 150), (16, 158), (5, 159), (-1.4, 153)], 3)[:-1]
RIBS = (0, 4.9, 139.5), (20.4, 17.5, 21)

# The hang of the shirt where it does not touch him: height, half width, front, back.
HANG = spline([(84, 19.0, 11.6, -9.6), (90, 19.4, 12.8, -12.2), (97, 19.6, 14.4, -15.0), (104, 19.0, 15.4, -15.6), (107.5, 19.9, 17.2, -15.6),
               (111, 19.8, 18.2, -14.8), (116, 19.6, 19.4, -14.2), (121, 20.0, 20.8, -14.3), (127, 20.8, 22.6, -14.8), (134, 21.6, 24.6, -14.6),
               (139, 21.8, 25.7, -14.3), (143, 21.0, 25.4, -13.6), (146, 20.0, 24.4, -13.0), (150, 16.5, 21.6, -11.4), (154, 11, 15, -8.5), (157, 6, 8, -6)], 4)
GIRTH = ((90, 18.4, 15.5, -15.4), (120, 18.4, 15.5, -15.4))  # Under the belt.
NAPE = ((146, 17.6, 18.4, -7.2), (150, 17.0, 17.4, -7.0), (152, 15.0, 16.0, -7.7), (154, 13.0, 12.6, -8.4), (156, 10.8, 8.4, -9.4),
        (158, 9.0, 6.0, -9.8), (160, 7.8, 6.6, -9.1), (163, 7.5, 7.2, -8.4), (170, 7.4, 9.0, -7.0))  # The neck of the head we keep.
COLLAR = ((150, 10.6, 11.5, -9.6), (154, 10.4, 9.2, -10.9), (158, 10.0, 8.2, -11.3), (161, 9.6, 8.4, -11.1), (164, 9.8, 9.6, -11.3))

# Folds of the shirt in the upright trunk: points, heights, width, lean.
PULLS = [
    # Out of the armpits.
    ([(23.8, 9.6, 143), (19.7, 15.8, 138), (12.2, 21, 132.8), (4, 21.9, 130)], (1.0, 1.0, .6, 0), 3.2, .5),
    ([(22.4, 7.6, 136.5), (20.5, 11, 131), (16.5, 13.8, 122), (14.2, 13.2, 113)], (.5, 1.1, .8, .2), 3.2, .5),
    ([(-24.4, 9.6, 147), (-20.3, 17, 142.4), (-14, 22.8, 138.6)], (1.0, .8, 0), 2.6, -.5),
    ([(-22.6, 9, 137.5), (-20.2, 12.1, 133), (-17.5, 13.5, 125)], (.5, 1.0, 0), 3.0, -.5),
    # The waist turns, so the slack of the belly falls from the near side of the chest to the far side of the belt.
    ([(-8, 23, 135.5), (-4, 19.8, 126), (2.5, 17.5, 116), (7, 16.2, 106.5)], (0, .8, 1.1, 1.2), 3.8, .5),
    ([(-15, 17.5, 130), (-12, 17, 121), (-6.5, 16.8, 112.5), (-4, 16.2, 106.5)], (0, .9, 1.2, 1.1), 3.4, .5),
    ([(1.7, 24.3, 146.3), (7.3, 25.8, 143.3), (12.6, 23.7, 143.8)], (.6, .6, 0), 2.4, .5),
    # Gathers above the belt, and the short far flank where the cloth stacks.
    ([(1.5, 16.6, 106.5), (1, 17.2, 110), (-1.5, 17.3, 114)], (1.2, .9, 0), 2.0, -.5),
    ([(12.5, 14, 106.5), (11.5, 15.8, 111), (11.5, 16.4, 118)], (1.2, 1.1, 0), 2.6, -.5),
    ([(-10.5, 15.2, 106.5), (-10.5, 16, 109.5), (-12.5, 15.4, 113)], (1.2, .9, 0), 2.0, .5),
    ([(-17.5, 9.5, 106.5), (-19, 8, 113), (-21.4, 5, 123), (-22.4, 3, 133)], (1.0, 1.1, .8, 0), 3.0, .5),
    ([(13.5, 15, 112.5), (18.8, 7, 109.5), (20, -3, 111.5)], (.2, 1.2, .3), 2.0, -.5),
    ([(15.5, 14, 119), (20, 4, 114.8), (19.5, -7, 117.5)], (0, 1.0, .2), 2.4, -.5),
    # Back: across between the shoulder blades, off them to the belt, and the gathers there.
    ([(21.7, -11.3, 145), (13.8, -14.3, 141.6), (3, -15.5, 143)], (1.0, 1.0, 0), 3.0, -.5),
    ([(-22, -10.5, 142.5), (-14.7, -13.7, 138.1), (-9, -15.5, 137.5)], (1.0, .9, 0), 2.6, .5),
    ([(21.7, -7.8, 136), (17.4, -10.8, 130), (11.5, -13.5, 121), (4, -15, 109)], (.9, 1.2, 1.0, 1.0), 3.8, -.5),
    ([(-22.5, -7.6, 135.5), (-18.6, -9.7, 129), (-15.4, -11.2, 121)], (.9, 1.1, 0), 3.0, .5),
    ([(-10, -15, 131), (-7.5, -15.3, 121), (-7, -15, 106.5)], (0, 1.0, 1.2), 3.4, .5),
    ([(1, -15.2, 116), (0, -15.2, 111), (-1.5, -15, 106.5)], (0, 1.0, 1.2), 2.2, -.5),
    ([(16.5, -10.5, 120), (15.5, -11.5, 112), (12.5, -13, 106.5)], (0, 1.0, 1.2), 2.8, .5),
    ([(-14.5, -12, 113), (-14.5, -12, 110), (-13, -13, 106.5)], (0, .9, 1.1), 1.9, -.5),
    # The skirt falls from the belt in pipes that open toward the hem.
    ([(6, 15.3, 102.5), (7.5, 14.6, 95), (9.5, 13, 84)], (.5, .9, 1.3), 3.4, .5),
    ([(-1.5, 15.5, 102.5), (-1.8, 15, 97), (-1.5, 14, 90)], (.9, .8, 0), 2.0, -.5),
    ([(-7.5, 15, 102.5), (-8.5, 14.6, 95), (-8, 13, 84)], (.5, .9, 1.3), 3.2, -.5),
    ([(14.8, 11.5, 102.5), (16.5, 10.5, 96), (17, 9, 87)], (.8, .9, 1.0), 2.4, .5),
    ([(-15.5, 10.5, 102.5), (-17.4, 9.4, 95), (-19.6, 8.6, 86.5)], (.6, 1.0, 1.2), 3.0, -.5),
    ([(19, -2, 102.5), (20.5, -3.5, 96), (20.5, -6, 88)], (.5, .9, 1.1), 2.8, -.5),
    ([(-19, -3, 102.5), (-20.5, -4, 97), (-21, -4, 91)], (.8, .8, .2), 2.2, .5),
    ([(2.5, -15, 102.5), (3, -16.6, 95), (5.5, -11.8, 84.5)], (.5, .8, .6), 3.4, .5),
    ([(-4, -15, 102.5), (-4.5, -16.5, 97), (-4.5, -16, 91)], (.9, .8, 0), 2.2, -.5),
    ([(-11, -13, 102.5), (-12.5, -15.6, 95), (-11.4, -11.4, 84.5)], (.5, .8, .6), 3.2, -.5),
    ([(11.5, -12.5, 102.5), (14.3, -14.8, 95.3), (15.6, -11.1, 86)], (.6, 1.0, 1.2), 3.0, .5)]

# The trouser leg between thigh, knee, calf and boot: down the bone, out, front, radius.
FALL = (((6, .3, .4, 8.2), (13, .2, .6, 8.3), (25, 0, .4, 7.5), (37, -.2, .1, 6.5), (47, -.2, .1, 5.9)),
        ((-2, -.2, .1, 5.9), (6, .1, -.7, 6.6), (13, .1, -1.0, 7.1), (22, 0, -.5, 6.7), (27, 0, 0, 6.7), (31.5, 0, 0, 7.5), (36, 0, 0, 6.8)))
# Folds of the trousers, on the thigh (1) or on the shin (0): out, front and down.
RUMPLES = {
    NEAR: [(1, [(-7.5, 4, 8), (-2, 9, 12), (6, 7.5, 17)], (.8, .9, 0), 2.7, .55),
           (1, [(-8, 1, 13), (-4, 8, 20), (2, 9, 28)], (.8, .8, 0), 2.6, .55),
           (1, [(-7.8, 1, 22), (-7, 4, 28.5), (-4.5, 7, 35)], (0, .8, .2), 2.3, .55),
           (1, [(6.5, 4, 35), (2, 8, 39.5), (-5, 6, 39)], (.2, .6, 0), 1.9, -.55),
           (0, [(4.5, 6, 3), (7, 1, 7), (5, -6, 13)], (.4, 1.0, .3), 2.4, .55),
           (0, [(-4.5, 6, 4), (-7, .5, 9), (-4, -7, 15)], (.4, 1.0, .3), 2.4, -.55),
           (0, [(7, -3, -2), (1, -8, 1.5), (-6, -4, -1)], (.5, 1.1, .5), 2.0, .55),
           (0, [(7, -3, 4), (0, -8, 6.5), (-6.5, -4, 5)], (.4, .9, .4), 2.0, .55),
           (0, [(1, 7.5, 10), (-1.5, 7, 18), (-5, 4, 25)], (.5, .9, .3), 2.8, .55),
           (0, [(-6.5, 1, 23), (-1, 7, 26.5), (5.5, 4, 24)], (.3, 1.0, .2), 2.2, -.55),
           (0, [(6.5, 3, 27), (0, 7, 30.5), (-6, 2.5, 29)], (.3, 1.2, .3), 2.0, -.55),
           (0, [(6.5, 0, 22), (2, -7, 26), (-5, -5, 23.5)], (.3, 1.0, .2), 2.2, .55),
           (0, [(5.5, -5, 28), (-1, -7, 31), (-6.5, -1, 30)], (.3, 1.1, .4), 2.0, .55),
           (1, [(-6.5, -6, 15), (0, -10, 18.5), (7, -6, 17)], (.4, .9, .2), 2.4, .55),
           (1, [(7.5, -3, 24), (4.5, -7.5, 33), (0, -7.5, 41)], (.1, .8, .5), 2.4, -.55)],
    FAR: [(1, [(-7.5, 4, 9), (-1, 9.5, 11), (7, 7, 13)], (.8, .8, 0), 2.7, -.55),
          (1, [(-8, 1, 14), (-3, 8.5, 19), (4, 9, 24)], (.8, .9, 0), 2.6, -.55),
          (1, [(8, 3, 22), (5, 7.5, 30), (0, 8.5, 37)], (.2, .8, .2), 2.6, .55),
          (1, [(-6.5, 4, 36), (-1, 8, 40), (5, 6, 39)], (.2, .6, 0), 1.9, .55),
          (0, [(4.5, 6, 4), (7, .5, 9), (4, -7, 16)], (.4, 1.0, .3), 2.4, -.55),
          (0, [(-4.5, 6, 3), (-7, 1, 7), (-5, -6, 12)], (.4, .9, .3), 2.3, .55),
          (0, [(6.5, -3, -1), (0, -8, 2), (-6, -4, -2)], (.5, 1.1, .5), 2.0, -.55),
          (0, [(6, -4, 5), (-1, -8, 7), (-6.5, -3, 4.5)], (.4, .9, .4), 2.0, -.55),
          (0, [(-1, 7.5, 9), (2, 7, 17), (5.5, 3.5, 24)], (.5, .9, .3), 2.8, -.55),
          (0, [(6.5, 1, 24), (1, 7, 27), (-5.5, 4, 25)], (.3, 1.0, .2), 2.2, .55),
          (0, [(-6.5, 2, 28), (0, 7, 31), (6, 3, 29)], (.3, 1.2, .3), 2.0, .55),
          (0, [(-6.5, 0, 21), (-1, -7, 25), (5.5, -5, 23)], (.3, 1.0, .2), 2.2, -.55),
          (0, [(-5.5, -5, 27.5), (1, -7, 30.5), (6.5, -1, 29.5)], (.3, 1.1, .4), 2.0, -.55),
          (1, [(-6.5, -6, 14), (0, -10, 17), (7.5, -5, 14.5)], (.4, .9, .2), 2.4, -.55),
          (1, [(7.5, -4, 19), (3, -9, 25), (-4, -8, 31)], (.3, .9, .1), 2.8, -.55),
          (1, [(-7, -4, 30), (-3, -7.5, 37), (3, -7, 42)], (.2, .8, .4), 2.2, .55)]}

# Creases of a boot where the foot bends: out, toward the toes, up from the ground.
SCUFFS = [([(4.5, 2, 7), (0, 6.5, 9.5), (-4.5, 2, 7.5)], (.2, .6, .2), 1.1, .3),
          ([(4.6, 0, 9.5), (0, 5.4, 12), (-4.6, 0, 10)], (.2, .6, .2), 1.1, .3),
          ([(4.4, 10, 3.5), (0, 11.5, 6), (-4.4, 11.5, 3.5)], (.1, .45, .1), 1.0, -.3),
          ([(5.5, -2, 11), (1, -6.5, 10), (-4.5, -4, 11)], (.2, .7, .2), 1.3, .3),
          ([(-5.5, 1, 13), (-1, 5.5, 14), (4.5, 3.5, 12.5)], (.2, .7, .2), 1.3, -.3)]
# The sole from above: out and toward the toes. The big toe leads and the arch is on the inside.
SOLE = spline([(0, -7.6), (3.2, -6.0), (3.9, -2), (4.2, 4), (5.0, 11), (4.3, 17.2), (1.6, 21.8), (-1.6, 23.2), (-4.2, 20.0), (-4.8, 14), (-3.6, 7),
               (-3.3, 0), (-3.6, -4.5), (-2.4, -7.0), (0, -7.6)], 3)[:-1]

# Folds of a sleeve: out, front and down the upper arm.
CREASES = {
    NEAR: [([(-2.8, 7.9, 8.2), (.4, 8.2, 9.6), (4.6, 5.6, 13), (7.4, 1, 16)], (.4, 1.1, .7, 0), 2.6, .55),
           ([(-3.8, 7.3, 14.2), (-.6, 7.7, 16.4), (4.8, 5.2, 20.5)], (.5, 1.2, .7), 2.4, .55),
           ([(-4.6, -8, 8), (-1, -7.7, 11), (5.5, -5.9, 16), (7.5, 0, 19)], (1.0, 1.1, .8, .2), 2.6, -.55),
           ([(-6, -5.7, 14.5), (0, -7.5, 19), (6, -4, 21.5)], (.7, 1.1, .7), 2.2, -.55)],
    FAR: [([(-2.6, 8.2, 6.6), (.5, 8.6, 7.6), (4, 6.2, 10), (7.5, 2, 12)], (.4, 1.0, .6, 0), 2.4, -.55),
          ([(-3.8, 7.4, 12.4), (-.7, 8.3, 13.7), (4.5, 5.5, 17.5), (7.5, 0, 20)], (.5, 1.2, .9, .3), 2.6, -.55),
          ([(-5, 5, 18), (0, 7.5, 21), (5, 5, 22)], (.5, .9, .5), 1.9, -.5),
          ([(-4.6, -8.2, 8.2), (-1, -7.6, 10), (5.6, -6.1, 14.6)], (1.0, 1.1, 0), 2.6, .55),
          ([(-6.3, -6.3, 13.8), (0, -7.6, 17), (6, -4, 20.5)], (.7, 1.2, .6), 2.4, .55)]}

# In a long sleeve, above the elbow (1) and on the forearm (0).
BENDS = [(1, [(-6, 2, 24), (0, 6.5, 26.5), (6, 3, 24.5)], (.3, 1.1, .3), 2.0, .5),
         (0, [(-6, 3, 2.5), (0, 6.5, 4), (6, 2, 7)], (.4, 1.1, .2), 2.0, -.5),
         (0, [(6, -1, 6), (4, 5, 11), (-3.5, 5, 17)], (.7, .9, 0), 2.4, .5),
         (0, [(-6, -1, 9), (-2, -6.5, 14), (4, -5, 20)], (.6, 1.0, .2), 2.4, .5),
         (0, [(-5.5, 1, 18.5), (0, 5.5, 20.5), (5, 1, 19)], (.3, .9, .3), 1.8, -.5)]


def within(P, guard, shape, slack=6.):
    """Work out a costly shape only near it. `guard` encloses it, so its distance is never too long."""
    out = guard.copy()
    hit = guard < slack
    if hit.any():
        out[hit] = shape(P[hit])
    return out


def strand(k, kind, points, radii, *rest):
    """A muscle, how softly it joins the others, and a bar around it. Around a flat one it is a
    ball, because the distance to that is only exact close by."""
    p, r = np.asarray(points, R), np.asarray(radii, R)
    mid = (p.min(0) + p.max(0)) / 2
    a, b = (p[0], p[-1]) if kind is cord else (mid, mid)
    bar = a, b, float((rod(p, a, b, 0) + r).max()) + .5
    # Three steps between two points are enough in the trunk, where everything is broad.
    more = {} if kind is egg else {'n': 3}
    return k, bar, lambda q: kind(q, points, radii, *rest, **more)


def lay(d, q, strands):
    """Join muscles to a form, each only where it can reach the surface."""
    for k, bar, shape in strands:
        hit = np.flatnonzero((d > -8) & (rod(q, *bar) < d + k))
        if len(hit):
            d[hit] = smin(d[hit], shape(q[hit]), k)
    return d


class Rowan(Physique):
    def __init__(self, m, s, fine=1.):
        super().__init__(m, s, fine)
        # The foot stands flat, whatever the shin does: outward, toward the toes, up from the ground.
        self.tread = {}
        for side in (NEAR, FAR):
            f = s.toe[side]
            self.tread[side] = np.column_stack([arr(f[1], -f[0], 0) * side, f, (0, 0, 1)]).astype(R)
        self.muscles = {side: self.trunk_muscles(side) for side in (NEAR, FAR)}

    # Spaces.
    def lean(self, P):
        """The trunk stood upright. The turn of the hips fades into the turn of the chest."""
        w = ramp(102, 126, P[:, 2:3])
        return self.s.hips(P) * (1 - w) + self.s.chest(P) * w

    def stand(self, q):
        """Back from there into space."""
        q = np.asarray(q, R)
        w = ramp(102, 126, q[:, 2:3])
        return (self.s.hips.carry(q) * (1 - w) + self.s.chest.carry(q) * w).astype(R)

    def step(self, side, P):
        """Out, toward the toes and up, from the ground under the ankle."""
        a = self.s.ankle[side]
        return (P - arr(a[0], a[1], 0)) @ self.tread[side]

    # Forms.
    def torso(self, P):
        q = self.lean(P)
        return within(q, egg(q, (0, 2, 122), (33, 25, 48)), self.trunk)

    def trunk(self, q):
        # Rib cage, belly and pelvis are the three masses. The rest is laid over them.
        ribs = egg(q, *RIBS)
        d = blend(6, ribs, egg(q, (0, 1.3, 113), (16.8, 13.4, 22)), egg(q, (0, -.4, 98), (17.2, 12.2, 13)))
        d = smin(d, cord(q, [(0, -7.0, 100), (0, -7.6, 114), (0, -8.2, 128), (0, -8.6, 144)], (3.6, 3.7, 3.9, 3.8)), 3)
        d = smin(d, blend(3, rod(q, (0, -1.6, 150), (0, -.6, 166), 7.6, 6.8), egg(q, (0, -4.8, 151), (11, 6.9, 10))), 3)
        for side in (NEAR, FAR):
            hit = np.flatnonzero(q[:, 0] * side > -5)
            u, e = q[hit] * arr(side, 1, 1), lay(d[hit], q[hit] * arr(side, 1, 1), self.muscles[side])
            # Chest: a fan on the ribs, heaviest along its lower edge, that gathers into the arm.
            front = np.flatnonzero((u[:, 1] > 2) & (u[:, 2] > 128) & (u[:, 2] < 158) & (np.abs(e) < 9))
            v = u[front]
            fan = ramp(1.2, -7.4, outline(v[:, ::2], CHEST)) * ramp(157, 148, v[:, 2]) * ramp(2, 7, v[:, 1])
            e[front] = smin(e[front], ribs[hit][front] + 1.6 - (4.7 + 1.2 * ramp(150, 138, v[:, 2])) * fan, 1.6)
            d[hit] = e
        # The line down the middle of the belly.
        return d + .3 * np.exp(-(q[:, 0] / 1.7) ** 2) * ramp(98, 108, q[:, 2]) * ramp(134, 128, q[:, 2]) * (q[:, 1] > 0)

    def trunk_muscles(self, side):
        limb = self.s.upper[side]

        def arm(*p):
            return self.lean(limb.at(*p)[None])[0] * arr(side, 1, 1)
        return [
            strand(3, cord, [(7, .5, 150.5), (19.5, -1.4, 150.0)], (7.0, 5.6)),
            # Belly: two long cords, the arch of the ribs above them, the flank that rests on the hip bone.
            strand(3, strap, [(4.2, 16.0, 131), (4.4, 14.0, 119), (3.9, 11.9, 107), (2.2, 9.4, 94)], (4.2, 4.5, 4.2, 2.6), .5, (.12, 1, .1), 1.5),
            strand(4, cord, [(3.0, 17.0, 133), (8.4, 15.2, 128), (13.4, 11.0, 124), (17.0, 5.2, 122.5)], (1.2, 1.8, 2.0, 1.4)),
            strand(3, strap, [(18.2, 6.0, 127), (15.6, 5.2, 117), (14.2, 2.6, 109.5)], (4.8, 6.2, 4.8), .5, (1, .35, 0), 1.5),
            strand(3, cord, [(13.4, 7.0, 104), (15.4, 3.6, 105.6), (15.4, -2, 106.6), (9, -8.6, 106)], (1.4, 1.9, 1.8, 1.4)),
            # Back: the two cords beside the spine, then the great sheets over them.
            strand(1.8, cord, [(3.4, -8.8, 98), (3.6, -9.2, 112), (4.0, -10.0, 126), (3.6, -10.6, 142)], (3.2, 3.5, 3.3, 2.6)),
            strand(2.6, strap, [(5.4, -8.4, 111), (13.2, -6.4, 123), (19.6, -3.4, 135), (21.8, -2.2, 143), arm(-3.6, -1.0, 7)],
                   (4.0, 7.0, 7.6, 6.0, 2.6), .5, (.75, -1, 0), .8),
            strand(4, egg, [(11.2, -6.2, 143.0)], (8.8, 7.4, 11.0), turned(yaw=-24)),
            strand(1.6, strap, [(9.4, -11.6, 143.0), (15.6, -8.4, 146), arm(.6, -4.2, 3)], (4.6, 4.4, 2.8), .6, (.45, -1, 0), 1.),
            strand(4, strap, [(10.8, -9.6, 135.0), (17.4, -7.6, 140), arm(-3.4, -2.8, 6)], (3.6, 4.0, 2.6), .5, (.5, -1, -.2), 1.),
            strand(3, strap, [(1.4, -10.8, 125), (4.6, -11.8, 137), (9.0, -11.6, 149), (16, -7.2, 153.6)], (1.8, 4.6, 5.0, 3.0), .42, (.18, -1, .12), 1.),
            strand(2.6, cord, [(3.4, -4.2, 164), (7.6, -4.0, 156.8), (13.5, -3.0, 154.6), (20, -1.8, 153.8)], (3.2, 3.9, 3.8, 3.3)),
            # The hollow under the collar bone is shallow on somebody this strong.
            strand(3, egg, [(15.5, 5.0, 150.5)], (7.5, 6.5, 6.0)),
            strand(3, strap, [(13.4, 16.6, 144.6), (18.4, 12.0, 146.4), arm(-.6, 4.0, 8.0)], (6.5, 6.5, 3.5), .55, (.6, 1, .16), 1.5),
            strand(2.4, cord, [(1.6, 13.4, 154.0), (6.5, 13.2, 155.2), (13, 8.6, 156.6), (19.8, 1.8, 156.6)], (1.5, 1.2, 1.0, 1.2)),
            # Seat: the broad muscle runs from the sacrum down and out to the thigh bone.
            strand(2.4, strap, [(4.6, -8.6, 102.5), (8.4, -9.2, 96), (12.8, -5.4, 89.5)], (5.7, 7.6, 5.9), .70, (.3, -1, 0), 3.),
            strand(3, egg, [(12.8, -1.0, 101)], (5.4, 8.0, 8.0))]

    def upper(self, side, P):
        limb, fore = self.s.upper[side], self.s.fore[side]
        q = limb(P)

        def shape(P):
            q, f = limb(P), fore(P)
            long = limb.long
            d = fibre(q, [(-1, 0, 0, 4.6), (12, 0, 0, 4.6), (22, 0, 0, 4.2), (long, 0, 0, 4.0)])
            # Biceps in front, the brachialis beneath it, the three heads of the triceps behind.
            d = smin(d, fibre(q, [(4, -1.2, 2.0, 1.6), (12, -.8, 2.9, 3.5), (18, -.5, 3.1, 3.9), (24, -.2, 2.7, 2.9), (30, 0, 1.6, 1.0)]), 1.)
            d = smin(d, fibre(q, [(13, 3.0, .8, 1.2), (20, 3.4, .8, 2.3), (29, 2.8, .6, 1.4)]), 1.2)
            d = smin(d, fibre(q, [(2, -2.0, -2.6, 1.8), (12, -2.4, -3.4, 3.7), (18, -1.7, -3.4, 3.3), (28, -.4, -3.0, 1.2)]), 1.2)
            d = smin(d, fibre(q, [(6, 2.6, -2.2, 2.0), (12.5, 2.8, -2.9, 3.5), (18, 2.2, -3.2, 2.8), (28, .4, -3.0, 1.2)]), 1.2)
            # Deltoid: front, side and rear, all to one point between biceps and triceps.
            d = smin(d, blend(1.7, fibre(q, [(-5, 1.6, 3.4, 2.2), (1, 2.6, 4.0, 3.6), (7, 3.7, 3.2, 3.2), (12, 4.2, 1.6, 2.1), (17, 3.9, .4, .6)]),
                              fibre(q, [(-5, 2.6, 0, 2.4), (1, 4.0, 0, 4.0), (7, 4.7, 0, 3.7), (12, 4.6, .2, 2.4), (17, 3.9, .4, .6)]),
                              fibre(q, [(-4, 1.2, -3.4, 2.2), (2, 2.4, -3.8, 3.5), (8, 3.6, -3.0, 3.0), (12, 4.2, -1.4, 2.0), (17, 3.9, .2, .6)])), 1.1)
            # The elbow: two knobs and the point between them, then the start of the forearm.
            d = smin(d, fibre(f, [(-1, 0, 0, 3.6), (3, 0, 0, 4.7), (9, 0, 0, 4.9)]), 2.2)
            d = smin(d, blend(1., egg(q, (-3.6, -.6, long - .8), (1.4, 1.5, 1.9)), egg(q, (3.4, -.6, long - .4), (1.4, 1.6, 2.0))), 1.4)
            d = smin(d, rod(q, (0, -2.6, long - 4), (0, -3.6, long + .2), 1.2, 1.45), 1.2)
            return smax(d, f[:, 2] - 5.5, .8)
        return within(P, rod(q, (1, 0, -2), (0, 0, limb.long + 4), 9.5, 7.5), shape)

    def leg(self, side, P):
        thigh, shin = self.s.thigh[side], self.s.shin[side]
        guard = np.minimum(rod(P, thigh.a, thigh.b, 14.5, 9.5), rod(P, shin.a, shin.b, 10, 7))
        return within(P, guard, lambda P: self.limb(side, thigh(P), shin(P)))

    def limb(self, side, q, k):
        """q runs down the thigh and k down the shin."""
        long, low = self.s.thigh[side].long, self.s.shin[side].long
        d = smin(fibre(q, [(0, 0, 0, 7.6), (20, 0, 0, 6.8), (38, 0, 0, 5.2), (long, 0, 0, 5.0)]),
                 fibre(k, [(0, 0, 0, 5.0), (12, 0, 0, 4.8), (28, 0, 0, 3.5), (low, 0, 0, 3.2)]), 2.5)
        # Inside of the thigh, then the two hamstrings that open around the back of the knee.
        d = smin(d, fibre(q, [(0, -4.0, -.6, 4.6), (13, -3.6, -.8, 4.9), (32, -2.4, -.8, 2.4)]), 2.)
        d = smin(d, fibre(q, [(4, 2.6, -4.4, 3.4), (20, 3.1, -4.6, 4.5), (35, 3.7, -3.6, 2.6), (long + 3, 4.3, -2.6, 1.0)]), 1.3)
        d = smin(d, fibre(q, [(4, -2.4, -4.4, 3.4), (22, -2.4, -4.3, 4.3), (36, -3.5, -3.4, 2.4), (long + 3, -4.0, -2.6, 1.0)]), 1.3)
        # Quadriceps: the outer head sits high, the inner one ends low in a teardrop.
        d = smin(d, fibre(q, [(2, 3.8, 1.4, 3.6), (17, 5.0, 2.4, 4.9), (30, 4.4, 2.9, 3.9), (42, 2.2, 3.4, 1.2)]), 1.2)
        d = smin(d, fibre(q, [(16, -1.8, 3.0, 2.0), (29, -3.6, 2.8, 3.7), (36.5, -4.0, 3.0, 3.9), (43.5, -2.0, 3.4, 1.2)]), 1.1)
        d = smin(d, fibre(q, [(0, .8, 3.8, 3.0), (16, .6, 5.0, 4.2), (30, .2, 4.6, 3.1), (42, 0, 4.4, 1.3)]), 1.1)
        # Kneecap, the cord and the pads below it, and the knobs at both sides.
        d = smin(d, blend(1.6, egg(k, (3.8, .2, -.8), (2.4, 3.8, 4.4)), egg(k, (-4.0, .2, -.6), (2.5, 4.0, 4.6))), 2.)
        d = smin(d, egg(k, (0, 4.2, -1.4), (3.2, 2.2, 3.7)), 1.5)
        d = smin(d, fibre(k, [(0, 0, 4.4, 1.6), (4, 0, 4.1, 1.5), (8.5, -.2, 3.5, 1.4), (14, -.4, 2.4, .8)]), 1.5)
        # The blade of the shin with the muscle on its outer side.
        d = smin(d, fibre(k, [(4, -.3, 3.0, 1.4), (18, -.9, 3.0, 1.1), (32, -1.4, 2.2, 1.0), (low - 2, -1.7, 1.4, 1.2)]), 1.4)
        d = smin(d, fibre(k, [(3, 2.1, 1.8, 1.8), (13, 2.3, 2.2, 2.9), (25, 1.3, 1.9, 2.0), (low - 3, .2, 1.8, .9)]), 1.)
        d = smin(d, fibre(k, [(1, 4.0, 0, 1.5), (13, 4.0, -.2, 2.6), (27, 3.1, -.8, 1.7), (low - 1, 2.6, -1.4, .9)]), 1.)
        # Calf: the inner head hangs lower than the outer one. Below them the tendon to the heel.
        d = smin(d, fibre(k, [(10, 0, -2.2, 4.0), (22, 0, -2.6, 3.8), (31, 0, -2.3, 2.4), (low - 1, 0, -1.2, 1.4)]), 1.8)
        d = smin(d, fibre(k, [(-3, 2.6, -2.4, 1.8), (8.5, 3.4, -3.3, 4.6), (15, 2.8, -3.6, 3.6), (22, 1.6, -3.4, 1.2)]), 1.2)
        d = smin(d, fibre(k, [(-3, -2.6, -2.4, 1.8), (11, -3.2, -3.4, 4.8), (18.5, -2.4, -3.7, 3.7), (27, -1.0, -3.4, 1.2)]), 1.2)
        d = smin(d, fibre(k, [(22, 0, -3.2, 1.6), (34, 0, -3.8, 1.0), (low + 2, 0, -4.4, 1.4)]), 1.4)
        # Ankle bones, the inner one higher.
        d = smin(d, egg(k, (-3.0, .8, low - 1.4), (1.5, 1.7, 2.0)), 1.2)
        return smin(d, egg(k, (2.8, -.6, low + .6), (1.5, 1.6, 2.2)), 1.2)

    def foot(self, side, P):
        q = self.step(side, P)
        guard = rod(q, (0, -2, 4), (0, 19, 3), 7.5, 6.5)
        return within(q, guard, self.sole)

    def sole(self, q):
        """A bare foot, flat on the ground at z = 0."""
        d = blend(2.4, egg(q, (0, -3.6, 3.8), (3.5, 4.4, 4.3)), rod(q, (0, .2, 9.4), (0, 1, 7), 3.6, 3.8))
        d = smin(d, cord(q, [(-.4, 2, 6.6), (-.8, 7.5, 5.0), (-1.2, 14, 2.9)], (3.3, 2.7, 1.9)), 2.)
        d = smin(d, cord(q, [(2.0, -1, 1.8), (3.0, 7, 1.8), (3.2, 13.5, 1.6)], (2.0, 2.0, 1.7)), 2.)
        d = smin(d, egg(q, (-.2, 13.4, 2.0), (4.9, 4.2, 2.2)), 2.)
        d = smin(d, egg(q, (-3.4, 13.4, 2.1), (2.0, 2.7, 2.1)), 1.2)
        for x, y, r in ((-2.9, 20.6, 1.5), (-.5, 20.6, 1.1), (1.2, 19.6, 1.05), (2.7, 18.2, 1.0), (4.0, 16.6, .95)):
            d = smin(d, rod(q, (x * .9, 14.5, 1.8), (x, y, r), r * 1.15, r), .5)
        return smax(d, -q[:, 2], .5)

    # Garments.
    @cached_property
    def folds(self):
        rows = [(self.stand(points), *rest) for points, *rest in PULLS]
        for side in (NEAR, FAR):
            rows += [([self.s.upper[side].at(*p) for p in points], *rest) for points, *rest in CREASES[side]]
        return Folds(lambda P: self.drape(P)[0], rows)

    def linen(self, P, sides=(NEAR, FAR)):
        """The shirt with its sleeves as one cloth, so that a seam has the same shape on both
        sides. Comes with the armhole of each side, negative in the sleeve."""
        d, holes = self.drape(P, sides)
        near = np.flatnonzero(np.abs(d) < 3.5)
        # The belt presses the folds flat.
        z = self.lean(P[near])
        d[near] -= self.folds(P[near]) * ramp(1.7, 3.4, np.abs(z[:, 2] - 104.5 + .05 * z[:, 1]))
        return d, holes

    def drape(self, P, sides=(NEAR, FAR)):
        """The same without a fold. It hangs from chest and shoulder blades, is held by the belt and falls over the hips."""
        trunk = d = self.hang(P)
        holes = {}
        for side in sides:
            arm = self.draped_arm(side, P)
            d = smin(d, arm, 3)
            holes[side] = smax((3.4 - self.s.upper[side](P)[:, 2]) * .9, (arm - trunk) * .6, 2)
        return d, holes

    def hang(self, P):
        q = self.lean(P)
        # No cloth is ever quite even.
        turn, z = np.arctan2(q[:, 0], q[:, 1] - 2), q[:, 2]
        swell = .30 * np.sin(z * .31 + 2 * turn) * np.sin(3 * turn - z * .12) + .16 * np.sin(z * .52 - 3 * turn + 1) * np.sin(5 * turn + z * .2)
        d = loft(q, HANG, 2.5) - swell
        # Deep inside the cloth it makes no difference where the body is.
        near = np.flatnonzero(d > -2.5)
        d[near] = smin(self.torso(P[near]) - .8, d[near], 3)
        # From the fullest line of the chest it falls straight to the belt and never follows the muscle in.
        d = smin(d, rod(np.column_stack([np.abs(q[:, 0]), q[:, 1:]]), (8.5, 16.6, 138.5), (7.5, 7.6, 108.5), 9), 3)
        d = smin(d, np.maximum(loft(P, NAPE) - .8, 149 - P[:, 2]), 2)
        low = np.flatnonzero(P[:, 2] < 104)
        for side in (NEAR, FAR):
            thigh = fibre(self.s.thigh[side](P[low]), [(0, .4, 0, 9.4), (10, .5, .5, 9.7), (20, .5, .5, 9.7)])
            d[low] = smin(d[low], thigh + 5 * ramp(92, 100, P[low, 2]), 1.5)
        # Cloth spills over the belt here more and there less.
        z = z - 104.5 + .05 * q[:, 1]
        spill = 4.2 + .9 * np.sin(3 * turn + 1) + .8 * np.sin(7 * turn)
        return smax(d, loft(q, GIRTH, 2.3) - 6 * np.where(z > 0, ramp(1.2, spill, z), ramp(1.2, 9, -z)) - np.maximum(np.abs(z) - spill, 0), 1.)

    def draped_arm(self, side, P):
        q = self.s.upper[side](P)
        d = smin(self.upper(side, P) - .75, fibre(q, [(5, .4, -.6, 6.4), (14, .5, -.5, 6.9), (20, .4, -.2, 7.0), (24, .3, 0, 6.0), (27, .2, 0, 5.4)]), 1.5)
        return np.maximum(d, q[:, 2] - 28)

    def lower_arm(self, side, P):
        """A long sleeve from above the elbow on. It hangs under the forearm and is gathered at the wrist."""
        u, f = self.s.upper[side](P), self.s.fore[side](P)
        long, end = self.s.upper[side].long, self.s.fore[side].long - 3
        d = smin(fibre(u, [(20, .4, -.2, 7.0), (25, .3, -.1, 6.7), (long + 1, 0, 0, 6.4)]),
                 fibre(f, [(-1, 0, 0, 6.3), (8, 0, -.5, 6.4), (end - 8, 0, -.7, 5.9), (end - 3, 0, -.6, 5.3), (end, 0, 0, 3.7)]), 2.5)
        d = smin(d, ball(P, self.s.elbow[side], 6.3), 3)
        return smax(d, 20 - u[:, 2], 2.)

    def follow(self, v):
        """Bones for the shirt and the upper end of its sleeves."""
        v = v.astype(R)
        chest = ramp(108, 124, v[:, 2])
        out = {'Body': 1 - chest, 'Chest': chest}
        for side, hole in self.drape(v)[1].items():
            w = ramp(4, -4, hole)
            out = {k: x * (1 - w) for k, x in out.items()} | {'Bicep' + SIDE[side]: w}
        legs = .5 * ramp(98, 88, v[:, 2])
        x = ramp(-7, 7, v[:, 0])
        out = {k: w * (1 - legs) for k, w in out.items()}
        return out | {'LegNear': legs * (1 - x), 'LegFar': legs * x}

    def shirt(self, stuff=SHIRT):
        def slit(q):
            """The opening at the neck, laced across."""
            wide = np.interp(q[:, 2], (143, 144.5, 146, 150, 154, 158, 164), (-4, -1.5, .5, 1.9, 3.6, 6.0, 9.0)).astype(R)
            return np.maximum(np.abs(q[:, 0]) - wide, 2 - q[:, 1])

        def neck(P, q):
            """All that is cut away: the opening and whatever is inside the collar."""
            return smin(slit(q), np.maximum(loft(P, COLLAR), seat(P) - P[:, 2]), 1.)

        def seat(P):
            """Where the collar is sewn on: over the shoulders and down in front."""
            return 158.0 + 1.6 * ramp(3, 10, np.abs(P[:, 0])) - 6.6 * ramp(-3, 8, P[:, 1])

        def collar(P, q, out):
            """It stands around the neck, higher behind, and falls open in front."""
            top = P[:, 2] - 162.8 - .5 * ramp(2, -8, P[:, 1]) + .16 * np.maximum(P[:, 1], 0)
            return cmax(np.abs(out) - .45, np.maximum(np.maximum(top, seat(P) - 3 - P[:, 2]), -slit(q)), .28)

        def hem(q):
            """Long in front and behind, a little shorter over the hips, and never quite straight."""
            turn = np.arctan2(q[:, 0], q[:, 1])
            return 86.2 + 3.2 * ramp(4, 22, np.abs(q[:, 0])) + .45 * np.sin(3 * turn + .6) + .3 * np.sin(7 * turn) - q[:, 2]

        def cloth(P):
            q, (d, holes) = self.lean(P), self.linen(P)
            inner = smax(d + 1.0, P[:, 2] - 94, 1.)
            edge = hem(q)
            d = smax(smax(d + .10 * np.exp(-((edge + 1.7) / .2) ** 2), edge, .6), -inner, .2)
            # The yoke slopes down to the neck and turns up into the collar, with one seam around its foot.
            out = loft(P, COLLAR)
            d = smax(d, (P[:, 2] - seat(P) - .8 * np.maximum(out, 0)) * .78 - 9 * ramp(-1, 5, P[:, 1]), 2.)
            d = smax(d, -neck(P, q), .3)
            d = smin(d, collar(P, q, out), 1.8) + .1 * np.exp(-((P[:, 2] - seat(P) - .6) / .2) ** 2) * ramp(3.5, 2, out)
            for hole in holes.values():
                # Sewn to the sleeve, and under it from there.
                d = np.maximum(d, -.8 - hole) + .3 * ramp(.05, -.5, hole) + .1 * np.exp(-(hole / .22) ** 2)
            return d
        self.cast(cloth, (0, 1.5, 124), (33, 26, 40.5), .46, stuff, self.follow, name='shirt')

        def breast(P):
            q = self.lean(P)
            return np.maximum(self.torso(P), np.maximum(slit(q) - 1.5, 141 - q[:, 2]))
        self.cast(breast, (0, 13, 151), (9, 10, 9), .40, SKIN, 'Chest', name='breast')

        def band(P):
            """Sewn along the edge of the opening, up to the collar."""
            q, d = self.lean(P), self.linen(P, ())[0]
            inside = np.minimum(P[:, 2] - seat(P) - .6, -loft(P, COLLAR))
            return np.maximum(border(d, -slit(q), .1, .95, 1.6, .3, .35), np.maximum(inside, 2 - q[:, 1]))
        self.cast(band, (0, 14, 151), (12, 13, 11), .30, stuff, 'Chest', name='shirt band')
        self.laces()
        self.belt()

    def laces(self):
        def cloth(P):
            return self.linen(P, ())[0]
        holes = {}
        for i, z in enumerate((147.2, 150.0, 152.8)):
            for x in (-1, 1):
                holes[i, x] = arr(x * (1.1 + .95 * i + .9), 23.5, z)
        keys = list(holes)
        spots, out = settle(cloth, self.stand([holes[k] for k in keys]))
        at = {k: p + n * .55 for k, p, n in zip(keys, spots, out)}
        fore = norm(out.mean(0))
        runs = [[at[0, -1], (at[0, -1] + at[0, 1]) / 2 + fore * .5, at[0, 1]]]
        for i in (0, 1):
            for x in (-1, 1):
                a, b = at[i, x], at[i + 1, -x]
                runs.append([a, (a + b) / 2 + fore * (.45 if x > 0 else -.1), b])
        # Untied, because he never bothers.
        for x, long in ((-1, 9.5), (1, 7.5)):
            a = at[2, x]
            path, _ = settle(cloth, np.array([a + arr(x * (.7 + .22 * d), .5, -d) for d in np.linspace(1.5, long, 4)], R))
            runs.append([a, *(path + fore * .35)])
        lo, hi = np.min([np.min(r, 0) for r in runs], 0) - 1, np.max([np.max(r, 0) for r in runs], 0) + 1

        def string(P):
            d = np.full(len(P), 9, R)
            for i, r in enumerate(runs):
                d = np.minimum(d, cord(P, r, [.24] * len(r), n=4))
                if i > 4:
                    d = smin(d, ball(P, r[-1], .42), .2)
            return d
        self.cast(string, (lo + hi) / 2, (hi - lo) / 2, .16, CORD, 'Chest', name='laces')

    def sleeve(self, side, stuff=SHIRT, long=False):
        limb, fore, tag = self.s.upper[side], self.s.fore[side], SIDE[side]
        end = limb.long - 6.6
        if long:
            rows = [([(limb if bone else fore).at(*p) for p in points], *rest) for bone, points, *rest in BENDS]
            bends = Folds(lambda P: self.lower_arm(side, P), rows)

        def sewn(P):
            d, hole = self.linen(P, (side,))
            return smax(d + .1 * np.exp(-(hole[side] / .22) ** 2), hole[side], .1)

        def whole(P):
            """Down to the wrist, into a narrow cuff."""
            f, d = fore(P), smin(sewn(P), self.lower_arm(side, P) - bends(P), 1.)
            r = length(f[:, :2] / arr(.92, 1.08)) - 3.7
            z = f[:, 2] - fore.long + 2.6
            return np.minimum(smax(smax(d, z, .3), -np.maximum(r + .2, -1.5 - z), .2), cmax(np.abs(r - .1) - .45, np.abs(z) - 1.8, .3))

        def cloth(P):
            q = limb(P)
            d = smax(sewn(P), q[:, 2] - end, .5)
            # Turned up twice. The inner turn shows below the outer one.
            r = length((q[:, :2] - arr(.2, .1)) / arr(.94, 1.03))
            z = q[:, 2] - end - .10 * q[:, 1]
            wave = .16 * np.sin(np.arctan2(q[:, 1], q[:, 0]) * 3 + side)
            roll = np.minimum(cmax(np.abs(r - 6.1 - wave) - .85, np.abs(z - 1.0) - 2.1, .5), cmax(np.abs(r - 5.6 + wave) - .6, np.abs(z - 2.7) - 1.9, .4))
            return np.minimum(d, roll)

        def bind(v):
            w = self.follow(v)
            low = ramp(limb.long - 7, limb.long + 3, limb(v.astype(R))[:, 2]) * (1 if long else .5)
            return {k: x * (1 - low) for k, x in w.items()} | {'Elbow' + tag: low}
        if long:
            p = np.array([limb.a, limb.b, fore.b])
            self.cast(whole, (p.min(0) + p.max(0)) / 2, np.ptp(p, 0) / 2 + arr(10, 10, 9), .42, stuff, bind, name='sleeve' + tag)
        else:
            self.cast(cloth, (limb.a + limb.b) / 2, (17, 13, 20), .42, stuff, bind, name='sleeve' + tag)

    def belt(self, stuff=LEATHER, metal=BRASS):
        def around(q):
            """Across the strap, level with the hips and a little lower in front."""
            return q[:, 2] - 104.5 + .05 * q[:, 1]

        def leather(P):
            q = self.lean(P)
            z = around(q)
            d = cmax(np.abs(loft(q, GIRTH, 2.3) - .35) - .42, np.abs(z) - 2.2, .25)
            # The long end goes through a loop beside the buckle, turns over the strap and hangs.
            d = np.minimum(d, cmax(cmax(np.abs(loft(q, GIRTH, 2.3) - 1.1) - .4, np.abs(z) - 2.6, .2), np.maximum(np.abs(q[:, 0] + 5.6) - .75, -q[:, 1]), .2))
            tail = strap(q, [(-4.2, 16.5, 104.6), (-7.4, 16.8, 104.4), (-8.6, 17.3, 101), (-9.4, 17.0, 95), (-9.8, 16.6, 89.5)], (1.7, 1.7, 1.75, 1.8, 1.3), .24, (-.4, 1, .1))
            return np.minimum(d, tail)

        def stitched(q, n, col, m):
            z = around(self.lean(q))
            line = np.exp(-((np.abs(z) - 1.65) / .16) ** 2) * (.6 + .4 * np.sin((q[:, 0] + q[:, 1]) * 6))
            return col * (1 - .35 * line)[:, None]
        self.cast(leather, (0, .5, 97), (22, 20, 12), .36, stuff, 'Body', stitched, name='belt')

        def buckle(P):
            q = self.lean(P)
            u = np.stack([q[:, 0], q[:, 1] - 17.5, around(q)], -1)
            frame = box(u * arr(1, 0, 1), (2.6, 9, 3.0), .9)
            d = np.hypot(np.abs(frame) - .05, u[:, 1] * 1.1) - .48
            return np.minimum(d, rod(u, (2.4, .3, 0), (-2.8, .55, 0), .34, .28))
        self.cast(buckle, self.stand([(0, 17.5, 103.7)])[0], (4.5, 2.5, 4.5), .20, metal, 'Body', name='buckle')

    def slacks(self, side, P):
        """One leg of the trousers without a fold: tight over seat, thigh and knee, and hanging from there into the boot."""
        d = smin(self.leg(side, P) - .7, blend(2.5, fibre(self.s.thigh[side](P), FALL[0]), fibre(self.s.shin[side](P), FALL[1])), 2)
        high = np.flatnonzero(P[:, 2] > 82)
        d[high] = smin(d[high], self.torso(P[high]) - .6, 2.)
        return d

    def trousers(self, side, stuff=TROUSERS):
        thigh, shin, tag = self.s.thigh[side], self.s.shin[side], SIDE[side]
        rows = [([(thigh if bone else shin).at(*p) for p in points], *rest) for bone, points, *rest in RUMPLES[side]]
        folds = Folds(lambda P: self.slacks(side, P), rows)
        top = shin.long - 9.5

        def cloth(P):
            k = shin(P)
            # The leg goes into the boot, and the cloth it does not need sits on the rim.
            tuck = length(k[:, :2]) - np.interp(k[:, 2], (top - 5, top - 1, top + 1, top + 4), (12, 7.9, 5.6, 5.2)).astype(R)
            # Nothing bulges under the shirt.
            d = smax(self.slacks(side, P) - folds(P) * ramp(90, 83, P[:, 2]), -self.s.hips(P)[:, 0] * side, .3)
            d = smax(d, tuck * .8, 1.4)
            return np.maximum(np.maximum(d, P[:, 2] - 98), k[:, 2] - top - 3)

        def seam(q):
            """Down the outside of the leg."""
            u, k = thigh(q), shin(q)
            w = ramp(-4, 4, k[:, 2])
            return np.abs(u[:, 1] * (1 - w) + k[:, 1] * w + .8) + 9 * (u[:, 0] * (1 - w) + k[:, 0] * w < 0)

        def bind(v):
            v = v.astype(R)
            hip = ramp(88, 100, v[:, 2])
            leg = joint(thigh, 'Leg' + tag, 'Leg' + tag + 'Shin')(v)
            return {k: w * (1 - hip) for k, w in leg.items()} | {'Body': hip}

        def dye(q, n, col, m):
            return col * (1 - .35 * np.exp(-(seam(q) / .22) ** 2))[:, None]
        lo = np.minimum(np.minimum(thigh.a, thigh.b), shin.at(0, 0, top + 3)) - arr(12.5, 16.5, 0)
        hi = np.maximum(np.maximum(thigh.a, thigh.b), shin.at(0, 0, top + 3)) + arr(12.5, 14, 0)
        lo[2], hi[2] = shin.at(0, 0, top + 3)[2] - 1, 98.6
        self.cast(lambda P: cloth(P) + .16 * np.exp(-(seam(P) / .2) ** 2), (lo + hi) / 2, (hi - lo) / 2, .46, stuff, bind, dye, name='trousers' + tag)

    def shoe(self, side, stuff=LEATHER):
        """An ankle boot of soft leather with its top turned down, on a stitched sole with a low heel."""
        shin, tag = self.s.shin[side], SIDE[side]
        low = shin.long
        brim = low - 9.6

        def last(P):
            q, k = self.step(side, P), shin(P)
            d = blend(2.2, egg(q, (0, -3.6, 4.6), (4.4, 5.0, 5.2)), egg(q, (0, 14.0, 3.1), (5.4, 6.4, 3.1)), egg(q, (-.7, 19.6, 3.1), (4.2, 5.2, 2.7)))
            d = smin(d, cord(q, [(-.3, 1.0, 7.6), (-.5, 6.5, 6.0), (-.8, 12.5, 3.9)], (4.3, 3.9, 2.8)), 2.4)
            d = smin(d, cord(q, [(1.0, -2, 2.6), (1.6, 6, 2.6), (1.2, 12, 2.6)], (3.2, 3.2, 2.8)), 2)
            return smin(d, fibre(k, [(brim - 1, 0, -.2, 6.1), (brim + 4, 0, -.3, 6.1), (low - 3, 0, -.4, 5.7), (low + 3, 0, -.6, 5.0)]), 2.6)
        rows = [([self.s.ankle[side] * arr(1, 1, 0) + self.tread[side] @ arr(*p) for p in points], *rest) for points, *rest in SCUFFS]
        folds = Folds(last, rows)

        def tread(q, grow):
            return outline(q[:, :2] / 1.06, SOLE) - grow

        def upper(P):
            q, k = self.step(side, P), shin(P)
            d = last(P) - folds(P)
            d = smax(d, tread(q, .1), .8)
            d = np.maximum(d, 1.0 - q[:, 2])
            d = np.maximum(d, brim - k[:, 2])
            d = smax(d, -np.maximum(length(k[:, :2]) - 5.5, k[:, 2] - brim - 4), .3)
            return smin(d + .22 * np.exp(-(seam(q) / .22) ** 2), cuff(k), .2)

        def seam(q):
            """Where the front of the boot is sewn over the back."""
            return (q[:, 1] - 3.2 + .55 * (q[:, 2] - 4)) * .88

        def cuff(k):
            """The turned top, deeper behind, with a notch at the outside."""
            turn = np.arctan2(k[:, 0], k[:, 1])
            edge = k[:, 2] - brim - 4.0 + .6 * np.cos(turn) - .35 * np.sin(2 * turn + 1)
            edge = np.maximum(edge, .30 * (k[:, 2] - brim - 1.2) - np.abs(k[:, 1] + .4) - 9 * (k[:, 0] < 0))
            r = length(k[:, :2] - arr(0, -.25)) - 6.2 - .12 * np.sin(3 * turn + 1) * (k[:, 2] - brim) / 3
            return cmax(np.abs(r - .25 - .09 * (k[:, 2] - brim)) - .42, np.maximum(edge, brim - .4 - k[:, 2]), .3)

        def dye(q, n, col, m):
            """The inside of the leather shows on the turned top."""
            w = ramp(.3, 0, cuff(shin(q)))[:, None]
            col = col * (1 - .4 * np.exp(-(seam(self.step(side, q)) / .24) ** 2))[:, None]
            return col * (1 - w) + (col * .8 + arr(.055, .030, .018)) * w

        def bind(v):
            w = ramp(low - 6, low, shin(v.astype(R))[:, 2])
            return {'Leg' + tag + 'Shin': 1 - w, 'Leg' + tag + 'Foot': w}
        toe = self.s.toe[side]
        mid = self.s.ankle[side] * arr(1, 1, 0) + toe * 8 + arr(0, 0, 10)
        half = np.abs(toe) * 17 + np.abs(arr(toe[1], toe[0], 0)) * 7.5 + arr(1, 1, 11)
        self.cast(upper, mid, half, .36, stuff, bind, dye, name='shoe' + tag)

        def bottom(P):
            q = self.step(side, P)
            # A little spring under the toes and a gap in front of the heel.
            lift = 1.1 * ramp(13, 25, q[:, 1]) ** 2
            slab = cmax(tread(q, .55), np.abs(q[:, 2] - lift - 1.25) - .55, .18)
            heel = cmax(cmax(tread(q, .35), np.abs(q[:, 2] - .75) - .75, .15), q[:, 1] + .6, .15)
            ball = cmax(cmax(tread(q, .3), np.abs(q[:, 2] - lift - .4) - .4, .15), 6.5 - q[:, 1], .5)
            return np.minimum(np.minimum(slab, heel), ball)
        self.cast(bottom, mid * arr(1, 1, 0) + arr(0, 0, 1.4), half * arr(1, 1, 0) + arr(1, 1, 2.2), .30, SOLES, 'Leg' + tag + 'Foot', name='shoe sole' + tag)

        def instep(P):
            """A strap over the instep and behind the heel, buckled on the outside."""
            q = self.step(side, P)
            return cmax(np.abs(last(P) - .25) - .34, np.abs(q[:, 2] - 7.0 - .26 * q[:, 1]) - .95, .2)
        self.cast(instep, self.s.ankle[side] * arr(1, 1, 0) + arr(0, 0, 7.2) + toe * 1.5, (9, 10, 4.5), .26, SOLES, bind, name='shoe strap' + tag)
        spot, out = settle(last, (self.s.ankle[side] * arr(1, 1, 0) + self.tread[side] @ arr(5.2, 1.6, 7.4))[None])
        along = norm(toe + arr(0, 0, .26))
        face = np.column_stack([along, np.cross(out[0], along), out[0]]).astype(R)

        def buckle(P):
            u = (P - spot[0]) @ face
            return np.hypot(np.abs(box(u * arr(1, 1, 0), (1.0, 1.35, 9), .4)) - .02, u[:, 2] - .65) - .26
        self.cast(buckle, spot[0], (2, 2, 2), .16, BRASS, bind, name='shoe buckle' + tag)
