"""Seeded noise for sculpting, written for whole arrays of points at once."""
import numpy as np


_X, _Y, _Z = 374761393, 668265263, 1440662683


def _cell(x, y, z, seed):
    return (x * _X + y * _Y + z * _Z + seed * 1274126177).astype(np.uint32)


def _mix(h):
    # All three steps wrap at 32 bits.
    h = (h ^ (h >> 13)) * 1103515245
    h = (h ^ (h >> 16)) * 2246822519
    return h ^ (h >> 13)


def _hash(x, y, z, seed):
    return _mix(_cell(x, y, z, seed))


def value(p, seed=0):
    """Smooth noise between -1 and 1 at an array of points (n, 3)."""
    p = np.asarray(p, np.float32)
    # Store each axis contiguously while interpolating the corner weights.
    p = np.ascontiguousarray(p.T)
    cell = np.floor(p).astype(np.int64)
    t = p - cell
    t = t * t * t * (t * (t * 6 - 15) + 10)
    out = np.zeros(p.shape[1], np.float32)
    # All eight corners share the lower corner's integer coordinates.
    base = _cell(*cell, seed)
    x, y, z = t
    layers = ((0, 1 - z), (_Z, z)) if np.any(z) else ((0, 1.),)
    for dx, wx in ((0, 1 - x), (_X, x)):
        for dy, wy in ((0, 1 - y), (_Y, y)):
            weight = wx * wy
            for dz, wz in layers:
                h = _mix(base + (dx + dy + dz))
                out += weight * wz * (h.astype(np.float32) / 2147483648. - 1)
    return out


def fbm(p, octaves=4, seed=0, gain=.5, lacunarity=2.03):
    p = np.asarray(p, np.float32)
    out, amp, total = np.zeros(len(p), np.float32), 1., 0.
    for i in range(octaves):
        out += amp * value(p + 17.3 * i, seed + i)
        total += amp
        amp *= gain
        p = p * lacunarity
    return out / total


def ridged(p, octaves=4, seed=0, gain=.55):
    """Sharp crests between 0 and 1, for cracks, bark and broken rock."""
    p = np.asarray(p, np.float32)
    out, amp, total = np.zeros(len(p), np.float32), 1., 0.
    for i in range(octaves):
        out += amp * (1 - np.abs(value(p + 9.7 * i, seed + 31 * i)))
        total += amp
        amp *= gain
        p = p * 2.07
    return out / total


def cells(p, seed=0):
    """Distances to the two nearest feature points and the number of the nearest."""
    p = np.asarray(p, np.float32)
    base = np.floor(p).astype(np.int64)
    first = np.full(len(p), 9., np.float32)
    second = first.copy()
    owner = np.zeros(len(p), np.int64)
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            for k in (-1, 0, 1):
                c = base + (i, j, k)
                h = _hash(c[:, 0], c[:, 1], c[:, 2], seed)
                q = np.stack([(h & 1023), (h >> 10) & 1023, (h >> 20) & 1023], 1).astype(np.float32) / 1023.
                d = np.linalg.norm(c + q - p, axis=1)
                near = d < first
                second = np.where(near, first, np.minimum(second, d))
                owner = np.where(near, h, owner)
                first = np.where(near, d, first)
    return first, second, owner
