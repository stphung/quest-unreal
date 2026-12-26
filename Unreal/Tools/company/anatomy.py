"""How a mercenary stands, and the shapes of limbs and hands that armor is fitted to.

The person is Rowan or Aspen (wearer.py). The pose is the one they rest in,
weight on one leg and shoulders level against it, so nothing has to bend before the
first frame. Every limb is shaped along its own bone and follows any other pose.
"""
import numpy as np

from .forge import R, arr, blend, egg, length, norm, ramp, rod, smax, smin, turned

NEAR, FAR = -1, 1
SIDE = {NEAR: 'Near', FAR: 'Far'}


class Limb:
    """Local places along a bone: outward, toward the front, and down its length.
    `girth` is how thick this person's limb is next to the one the armor was drawn for."""
    def __init__(self, a, b, front, side, girth=1.):
        self.girth = arr(girth, girth, 1)
        self.a, self.b = arr(*a), arr(*b)
        self.z = norm(self.b - self.a)
        f = np.asarray(front, R)
        self.y = norm(f - self.z * (f @ self.z))
        x = np.cross(self.y, self.z)
        self.x = x if x[0] * side > 0 else -x
        self.long = float(np.linalg.norm(self.b - self.a))
        self.frame = np.column_stack([self.x, self.y, self.z]).astype(R)

    def __call__(self, P):
        return (P - self.a) @ self.frame / self.girth

    def at(self, out, front, down):
        k = self.girth[0]
        return self.a + self.x * out * k + self.y * front * k + self.z * down


class Turned:
    """A stiff part, shaped upright and then leaned about a point. `size` fits what was
    drawn for the broadest person to somebody slimmer."""
    def __init__(self, pivot, size=(1, 1, 1), **angles):
        self.pivot, self.frame, self.size = arr(*pivot), turned(**angles), arr(*size)

    def __call__(self, P):
        return (P - self.pivot) @ self.frame / self.size + self.pivot

    def at(self, *p):
        return self.pivot + self.frame @ ((arr(*p) - self.pivot) * self.size)

    def carry(self, v):
        """Many points at once."""
        return self.pivot + ((v - self.pivot) * self.size) @ self.frame.T


class Stance:
    """Where everything rests. The far leg carries the weight. `moves` puts joints of the
    arms somewhere else, such as elbow_far or grip_near."""
    def __init__(self, woman=False, broad=1.04, **moves):
        # A woman's hips are as wide as her shoulders with the arms. A man's are much narrower.
        w = broad * (.63 if woman else 1.)
        self.woman, self.girth = woman, .84 if woman else 1.
        self.hips = Turned((0, 0, 104), (.93, .92, 1) if woman else (1, 1, 1), roll=-5. if woman else -2., yaw=-3)
        self.chest = Turned((0, 0, 116), (.86, .89, 1) if woman else (1, 1, 1), roll=3.4 if woman else 1.6, yaw=5)
        self.head = Turned((0, 0, 164), yaw=-9, pitch=-1)
        h, c = self.hips.at, lambda x, y, z: self.chest.pivot + self.chest.frame @ (arr(x, y, z) - self.chest.pivot)
        out = 10.3 if woman else 9.6
        self.hip = {NEAR: h(-out, .5, 98), FAR: h(out, 0, 98)}
        # He stands with his feet apart. Her thighs lean in to the knee and she stands closer.
        self.knee = {NEAR: arr(-10.8, 11, 53.5), FAR: arr(9.4, 2.5, 53)} if woman else {NEAR: arr(-15.5, 10.5, 53.5), FAR: arr(12.5, 2.5, 53)}
        self.ankle = {NEAR: arr(-14, 9, 9.5), FAR: arr(8.4, -5, 9.5)} if woman else {NEAR: arr(-20.5, 8, 9.5), FAR: arr(15, -6, 9.5)}
        self.toe = {NEAR: norm((-.36, .93, 0)), FAR: norm((.30, .95, 0))} if woman else {NEAR: norm((-.42, .91, 0)), FAR: norm((.40, .92, 0))}
        self.shoulder = {NEAR: c(-20.5 * w, -1.5, 150.5), FAR: c(20.5 * w, -1.5, 150.5)}
        # Her shoulders are narrower and her arms hang closer, so all that she holds comes in with them.
        inward = 11 if woman else 0
        self.elbow = {NEAR: arr(-35.5 + inward, -8.5, 126), FAR: arr(35.5 - inward, -9.5, 124.5)}
        self.wrist = {NEAR: arr(-37.5 + inward, 9.5, 106.5), FAR: arr(38 - inward, 8, 104)}
        self.grip = {NEAR: arr(-39 + inward, 17, 101), FAR: arr(38.6 - inward, 15.5, 98)}
        for key, (x, y, z) in moves.items():
            joint_, _, side = key.partition('_')
            getattr(self, joint_)[NEAR if side == 'near' else FAR] = arr(x - np.sign(x) * inward, y, z)
        self.neck = c(0, -1.5, 156)
        self.skull = arr(0, .5, 164)

        front = {s: arr(s * .30, .95, 0) for s in (NEAR, FAR)}
        self.thigh = {s: Limb(self.hip[s], self.knee[s], front[s], s, self.girth) for s in SIDE}
        self.shin = {s: Limb(self.knee[s], self.ankle[s], self.toe[s], s, self.girth) for s in SIDE}
        self.upper = {s: Limb(self.shoulder[s], self.elbow[s], (0, 1, 0), s, self.girth) for s in SIDE}
        self.fore = {s: Limb(self.elbow[s], self.wrist[s], (0, .5, 1), s, self.girth) for s in SIDE}

    def bones(self, m):
        c, h = self.chest.at, self.hips.at
        # Tells Bestiary.cpp to pose a mercenary and not a monster.
        m.bone('Company', (0, 0, 0), (0, 0, 12), 'Root')
        m.bone('Body', h(0, 0, 100), h(0, 0, 112), 'Root')
        m.bone('Chest', c(0, 0, 122), c(0, 0, 150), 'Body')
        m.bone('Head', self.skull, self.skull + arr(0, 0, 22), 'Chest')
        for s, tag in SIDE.items():
            m.bone('Coat' + tag, h(s * 5, 13, 100), h(s * 5, 14, 60), 'Body')
            m.bone('Cape' + tag, c(s * 11, -12, 148), c(s * 12, -16, 90), 'Chest')
            leg = m.bone('Leg' + tag, self.hip[s], self.knee[s], 'Body')
            shin = m.bone(leg + 'Shin', self.knee[s], self.ankle[s], leg)
            m.bone(leg + 'Foot', self.ankle[s], self.ankle[s] + self.toe[s] * 14, shin)
            arm = m.bone('Bicep' + tag, self.shoulder[s], self.elbow[s], 'Chest')
            fore = m.bone('Elbow' + tag, self.elbow[s], self.wrist[s], arm)
            m.bone('Hand' + tag, self.wrist[s], self.grip[s], fore)


