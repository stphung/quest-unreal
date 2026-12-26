"""Things that people made: cloth, iron, timber, lamps, and the hoist."""
import numpy as np

from .kit import Clay, Paint, box, capsule, linear, mix, noise
from .kit import step as smooth

IRON = Paint(0x0f1020, 0x3b3e55, 0x9aa0b4, rough=.55, metal=.45, spec=.4, jitter=.05, edge=.6)
BRONZE = Paint(0x2b1512, 0xa3632d, 0xf2c071, rough=.46, metal=.5, spec=.45, jitter=.04, edge=.6)
WOOD = Paint(0x1e1016, 0x744a33, 0xc9945c, rough=.86, jitter=.16, edge=.5)
ROPE = Paint(0x2a1c1a, 0x94704a, 0xdcbf8a, rough=.95, jitter=.05, edge=.4)
FLAME = Paint(0xff5a14, 0xffa433, 0xfff0b0, rough=1, jitter=0, edge=0, glow=2.6, wear=0)


def sheet(model, at, *, dye, rough=.93, wear=1., glow=0., metal=0., order=0., thick=2.2):
    """A cloth or plate from a grid of points (rows, columns, 3) with its colors."""
    rows, cols = at.shape[:2]
    p = at.reshape(-1, 3).astype(np.float32)
    du = np.gradient(at, axis=1).reshape(-1, 3)
    dv = np.gradient(at, axis=0).reshape(-1, 3)
    n = np.cross(du, dv)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
    i = np.arange(rows * cols).reshape(rows, cols)
    quads = np.stack([i[:-1, :-1], i[:-1, 1:], i[1:, 1:], i[1:, :-1]], -1).reshape(-1, 4)
    if n[:, 0].mean() > 0:
        n, quads = -n, quads[:, ::-1]
    spec = float(np.interp(rough, [.38, .88], [.47, .12]))
    dye = dye.reshape(-1, 3)
    model.join(np.zeros((0, 3)), quads, point=p + n * thick / 2, normal=n, dye=dye, rough=rough, wear=wear, glow=glow, metal=metal, spec=spec, order=order)
    model.join(np.zeros((0, 3)), quads[:, ::-1], point=p - n * thick / 2, normal=-n, dye=dye * .6, rough=rough, wear=wear, glow=glow, metal=metal, spec=spec, order=order)


def banner(model, at, wide, long, *, cloth=(0x14162e, 0x2c3563, 0x5b6ba0), trim=0xd99a48, sign='diamond', seed=0, order=0., torn=.0, sway=9.):
    """Hangs from a rod with bronze tips. `at` is the middle of the rod."""
    rng = np.random.default_rng(seed)
    cols, rows = max(12, int(wide / 2.4)), max(24, int(long / 3))
    u, v = np.meshgrid(np.linspace(-1, 1, cols), np.linspace(0, 1, rows))
    fold = np.sin(u * 5.2 + rng.uniform(0, 6) + v * .8) * (1.2 + 3.6 * v) + sway * .3 * np.sin(v * 3 + rng.uniform(0, 6)) * v
    length = long * (1 - .16 * np.abs(u) ** 1.0)  # A point in the middle.
    x = at[0] - 4 + fold - 5 * v
    y = at[1] + u * wide / 2 * (1 - .07 * v) + 1.5 * np.sin(v * 7)
    z = at[2] - v * length
    grid = np.stack([x, y, z], -1)
    if torn:
        z += torn * long * np.maximum(0, noise.fbm(np.stack([u.ravel() * 4 + seed, u.ravel() * 0, u.ravel() * 0], 1), 2, seed)).reshape(z.shape) * v ** 5
        grid[..., 2] = z
    light = .52 + .32 * np.cos(u * 5.2 + v * .8) * v - .22 * v + .12 * noise.fbm(grid.reshape(-1, 3) * .06, 3, seed).reshape(u.shape)
    from .kit import ramp
    dye = ramp(cloth, light.ravel()).reshape(rows, cols, 3)
    gold = np.abs(np.abs(u) - .80) < .055
    gold |= np.abs(v * length / long - (.93 - .16 * np.abs(u))) < .012
    dye = np.where(gold[..., None], linear(trim) * (.55 + .8 * light[..., None]), dye)
    dx, dz = u * wide / 2, (v - .42) * long
    if sign == 'diamond':
        q = np.abs(dx) / (wide * .21) + np.abs(dz) / (wide * .34)
        dye = np.where(((q < 1) & (q > .72) | (q < .4))[..., None], linear(trim) * (.7 + .8 * light[..., None]), dye)
    sheet(model, grid, dye=dye, order=order)
    rod = Clay((at[0] - 9, at[1] - wide / 2 - 16, at[2] - 9), (at[0] + 9, at[1] + wide / 2 + 16, at[2] + 9), 1.5)
    rod.add(lambda p: capsule(p, (at[0], at[1] - wide / 2 - 5, at[2]), (at[0], at[1] + wide / 2 + 5, at[2]), 2.6), rod.low, rod.low + rod.dims * rod.voxel, 0)
    for s in (-1, 1):
        rod.add(lambda p, s=s: np.abs(p - np.array([at[0], at[1] + s * (wide / 2 + 8), at[2]], np.float32)).sum(-1) * .62 - 4.4, rod.low, rod.low + rod.dims * rod.voxel, 1000)
    model.clay(rod, {0: IRON, 1: BRONZE}, order=order)


