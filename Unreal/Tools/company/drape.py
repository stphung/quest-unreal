"""How cloth lies on a body: it spans the hollows, hangs from what sticks out, and falls straight."""
import numpy as np

from .forge import R


def hull(x, y):
    """The convex outline around points, in their order around it."""
    p = np.unique(np.stack([x, y], -1), axis=0)

    def chain(points):
        out = []
        for q in points:
            while len(out) > 1 and np.cross(out[-1] - out[-2], q - out[-2]) <= 0:
                out.pop()
            out.append(q)
        return out[:-1]
    return np.array(chain(p) + chain(p[::-1]))


def blurred(a, axis, times, wrap=False):
    for _ in range(times):
        b = a if wrap else np.concatenate([a.take([0], axis), a, a.take([-1], axis)], axis)
        c = b * .5 + (np.roll(b, 1, axis) + np.roll(b, -1, axis)) * .25
        a = c if wrap else c.take(range(1, a.shape[axis] + 1), axis)
    return a


class Coat:
    """The trunk under a coat. `body` is its form in space and `lean` the frame it is upright in.
    `loose` is how many centimeters the cloth may come in for each one it falls."""
    LOW, HIGH, TURN, ARM = 84., 168., 120, 15.2

    def __init__(self, body, lean, loose=.42, wide=29.):
        self.lean = lean
        z = np.arange(self.LOW, self.HIGH + .5, 1.)
        a = np.arange(self.TURN) * 2 * np.pi / self.TURN
        reach = np.arange(4., wide + .01, .4)
        A, Z, r = np.meshgrid(a, z, reach, indexing='ij')
        q = np.stack([np.sin(A) * r, np.cos(A) * r, Z], -1).reshape(-1, 3)
        # The arms have sleeves of their own.
        inside = (body(lean.carry(q).astype(R)) < 0).reshape(A.shape) & (np.abs(np.sin(A) * r) < self.ARM)
        last = np.where(inside, r, 4.).max(-1)
        for j in range(len(z)):
            p = hull(np.sin(a) * last[:, j], np.cos(a) * last[:, j])
            e = np.roll(p, -1, 0) - p
            # Where the ray at each angle leaves the outline.
            d = np.stack([np.sin(a), np.cos(a)], -1)
            n = np.stack([e[:, 1], -e[:, 0]], -1)
            n /= np.maximum(1e-6, np.linalg.norm(n, axis=1, keepdims=True))
            facing = d @ n.T
            last[:, j] = np.where(facing > .02, (p * n).sum(1) / np.maximum(.02, facing), 99).min(1)
        for j in range(len(z) - 2, -1, -1):  # From the shoulders down to the belt.
            if z[j] > 106:
                last[:, j] = np.maximum(last[:, j], last[:, j + 1] - loose)
        last -= 1.7 * np.exp(-((z - 109) / 8) ** 2)  # The belt draws it in.
        self.table = blurred(blurred(last, 1, 4), 0, 3, True)

    def around(self, a, z):
        """How far out it is at some angles (0 in front) and one height."""
        row = self.table[:, int(z - self.LOW)]
        return np.interp(np.asarray(a) / (2 * np.pi) % 1. * self.TURN, np.arange(self.TURN + 1), np.append(row, row[0]))

    def __call__(self, P):
        q = self.lean(P)
        u = (np.arctan2(q[:, 0], q[:, 1]) / (2 * np.pi) % 1.) * self.TURN
        v = np.clip(q[:, 2] - self.LOW, 0, self.table.shape[1] - 1.001)
        i, j = u.astype(int) % self.TURN, v.astype(int)
        s, t = u - np.floor(u), v - j
        k = (i + 1) % self.TURN
        T = self.table
        r = (T[i, j] * (1 - s) + T[k, j] * s) * (1 - t) + (T[i, j + 1] * (1 - s) + T[k, j + 1] * s) * t
        return ((np.sqrt(q[:, 0] ** 2 + q[:, 1] ** 2) - r) * .93).astype(R)


def hung(p, over, clear):
    """Points of a sheet that hangs from its first row (nu, nv, 3), moved out until it falls over the
    form. A knee pushes the whole length of the cloth and not only the spot that it touches."""
    nu, nv, _ = p.shape
    out = p.copy()  # Away from the middle of the body, not of the sheet: that would close a slit.
    out[..., 2] = 0
    out /= np.maximum(1e-3, np.linalg.norm(out, axis=-1, keepdims=True))
    t = np.zeros((nu, nv))
    for _ in range(7):
        at = (p + out * t[..., None]).reshape(-1, 3).astype(R)
        t = t + np.maximum(0, clear - over(at)).reshape(nu, nv)
    v = np.linspace(0, 1, nv)
    far = np.zeros_like(t)
    for j in range(1, nv):
        w = v[j:] ** -1. * v[j]
        far[:, j] = np.maximum((t[:, j:] * w).max(1), t[:, 1:j + 1].max(1))
    soft = np.maximum(far, blurred(np.maximum(far, np.max([np.roll(far, k, 0) for k in (-2, -1, 1, 2)], 0) * .92), 0, 10))
    return p + out * blurred(soft, 1, 3)[..., None]