def profile(t, keys):
    a = np.asarray(keys, np.float64)
    return np.interp(t, a[:, 0], a[:, 1]).astype(R)


def round_limb(q, keys, flat=1.):
    """A limb whose radius follows (distance down the bone, radius) pairs."""
    t = np.clip(q[:, 2], keys[0][0], keys[-1][0])
    off = np.stack([q[:, 0], q[:, 1] * flat, q[:, 2] - t], -1)
    return length(off) - profile(t, keys)


# A bent elbow or knee belongs to two bones. Each point follows the nearer one.
def joint(limb, upper, lower, at=None, width=9.):
    at = limb.long if at is None else at

    def bind(v):
        w = ramp(at - width / 2, at + width / 2, limb(v.astype(R))[:, 2])
        return {upper: 1 - w, lower: w}
    return bind


class Fist:
    """A hand closed around a bar. out is the back of the hand, along is the way the
    fingers point before they curl, and up runs up the bar on the side of the thumb."""
    def __init__(self, grip, bar, along, out, thick=1.8, size=1.1):
        self.o = arr(*grip)
        self.up = norm(bar)
        a = np.asarray(along, R)
        self.along = norm(a - self.up * (a @ self.up))
        out = np.asarray(out, R)
        w = np.cross(self.up, self.along)
        self.out = w if w @ out > 0 else -w
        self.frame = np.column_stack([self.out, self.along, self.up]).astype(R)
        self.bar, self.size = thick / size, size

    def __call__(self, P):
        return (P - self.o) @ self.frame / self.size

    def at(self, *p):
        return self.o + self.frame @ arr(*p) * self.size

    def finger(self, i):
        """Joints of one finger, from the knuckle around the bar to its tip."""
        z = (2.95, .95, -1.05, -2.95)[i]
        r = self.bar + (1.12, 1.18, 1.12, 1.0)[i]
        turn = (222, 232, 228, 214)[i]
        return [(r * np.cos(a) + .25 * (k == 0), r * np.sin(a) + .45 * np.sin(a), z + (.10 if k == 0 else 0))
                for k, a in enumerate(np.deg2rad([28, 92, 158, turn]))], (1.08, 1.12, 1.05, .92)[i]

    def thumb(self):
        r = self.bar
        return [(1.0, -5.2, 2.9), (-r - .6, -3.4, 4.4), (-r - 1.45, -.6, 4.2), (-r - .7, 2.0, 3.9)], (1.55, 1.3, 1.1, .85)

    def glove(self, q, wrist):
        d = blend(1.5, egg(q, (1.9, -2.6, .1), (2.0, 4.5, 4.4)), rod(q, (1.4, -3.6, .3), wrist, 2.9, 3.2),
                  rod(q, (2.7, .9, 2.7), (2.5, .7, -2.7), 1.25, 1.15), rod(q, (.6, -4.0, -2.4), (-1.6, -2.2, -2.0), 1.7, 1.2))
        for i in range(4):
            p, r = self.finger(i)
            f = None
            for a, b in zip(p[:-1], p[1:]):
                g = rod(q, a, b, r, r * .95)
                f = g if f is None else smin(f, g, .3)
            d = smin(d, f, .45 if i in (0, 3) else .3)
        p, r = self.thumb()
        for a, b, ra, rb in zip(p[:-1], p[1:], r[:-1], r[1:]):
            d = smin(d, rod(q, a, b, ra, rb), .5)
        return smax(d, -(length(q[:, :2]) - self.bar + .05), .15)