def flame(clay, at, size, part):
    """A tongue of fire, drawn as painters do: fat below, two licks above."""
    at = np.asarray(at, np.float32)

    def shape(p):
        q = (p - at) / size
        z = q[..., 2]
        lean = .16 * np.sin(z * 2.2 + at[1])
        w = .56 * np.sqrt(np.clip(z + .5, 0, 2)) * np.clip(1.62 - z, 0, 2) ** 1.05 * .72
        d = np.hypot(q[..., 0] * 1.05, q[..., 1] - lean * z) - w
        lick = np.hypot(q[..., 0], q[..., 1] + .34 + .12 * z) - .24 * np.clip(1.05 - z, 0, 1) * (z > -.4)
        return np.minimum(d, lick) * size * .72
    clay.add(shape, at - size * 1.1, at + size * np.array([1, 1, 1.75]), part)


def torch(model, at, *, size=1., order=0., wall=26.):
    """An iron basket on a wall bracket. The fire itself is a part of it."""
    x, y, z = at
    c = Clay((x - 24 * size, y - 26 * size, z - 62 * size), (x + wall + 4, y + 26 * size, z + 58 * size), 1.7 * size ** .5)
    lo, hi = c.low, c.low + c.dims * c.voxel
    c.add(lambda p: capsule(p, (x, y, z - 56 * size), (x, y, z - 6 * size), 3.2 * size, 5.4 * size), lo, hi, 0)
    c.add(lambda p: capsule(p, (x, y, z - 34 * size), (x + wall, y, z - 44 * size), 3 * size), lo, hi, 0, 3)
    c.add(lambda p: box(p - np.array([x + wall, y, z - 44 * size], np.float32), (3.4, 9 * size, 17 * size), 2), lo, hi, 1000)

    def basket(p):
        q = p - np.array([x, y, z], np.float32)
        r = np.hypot(q[..., 0], q[..., 1])
        rim = 9.5 * size + 7 * size * np.clip((q[..., 2] + 10 * size) / (20 * size), 0, 1)
        d = np.maximum(np.abs(r - rim) - 1.9 * size, np.abs(q[..., 2]) - 11 * size)
        a = np.arctan2(q[..., 1], q[..., 0])
        slot = np.abs(np.mod(a * 6 / (2 * np.pi), 1) - .5) * 2 * np.pi / 6 * r - 2.4 * size
        return np.maximum(d, -np.maximum(slot * -1 + 2.2 * size * 0, np.abs(q[..., 2]) - 6.5 * size)) if False else d
    c.add(basket, (x - 22 * size, y - 22 * size, z - 14 * size), (x + 22 * size, y + 22 * size, z + 14 * size), 1000)
    model.clay(c, {0: IRON, 1: BRONZE}, order=order)
    f = Clay((x - 18 * size, y - 20 * size, z - 14 * size), (x + 18 * size, y + 20 * size, z + 52 * size), 1.9 * size ** .5)
    flame(f, (x, y, z + 6 * size), 25 * size, 0)
    first = model.count
    model.clay(f, {0: FLAME}, order=order, shade=lambda p, n, dye, *_: mix(np.broadcast_to(linear(0xfff3c4), dye.shape), np.broadcast_to(linear(0xff6a17), dye.shape),
               smooth(-6 * size, 44 * size, p[:, 2] - z) * .75 + .5 * (1 - np.abs(n[:, 0]))))
    return first


def chain(clay, a, b, link=13., thick=1.9, part=0, slack=0.):
    a, b = np.asarray(a, np.float32), np.asarray(b, np.float32)
    count = max(2, int(np.linalg.norm(b - a) / (link * .72)))
    for i in range(count + 1):
        t = i / count
        at = a + (b - a) * t - np.array([0, 0, slack * 4 * t * (1 - t)], np.float32)
        t2 = min(1, t + .01)
        way = (a + (b - a) * t2 - np.array([0, 0, slack * 4 * t2 * (1 - t2)], np.float32)) - at if t < 1 else b - a
        way = way / max(np.linalg.norm(way), 1e-4)
        side = np.cross(way, (1, .13, .1))
        side /= np.linalg.norm(side)
        if i % 2:
            side = np.cross(way, side)
        clay.add(lambda p, at=at, way=way, side=side: _link(p - at, way, side, link, thick), at - link, at + link, part)


def _link(q, way, side, link, thick):
    u, v = q @ way, q @ side
    w = q @ np.cross(way, side)
    long = np.maximum(np.abs(u) - link * .28, 0)
    ring = np.hypot(long, v) - link * .30
    return np.hypot(ring, w) - thick


def plank(clay, rng, a, b, wide, thick, part, up=(0, 0, 1), rough=.6, radius=1.6):
    """A board from a to b, sawn by hand."""
    a, b = np.asarray(a, np.float32), np.asarray(b, np.float32)
    way = b - a
    long = float(np.linalg.norm(way))
    way = way / long
    up = np.asarray(up, np.float32)
    up = up - way * (up @ way)
    up /= np.linalg.norm(up)
    side = np.cross(up, way)
    seed = int(rng.integers(1 << 30))
    mid = (a + b) / 2
    bow = rng.uniform(-.012, .012) * long

    def shape(p):
        q = p - mid
        u, v, w = q @ way, q @ side, q @ up
        w = w - bow * (1 - (2 * u / long) ** 2)
        d = box(np.stack([u, v, w], -1), (long / 2, wide / 2, thick / 2), radius)
        flat = np.stack([u.ravel() * .012, v.ravel() * .16, w.ravel() * .16], 1)
        return d + rough * (1.5 * noise.ridged(flat, 2, seed) - .9).reshape(d.shape)
    reach = np.abs(way) * long / 2 + np.abs(side) * wide / 2 + np.abs(up) * (thick / 2 + abs(bow))
    clay.add(shape, mid - reach, mid + reach, part)
