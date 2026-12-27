"""Folds in cloth.

A shirt or a trouser leg is a smooth form first. Folds are ridges laid over it, from a
point that pulls to where the pull dies out. Each is two planes that meet in a crisp crest,
one short and steep, one long, with a soft valley beyond them. Few and large ones read
better than many small ones.
"""
import numpy as np

from ..forge import R, arr, ramp, spline


def settle(form, p, rounds=4, e=.2):
    """Walk points onto a form. Returns them with the way out of the form at each."""
    for _ in range(rounds):
        n = np.stack([form(p + arr(*o)) - form(p - arr(*o)) for o in ((e, 0, 0), (0, e, 0), (0, 0, e))], -1)
        n /= np.maximum(1e-6, np.linalg.norm(n, axis=-1, keepdims=True))
        p = (p - n * form(p)[:, None]).astype(R)
    return p, n.astype(R)


def loft(q, keys, power=2.):
    """An upright tube given as (z, half width, front, back) rows. Higher powers are squarer."""
    z, a, f, b = np.asarray(keys, np.float64).T
    at = q[:, 2]
    a, f, b = (np.interp(at, z, v).astype(R) for v in (a, f, b))
    c, h = (f + b) / 2, (f - b) / 2
    u, v = np.abs(q[:, 0]) / a, np.abs(q[:, 1] - c) / h
    r = np.maximum(u ** power + v ** power, 1e-6)
    s = r ** (1 / power - 1)
    slope = np.hypot(s * u ** (power - 1) / a, s * v ** (power - 1) / h)
    return (r ** (1 / power) - 1) / np.maximum(slope, 1e-3)


class Folds:
    """Lay ridges over a form. A row is (points, heights, width, lean).

    The points are walked onto the form, so they only need to be about right. `heights` has
    one value for every point, `width` is how far a ridge reaches to each side, and `lean`
    from -1 to 1 makes the left or the right side of it the steep one. Call it with points in space for
    the height of the cloth there, and take that from the distance to the form.
    """
    def __init__(self, form, rows, valley=.25, crisp=.07, n=4):
        self.valley, self.crisp, self.rows = valley, crisp, []
        paths = []
        for points, heights, _, _ in rows:
            paths.append(spline(np.column_stack([np.asarray(points, float), np.broadcast_to(heights, len(points))]), n).astype(R))
        cuts = np.cumsum([len(p) for p in paths])[:-1]
        every, outs = settle(form, np.vstack(paths)[:, :3])
        for path, p, out, (_, _, width, lean) in zip(paths, np.split(every, cuts), np.split(outs, cuts), rows):
            side = np.cross(np.gradient(p, axis=0), out)
            side /= np.maximum(1e-6, np.linalg.norm(side, axis=1, keepdims=True))
            self.rows.append((p, side.astype(R), out, np.maximum(path[:, 3], 0), width, lean))

    def __call__(self, P):
        crest, dip = np.zeros(len(P), R), np.zeros(len(P), R)
        for p, side, out, high, width, lean in self.rows:
            reach = 2.2 * width * (1 + abs(lean))
            hit = np.flatnonzero(((P > p.min(0) - reach) & (P < p.max(0) + reach)).all(1))
            if not len(hit):
                continue
            q = P[hit]
            best, across, h = np.full(len(q), 1e9, R), np.zeros(len(q), R), np.zeros(len(q), R)
            for i in range(len(p) - 1):
                d, w = p[i + 1] - p[i], q - p[i]
                t = np.clip((w @ d) / max(1e-6, float(d @ d)), 0, 1)
                w = w - t[:, None] * d
                rise = w @ out[i]
                # Distance within the cloth. How high above it a point is hardly matters.
                far = np.einsum('ij,ij->i', w, w) - rise * rise * .96
                near = far < best
                best[near], across[near] = far[near], (w @ side[i])[near]
                h[near] = ((high[i] + (high[i + 1] - high[i]) * t) * ramp(5, 3, np.abs(rise)))[near]
            u = np.sqrt(np.maximum(best, 0)) / (width * (1 + lean * np.tanh(across * 4 / width)))
            u = np.sqrt(u * u + self.crisp ** 2) - self.crisp
            crest[hit] = np.maximum(crest[hit], h * np.maximum(1 - u, 0) ** 1.3)
            dip[hit] = np.maximum(dip[hit], h * self.valley * np.exp(-((u - 1.15) / .42) ** 2))
        return crest - dip * np.clip(1 - crest * 5, 0, 1)
