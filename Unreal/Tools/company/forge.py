"""A small smithy for solid shapes.

A shape is a function that takes points and returns how far each one is from the
surface, negative inside. Shapes join softly like clay or meet in a chamfer like
steel. A plate is the skin around whatever it protects, cut to an outline, so armor
always fits the body beneath it and every edge can carry a rolled rim.

A figure faces +Y here. X runs to the shield arm, Z is up, in centimeters. The rest of
the library faces -X with the sword arm at -Y, and Figure turns the work around.
"""
from math import cos, sin

import numpy as np

R = np.float32


def arr(*v):
    return np.array(v, R)


def norm(v):
    v = np.asarray(v, R)
    return v / max(1e-9, float(np.sqrt((v * v).sum())))


def length(q):
    if q.shape[-1] == 3:
        x, y, z = q[..., 0], q[..., 1], q[..., 2]
        return np.sqrt(x * x + y * y + z * z)
    return np.sqrt((q * q).sum(-1))


def ramp(a, b, t):
    t = np.clip((t - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# Joins. The soft ones are clay. The hard ones leave a bevel of width r.
def smin(a, b, k):
    h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def smax(a, b, k):
    return -smin(-a, -b, k)


def cmax(a, b, r):
    return np.maximum(np.maximum(a, b), (a + b + r) * .70710678)


def cmin(a, b, r):
    return -cmax(-a, -b, r)


def blend(k, *shapes):
    out = shapes[0]
    for s in shapes[1:]:
        out = smin(out, s, k)
    return out


# Solids.
def ball(P, c, r):
    return length(P - arr(*c)) - r


def egg(P, c, r, frame=None):
    q = P - arr(*c)
    if frame is not None:
        q = q @ frame
    r = np.asarray(r, R)
    a, b = length(q / r), length(q / (r * r))
    return a * (a - 1) / np.maximum(b, 1e-6)


def rod(P, a, b, ra, rb=None):
    """A bar with round ends whose radius runs from ra to rb."""
    # Rowan bounds a flat muscle with a bar whose ends share one point.
    if a is b and rb is None:
        return ball(P, a, ra)
    rb = ra if rb is None else rb
    a, b = arr(*a), arr(*b)
    d, q = b - a, P - a
    t = ((q @ d) / max(1e-6, float(d @ d))).clip(0, 1)
    x = q[:, 0] - t * d[0]
    y = q[:, 1] - t * d[1]
    z = q[:, 2] - t * d[2]
    return np.sqrt(x * x + y * y + z * z) - (ra + (rb - ra) * t)


def spline(points, n=6):
    p = np.asarray(points, np.float64)
    if len(p) < 3:
        return np.linspace(p[0], p[-1], n + 1)
    q = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    # Interpolate all the intervals with the same samples.
    a, b, c, d = (q[i:i + len(p) - 1, None] for i in range(4))
    u = (np.arange(n) / n)[None, :, None]
    out = .5 * (2 * b + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u * u + (3 * b - 3 * c + d - a) * u ** 3)
    return np.vstack((out.reshape(-1, p.shape[1]), p[-1]))


def cord(P, points, radii, k=0., n=5):
    """A tapering strand through the points."""
    row = np.column_stack([np.asarray(points, np.float64), np.broadcast_to(np.asarray(radii, np.float64), (len(points),))])
    row = spline(row, n)
    out = None
    for a, b in zip(row[:-1], row[1:]):
        d = rod(P, a[:3], b[:3], a[3], b[3])
        out = d if out is None else (smin(out, d, k) if k else np.minimum(out, d))
    return out


def strap(P, points, radii, flat, face, k=0., n=4):
    """A strand that is `flat` times thinner toward `face`, such as a sheet of muscle."""
    row = np.column_stack([np.asarray(points, np.float64), np.broadcast_to(np.asarray(radii, np.float64), (len(points),))])
    row, face, s, out = spline(row, n), norm(face), 1 / flat ** 2, None
    for a, b in zip(row[:-1], row[1:]):
        d = (b[:3] - a[:3]).astype(R)
        w = P - a[:3].astype(R)
        size = max(1e-6, float(d @ d))
        t = ((w @ d) / size).clip(0, 1)
        w = w - t[:, None] * d
        h = (w @ norm(face - d * float(face @ d) / size)) ** 2
        w = np.einsum('ij,ij->i', w, w)
        r = np.sqrt(w + (s - 1) * h)
        r = r * (r - a[3] - (b[3] - a[3]) * t) / np.sqrt(np.maximum(w + (s * s - 1) * h, 1e-6))
        out = r if out is None else (smin(out, r, k) if k else np.minimum(out, r))
    return out


def fibre(q, keys, n=6):
    """A muscle that runs along a bone, given as (down the bone, out, front, radius) in a
    limb's own frame. Smoother and quicker than a cord. Beyond its ends it dives inward."""
    z, x, y, r = spline(keys, n).T
    at = q[:, 2]
    over = np.maximum(np.maximum(z[0] - at, at - z[-1]), 0)
    d = np.hypot(q[:, 0] - np.interp(at, z, x), q[:, 1] - np.interp(at, z, y)) - np.interp(at, z, r) + over
    return d.astype(R)


def axes(forward, up=(0, 0, 1)):
    """Columns: side, up, forward. Points times this become local (side, up, forward)."""
    f = norm(forward)
    s = np.cross(f, np.asarray(up, R))
    s = norm(s)
    return np.column_stack([s, np.cross(s, f), f]).astype(R)


def turned(yaw=0, pitch=0, roll=0):
    """Rotation matrix in degrees: roll about Y, pitch about X, yaw about Z."""
    a, b, c = (np.deg2rad(v) for v in (yaw, pitch, roll))
    z = np.array([[cos(a), -sin(a), 0], [sin(a), cos(a), 0], [0, 0, 1]])
    x = np.array([[1, 0, 0], [0, cos(b), -sin(b)], [0, sin(b), cos(b)]])
    y = np.array([[cos(c), 0, sin(c)], [0, 1, 0], [-sin(c), 0, cos(c)]])
    return (z @ x @ y).astype(R)


def box(P, half, r=0.):
    q = np.abs(P) - (np.asarray(half, R) - r)
    return length(np.maximum(q, 0)) + np.minimum(q.max(-1), 0) - r


def brick(P, half, c):
    """A box with chamfered edges."""
    q = np.abs(P) - np.asarray(half, R)
    return cmax(cmax(q[:, 0], q[:, 1], c), q[:, 2], c)


def outline(q, points):
    """Signed distance in the plane to a closed polygon."""
    v = np.asarray(points, R)
    d = np.full(len(q), 1e9, R)
    inside = np.zeros(len(q), bool)
    for i in range(len(v)):
        a, b = v[i], v[i - 1]
        e, w = b - a, q - a
        t = np.clip((w @ e) / max(1e-9, float(e @ e)), 0, 1)
        x = w[:, 0] - t * e[0]
        y = w[:, 1] - t * e[1]
        d = np.minimum(d, x * x + y * y)
        c1, c2, c3 = q[:, 1] >= a[1], q[:, 1] < b[1], e[0] * w[:, 1] > e[1] * w[:, 0]
        flip = (c1 & c2 & c3) | (~c1 & ~c2 & ~c3)
        inside ^= flip
    return np.where(inside, -1, 1) * np.sqrt(d)


def nearest(P, points, r):
    out = np.full(len(P), 1e9, R)
    for p in points:
        out = np.minimum(out, ((P - arr(*p)) ** 2).sum(-1))
    return np.sqrt(out) - r


# Plates over a form. `edge` is the outline, negative where there is steel.
def plate(form, edge, lift, thick, bevel=.18):
    return cmax(np.abs(form - lift) - thick * .5, edge, bevel)


def rim(form, edge, lift, r, inset=0.):
    return np.sqrt((form - lift) ** 2 + (edge + inset) ** 2) - r


def border(form, edge, lift, thick, width, bevel=.12, over=.22):
    """A band along the edge of a plate. It is thicker than the plate and wraps its rim."""
    return cmax(np.abs(form - lift) - thick * .5, np.abs(edge + (width - over) * .5) - (width + over) * .5, bevel)


def carve(shape, lo, hi, step, adapt=0., settle=2):
    """Cast a shape in the box from lo to hi. Work only near its surface."""
    import openvdb
    B = 8
    lo, hi = np.asarray(lo, np.float64), np.asarray(hi, np.float64)
    blocks = np.maximum(1, np.ceil((hi - lo) / (step * B)).astype(int))
    grid = np.stack(np.meshgrid(*[np.arange(b) for b in blocks], indexing='ij'), -1).reshape(-1, 3)
    d = shape((lo + (grid + .5) * B * step).astype(R))
    field = np.empty(tuple(blocks * B), R)
    # Fill whole blocks by broadcasting their sign into the grid.
    x, y, z = blocks
    field.reshape(x, B, y, B, z, B)[:] = (np.sign(d) * (step * 3)).reshape(x, 1, y, 1, z, 1)
    near = grid[np.abs(d) < B * step * .87 * 1.5 + step]
    if not len(near):
        raise ValueError('Nothing to cast here')
    cell = np.stack(np.meshgrid(*[np.arange(B)] * 3, indexing='ij'), -1).reshape(-1, 3)
    # Each block expands to 512 positions and several temporary arrays.
    # Keep about 30,000 samples together while evaluating the shape.
    for part in np.array_split(near, max(1, len(near) // 60)):
        at = (part[:, None, :] * B + cell[None]).reshape(-1, 3)
        field[tuple(at.T)] = shape((lo + at * step).astype(R))
    np.clip(field, -step * 3, step * 3, out=field)
    vdb = openvdb.FloatGrid(step * 3)
    vdb.copyFromArray(field)
    v, tri, quad = vdb.convertToPolygons(0., adapt)
    v = (lo + v * step).astype(R)
    # Marching rounds every corner. Walk each point back onto the true surface.
    e = step * .25
    for _ in range(settle):
        at = shape(v)
        slope = np.stack([shape(v + arr(*o)) - shape(v - arr(*o)) for o in ((e, 0, 0), (0, e, 0), (0, 0, e))], -1) / (2 * e)
        size = np.maximum(.25, (slope * slope).sum(-1))
        v = v - np.clip(at / size, -step * .7, step * .7)[:, None] * slope
    faces = [tuple(map(int, f)) for f in quad] + [tuple(map(int, f)) for f in tri]
    if volume(v, faces) < 0:
        # Unreal hides the side that faces away, so this would look like a hollow figure.
        raise ValueError('A cast came out inside out')
    return v, faces


def volume(v, faces):
    """What a closed surface holds. It is negative when the faces look inward."""
    p = v.astype(np.float64)
    corner = np.array([(f[0], a, b) for f in faces for a, b in zip(f[1:-1], f[2:])], int).reshape(-1, 3)
    a, b, c = p[corner[:, 0]], p[corner[:, 1]], p[corner[:, 2]]
    return float(np.einsum('ij,ij->i', a, np.cross(b, c)).sum() / 6)


def sheet(surface, nu, nv, thick):
    """Cloth. surface(u, v) gives points for flat arrays from 0 to 1. It has two sides."""
    u, v = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv), indexing='ij')
    p = surface(u.ravel(), v.ravel()).reshape(nu, nv, 3)
    du, dv = np.gradient(p, axis=0), np.gradient(p, axis=1)
    n = np.cross(du, dv)
    n /= np.maximum(1e-6, np.linalg.norm(n, axis=-1, keepdims=True))
    t = np.broadcast_to(np.asarray(thick, np.float64), (nu, nv))[..., None] if np.ndim(thick) else thick
    front, back = (p + n * t * .5).reshape(-1, 3), (p - n * t * .5).reshape(-1, 3)
    at = np.arange(nu * nv).reshape(nu, nv)
    a = np.stack([at[:-1, :-1], at[1:, :-1], at[1:, 1:], at[:-1, 1:]], -1).reshape(-1, 4)
    k = nu * nv
    faces = [tuple(map(int, f)) for f in a] + [tuple(int(i) + k for i in f[::-1]) for f in a]
    loop = list(at[:, 0]) + list(at[-1, 1:]) + list(at[-2::-1, -1]) + list(at[0, -2:0:-1])
    for i in range(len(loop)):
        a, b = int(loop[i]), int(loop[(i + 1) % len(loop)])
        faces.append((b, a, a + k, b + k))
    uv = np.stack([u.ravel(), v.ravel()], -1)
    return np.vstack([front, back]).astype(R), faces, np.vstack([uv, uv])
