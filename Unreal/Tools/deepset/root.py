"""The one root that runs through every hall. A piece of it is one storey high
and meets itself above and below, so thirty of them make one root."""
import numpy as np

from fabrics import Finish

from .kit import Clay, Model, Paint, capsule, mix, noise, linear
from .kit import step as smooth

STEP = 760.
BARK, HEART, MOSS = range(3)
PAINTS = {
    BARK: Paint(0x170c16, 0x5d3a34, 0xc9905f, rough=.86, jitter=.0, edge=.62, wear=1.),
    HEART: Paint(0x5a1208, 0xd2501a, 0xffb04a, rough=.8, jitter=0, edge=.2, glow=.0),
}


# The original shaft segment also appears in the discovery film. Only the
# independently built hall and camp roots use the physical palette here.
BARK_PAINTS = {key: paint.finished(Finish('Bark')) for key, paint in PAINTS.items()}


def path(z):
    """The middle of the root. The game follows the same line."""
    a = 2 * np.pi * np.asarray(z, np.float32) / STEP
    return 330 + 20 * np.sin(a + .6), 62 + 34 * np.sin(a + 2.1)


def looped(f, s, scale):
    """Noise along the root that ends as it begins."""
    t = smooth(STEP * .72, STEP, s)
    return f(s) * (1 - t) + f(s - STEP) * t


def strand(p, turn, reach, thick, count, index, bark=5., seed=0, folds=5):
    """One of several wound together. All of them swap places once a storey."""
    shape = p.shape[:-1]
    p = p.reshape(-1, 3)
    z = p[:, 2]
    s = np.mod(z, STEP)
    a = 2 * np.pi * (index / count + turn * z / STEP / count)
    cx, cy = path(z)
    wave = np.cos(2 * np.pi * s / STEP)  # Widest where it passes a floor.
    q = reach * (1. + .26 * wave)
    r = thick * (1 + .13 * wave + .09 * np.sin(2 * np.pi * s / STEP * 2 + index * 2.1))
    dx, dy = p[:, 0] - cx - q * np.cos(a), p[:, 1] - cy - q * np.sin(a)
    around = np.arctan2(dy, dx) - turn * a * 1.4 + .5 * np.sin(2 * np.pi * s / STEP * 3 + index)
    d = np.hypot(dx, dy) - r
    if bark:
        near = np.abs(d) < 45
        s, around = s[near], around[near]

        def fibre(at, wide, long, octaves, k):
            return noise.ridged(np.stack([np.cos(around) * wide + index * 7, np.sin(around) * wide, at * long], 1), octaves, seed + index * 5 + k, .5)

        def loop(*how):
            t = smooth(STEP * .7, STEP, s)
            return fibre(s, *how) * (1 - t) + fibre(s - STEP, *how) * t
        fold = .5 + .5 * np.cos(around * folds + 1.6 * np.sin(2 * np.pi * s / STEP + index * 2))
        d[near] += bark * (1.5 * fold ** 1.7 + 1.9 * smooth(.62, .95, loop(1.9, .0065, 2, 0)) + .8 * smooth(.6, .95, loop(5.2, .016, 2, 9)) - 1.4)
    return d.reshape(shape)


def limb(clay, rng, points, r0, r1, part, melt=14., rough=4.5):
    """A root that wanders from point to point and thins out."""
    points = np.asarray(points, np.float32)
    # Rounded corners: every pair of points gets eight steps of a spline.
    line = []
    padded = np.vstack([2 * points[0] - points[1], points, 2 * points[-1] - points[-2]])
    for i in range(1, len(padded) - 2):
        a, b, c, d = padded[i - 1:i + 3]
        for t in np.linspace(0, 1, 7)[:-1]:
            line.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    line.append(points[-1])
    line = np.array(line, np.float32)
    n = len(line) - 1
    seed = int(rng.integers(1 << 30))
    for i in range(n):
        ra, rb = r0 + (r1 - r0) * (i / n) ** .8, r0 + (r1 - r0) * ((i + 1) / n) ** .8
        a, b = line[i], line[i + 1]

        def shape(p, a=a, b=b, ra=ra, rb=rb):
            d = capsule(p, a, b, ra, rb)
            flat = p.reshape(-1, 3)
            # Grooves run along the limb, not across it.
            way = (b - a) / max(np.linalg.norm(b - a), 1e-3)
            along = flat @ way
            cross = flat - along[:, None] * way
            grain = noise.ridged(cross * .075 + way * (along * .012)[:, None], 2, seed)
            return d + (rough * min(1, 1.6 * ra / r0)) * (1.6 * smooth(.6, .95, grain) - .5).reshape(d.shape)
        clay.add(shape, np.minimum(a, b) - ra - 4, np.maximum(a, b) + ra + 4, part, melt * ra / r0 if i else melt)


