"""Sculpting with distances. Shapes melt together, chip and erode like stone.

A Clay holds the distance to its surface on a regular grid, and beside it which
part is nearest, so the painter can give every stone its own tone.
"""
import numpy as np

from . import noise

COARSE = 1.  # Larger cells for a quick look.


def smin(a, b, k):
    if k <= 0:
        return np.minimum(a, b)
    h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


def length(*parts):
    return np.sqrt(sum(p * p for p in parts))


def box(p, half, radius=0.):
    q = np.abs(p) - (np.asarray(half, np.float32) - radius)
    return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - radius


def spin(p, yaw=0., pitch=0., roll=0.):
    """Points in the frame of a part that was turned. Angles in degrees."""
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    for angle, axes in ((yaw, 'xy'), (pitch, 'xz'), (roll, 'yz')):
        if angle:
            c, s = np.cos(np.radians(angle)), np.sin(np.radians(angle))
            if axes == 'xy':
                x, y = c * x + s * y, -s * x + c * y
            elif axes == 'xz':
                x, z = c * x + s * z, -s * x + c * z
            else:
                y, z = c * y + s * z, -s * y + c * z
    return np.stack([x, y, z], -1)


def capsule(p, a, b, ra, rb=None):
    a, b = np.asarray(a, np.float32), np.asarray(b, np.float32)
    rb = ra if rb is None else rb
    ab = b - a
    t = np.clip(((p - a) @ ab) / max(float(ab @ ab), 1e-6), 0, 1)
    return np.linalg.norm(p - a - t[..., None] * ab, axis=-1) - (ra + (rb - ra) * t)


class Clay:
    def __init__(self, low, high, voxel):
        self.voxel = float(voxel) * COARSE
        self.low = np.asarray(low, np.float32)
        self.dims = np.ceil((np.asarray(high, np.float32) - self.low) / voxel).astype(int) + 1
        self.far = 60 * self.voxel
        self.d = np.full(self.dims, self.far, np.float32)
        self.part = np.zeros(self.dims, np.int32)

    def window(self, low, high):
        a = np.clip(np.floor((np.asarray(low) - self.low) / self.voxel).astype(int), 0, self.dims - 1)
        b = np.clip(np.ceil((np.asarray(high) - self.low) / self.voxel).astype(int) + 1, a + 1, self.dims)
        return tuple(slice(i, j) for i, j in zip(a, b))

    def points(self, where=None):
        where = where or tuple(slice(0, n) for n in self.dims)
        axes = [self.low[i] + self.voxel * np.arange(s.start, s.stop, dtype=np.float32) for i, s in enumerate(where)]
        return np.stack(np.meshgrid(*axes, indexing='ij'), -1)

    def add(self, shape, low, high, part=0, melt=0., pad=None):
        """Join a shape. It is only measured inside its own window."""
        pad = 5 * self.voxel + melt if pad is None else pad
        where = self.window(np.asarray(low) - pad, np.asarray(high) + pad)
        new = shape(self.points(where)).astype(np.float32)
        old = self.d[where]
        self.part[where] = np.where(new < old, part, self.part[where])
        self.d[where] = smin(old, new, melt)

    def cut(self, shape, low, high, part=None, melt=0., pad=None):
        pad = 5 * self.voxel + melt if pad is None else pad
        where = self.window(np.asarray(low) - pad, np.asarray(high) + pad)
        new = -shape(self.points(where)).astype(np.float32)
        old = self.d[where]
        if part is not None:
            self.part[where] = np.where(new > old, part, self.part[where])
        self.d[where] = -smin(-old, -new, melt)

    def stone(self, middle, half, part, radius=4., turn=(0, 0, 0), chips=2, rng=None, melt=0., rough=0.):
        """One worked block. Its corners are knocked off at random."""
        middle, half = np.asarray(middle, np.float32), np.asarray(half, np.float32)
        planes = []
        for _ in range(chips if rng is not None else 0):
            n = rng.choice([-1, 1], 3) * (.35 + rng.random(3))
            n /= np.linalg.norm(n)
            planes.append((n.astype(np.float32), float(np.abs(n) @ half - rng.uniform(.4, 2.6) * radius)))
        reach = np.linalg.norm(half) if any(turn) else half
        seed = int(rng.integers(1 << 30)) if rng is not None else 0

        def shape(p):
            q = spin(p - middle, *turn) if any(turn) else p - middle
            d = box(q, half, radius)
            for n, w in planes:
                d = np.maximum(d, q @ n - w)
            if rough:
                flat = q.reshape(-1, 3)
                d = d + rough * noise.fbm(flat * .045, 3, seed).reshape(d.shape)
            return d
        self.add(shape, middle - reach, middle + reach, part, melt)

    def erode(self, amount, scale=.02, octaves=4, seed=0, band=None):
        """Roughen the surface. Only points close to it cost time."""
        near = np.abs(self.d) < (band or 4 * self.voxel + 2 * amount)
        p = self.points()[near]
        self.d[near] += amount * noise.fbm(p * scale, octaves, seed)

    def crack(self, depth, scale=.008, width=.035, seed=0, reach=None):
        """Thin fissures that wander over everything."""
        near = np.abs(self.d) < 4 * self.voxel + depth
        p = self.points()[near] * scale
        p = p + .35 * noise.fbm(p * 2.3, 2, seed + 5)[:, None]
        a, b, _ = noise.cells(p, seed)
        self.d[near] += depth * np.clip(1 - (b - a) / width, 0, 1) ** 1.5 * (1 if reach is None else reach(self.points()[near]))

    def sample(self, p):
        """Distance at any point, blended between grid points."""
        q = (np.asarray(p, np.float32) - self.low) / self.voxel
        q = np.clip(q, 0, self.dims - 1.001)
        i = q.astype(int)
        t = q - i
        i = np.minimum(i, self.dims - 2)
        out = np.zeros(len(q), np.float32)
        for a in (0, 1):
            for b in (0, 1):
                for c in (0, 1):
                    w = (t[:, 0] if a else 1 - t[:, 0]) * (t[:, 1] if b else 1 - t[:, 1]) * (t[:, 2] if c else 1 - t[:, 2])
                    out += w * self.d[i[:, 0] + a, i[:, 1] + b, i[:, 2] + c]
        return out

    def owner(self, p):
        i = np.clip(np.rint((np.asarray(p) - self.low) / self.voxel).astype(int), 0, self.dims - 1)
        return self.part[i[:, 0], i[:, 1], i[:, 2]]

    def normal(self, p, step=None):
        step = step or self.voxel
        n = np.stack([self.sample(p + step * e) - self.sample(p - step * e) for e in np.eye(3, dtype=np.float32)], 1)
        return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)

    def surface(self, adaptivity=0.):
        """Points and faces of the finished form."""
        import openvdb
        grid = openvdb.FloatGrid(float(self.far))
        grid.copyFromArray(self.d)
        points, tris, quads = grid.convertToPolygons(isovalue=0., adaptivity=adaptivity)
        p = np.asarray(points, np.float32) * self.voxel + self.low
        return p, np.asarray(tris, np.int64).reshape(-1, 3), np.asarray(quads, np.int64).reshape(-1, 4)