def body(seed=5, floor=True):
    rng = np.random.default_rng(seed)
    made = Model('Root')
    clay = Clay((60, -420, 0), (590, 560, STEP), 3.7)
    whole = (np.array([150, -140, 0]), np.array([520, 270, STEP]))
    for i in range(3):
        clay.add(lambda p, i=i: strand(p, 1, 60, 50, 3, i, 5.5, seed), *whole, BARK * 1000 + i, 3, pad=0)
    for i in range(4):
        clay.add(lambda p, i=i: strand(p, -1, 97, 14, 4, i, 2.2, seed + 40, 3), *whole, BARK * 1000 + 10 + i, 7, pad=0)
    if floor:
        cx, cy = path(0)
        # It holds on to the floor, and to the ceiling with thinner arms.
        for k, (angle, long, r) in enumerate(((205, 190, 34), (160, 215, 38), (118, 225, 32), (250, 235, 35), (285, 250, 30), (68, 230, 28), (20, 150, 26), (335, 160, 26))):
            a = np.radians(angle)
            u = np.array([np.cos(a), np.sin(a)])
            side = np.array([-u[1], u[0]]) * rng.uniform(-34, 34)
            base = np.array([cx, cy])
            limb(clay, rng, [(*(base + u * 40), 168 + rng.uniform(-20, 40)), (*(base + u * 98), 70), (*(base + u * long * .62 + side * .6), 20),
                             (*(base + u * long * .86 + side), 6), (*(base + u * long + side * 1.2), -20)], r, 9, BARK * 1000 + 20 + k, 20)
        for k, (side, high, long, r, back) in enumerate(((-1, 560, 330, 26, 60), (1, 596, 360, 28, 40), (-1, 640, 250, 19, -40), (1, 520, 215, 16, 90), (-1, 470, 170, 12, 100))):
            x, y = path(high - 120)
            limb(clay, rng, [(x, y + side * 40, high - 150), (x + back * .3, y + side * 105, high - 60), (x + back * .7, y + side * long * .6, high + 8 + rng.uniform(-12, 18)),
                             (x + back, y + side * long * .85, high + 26 + rng.uniform(-24, 24)), (x + back * 1.2, y + side * long, high + 60)], r, 4, BARK * 1000 + 40 + k, 16)
    ends = clay.points()
    clay.d = np.maximum(clay.d, -1e3)

    def shade(p, n, dye, part, edge, cavity):
        # Fire deep in the grooves: the closer to the middle, the brighter.
        return dye
    p = made.clay(clay, PAINTS, shade=shade, keep=lambda p: (p[:, 2] > -2) & (p[:, 2] < STEP + 2))
    # Where the strands press together, the ember shows through.
    d = np.stack([strand(p, 1, 60, 50, 3, i, 0, seed) for i in range(3)], 1)
    d.sort(1)
    close = (1 - smooth(2, 22, d[:, 1])) * (1 - smooth(4, 30, d[:, 0]))
    cx, cy = path(p[:, 2])
    a, b, _ = noise.cells(np.stack([p[:, 0] * .016, p[:, 1] * .016, np.mod(p[:, 2], STEP) * .0062], 1) + .25 * noise.fbm(p * .02, 2, 3)[:, None], 12)
    vein = np.clip(1 - (b - a) / .06, 0, 1) ** 1.2 * smooth(.12, .42, noise.fbm(p * .006, 2, 44) + .05)
    vein *= .8 * (np.hypot(p[:, 0] - cx, p[:, 1] - cy) < 150) * smooth(0, 60, p[:, 2]) * smooth(0, 60, STEP - p[:, 2])
    made.parts['ember'] = [np.clip(1.25 * close + .8 * vein, 0, 1.3).astype(np.float32)]
    heat = np.clip(close + .7 * vein, 0, 1)
    made.parts['dye'] = [np.clip(mix(made.field('dye'), linear(0x35100c), .75 * heat), 0, 1).astype(np.float32)]
    return made


def piece(name):
    trunk = body()
    trunk.name = name
    return trunk
