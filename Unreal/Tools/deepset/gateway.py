"""The Gateway at the bottom of the Deep: a ring that the root has grown, and the morning behind it."""
import numpy as np

from fabrics import Finish

from . import mason, noise, root, works
from .kit import Clay, Model, linear, mix
from .kit import step as smooth
from .mason import Stuff
from .relics import HUES

# Everything is told from the middle of the ring.
RING, OPEN, FOOT = 272., 238., -318.


def ring(name):
    rng = np.random.default_rng(30)
    made = Model(name)
    clay = Clay((-96, -560, FOOT - 24), (150, 560, 480), 4.2)
    n = 5
    for k in range(n):
        def strand(p, k=k):
            a = np.arctan2(p[..., 2], p[..., 1])
            q = np.hypot(p[..., 1], p[..., 2])
            twine = a * 7 + k * 2 * np.pi / n
            r = 21 - 2.2 * k + 2.4 * np.sin(a * 5 + k)
            d = np.hypot(p[..., 0] - 25 * np.sin(twine), q - RING - 24 * np.cos(twine))
            around = np.arctan2(p[..., 0] - 25 * np.sin(twine), q - RING - 24 * np.cos(twine)) + a * 3
            return d - r - 1.9 * np.abs(np.cos(around * 2.5 + 2 * np.sin(a * 9))) + 1
        clay.add(strand, (-60, -345, -345), (60, 345, 345), 1000 * root.BARK + k, 3.5, pad=0)
    # It holds on to floor, rock and nothing at all.
    for k, a in enumerate(np.radians([198, 214, 232, 252, 288, 308, 326, 342, 12, 34, 58, 80, 102, 124, 148, 168])):
        c, s = np.cos(a), np.sin(a)
        at = np.array([rng.uniform(-14, 24), c * 286, s * 286])
        if s < -.25:  # Down to the floor and along it.
            out = c * rng.uniform(150, 260)
            foot = np.array([rng.uniform(-70, 50), at[1] + out * .5, FOOT + 12])
            points = [at, at + (rng.uniform(-10, 10), c * 46, s * 30), foot, foot + (rng.uniform(-60, 30), out * .5, -9), foot + (rng.uniform(-60, 40), out, -34)]
        else:
            long = rng.uniform(120, 215)
            points = [at, at + np.array([10, c * .5, s * .5 + .1]) * (1, long, long), at + np.array([rng.uniform(10, 60), c * .95 + .1 * s, s * .85 + .2]) * (1, long, long), at + np.array([rng.uniform(20, 100), c * 1.4, s * 1.15 + .12]) * (1, long, long)]
        root.limb(clay, rng, points, rng.uniform(17, 27), 4, 1000 * root.BARK + 20 + k, 14, 4)
    pale = linear(0xb890a4)

    def shade(p, n_, dye, part, edge, cavity):
        q = np.hypot(p[:, 1], p[:, 2])
        return mix(dye, pale * (.6 + .5 * edge)[:, None], .42 * smooth(330, 250, q))
    p = made.clay(clay, root.BARK_PAINTS, shade=shade, keep=lambda p: p[:, 2] > FOOT - 18)
    q = np.hypot(p[:, 1], p[:, 2])
    a, b, _ = noise.cells(p * .022 + .3 * noise.fbm(p * .02, 2, 3)[:, None], 6)
    vein = np.clip(1 - (b - a) / .07, 0, 1) * smooth(400, 285, q)
    lip = smooth(256, 243, q)
    made.parts['ember'][-1] = np.clip(.55 * vein + .6 * lip, 0, .8).astype(np.float32)
    # Six stones, one for every core. All of them had to wake before this opened.
    gold = Stuff(0xe0b070, line=.7, finish=Finish('Gold'))
    for i, hue in enumerate(HUES.values()):
        a = np.pi / 2 - np.pi / 6 - np.pi / 3 * i
        c, s = np.cos(a), np.sin(a)
        at = np.array([-44, c * RING, s * RING])
        glass = Stuff(hue, wear=.2, line=.6, top=.1, vary=(4, .05, .05), glow=.85, finish=Finish('Crystal'))
        mason.hull(made, [at + (x, c * u - s * v, s * u + c * v) for x, w in ((-15, .55), (0, 1), (10, .7)) for u, v in ((-24 * w, 0), (24 * w, 0), (0, -15 * w), (0, 15 * w), (13 * w, 11 * w), (-13 * w, 11 * w), (13 * w, -11 * w), (-13 * w, -11 * w))],
                   glass, rng, bevel=1.6, inset=0, grain=9, hide=())
        t = np.linspace(0, 2 * np.pi, 21)
        works.tube(made, [at + (-1, c * 27 * np.cos(x) - s * 18 * np.sin(x), s * 27 * np.cos(x) + c * 18 * np.sin(x)) for x in t], 4.2, gold, rng, sides=7)
        for w in (-1, 1):
            works.tube(made, [at + (-2, c * 26 * w, s * 26 * w), at + (-9, c * 21 * w, s * 21 * w), at + (-15, c * 13 * w, s * 13 * w)], [3.4, 3, 1.6], gold, rng, sides=6)
    # Three steps, as if somebody had always known that people would come.
    stone, trim = Stuff(0x8f7aa4, 0xb094b8, vary=(8, .04, .05), line=.42, top=.30, finish=Finish('Stone')), Stuff(0x6a5480, line=.4, finish=Finish('Stone'))
    for k, (deep, wide, high) in enumerate(((112, 218, 16), (78, 184, 32), (44, 150, 48))):
        y = -wide
        while y < wide:
            w = min(rng.uniform(58, 96), wide - y)
            if wide - y - w < 30:
                w = wide - y
            mason.hull(made, [(x, yy, z) for x in (-deep + rng.uniform(-3, 3), 40) for yy in (y + 1.4, y + w - 1.4) for z in (FOOT - 6, FOOT + high + rng.uniform(-1.5, 1))], stone if rng.random() < .8 else trim, rng, bevel=3, inset=4, grain=26,
                       chips=int(rng.random() < .4), hide=((0, 0, -1), (1, 0, 0)))
            y += w
    return made


# The other side is a real country. Every point of the opening is a ray into it. Lengths are in meters.
EYE, SUN = np.array([0., 0., 21.]), np.array([.46, .74, .40]) / np.linalg.norm([.46, .74, .40])
SHINE = .72  # Any brighter, and the sky burns out behind the ring.
TREE = np.array([330., 62.])  # The young world tree stands on its own hill.


def _path(x):
    """How far to the right the path runs at a distance."""
    t = np.clip(x / TREE[0], 0, 1)
    return TREE[1] * t ** 1.3 + 30 * np.sin(t * 6.6) * t * (1 - t) * 1.9


def _river(x):
    return -120 - 60 * np.sin(x * .0052 + .4) - .05 * x


def _land(x, y, fine=True):
    """The height of the ground."""
    at = np.stack([x, y, x * 0], 1).astype(np.float32)
    far = smooth(620, 2300, x)
    ground = 15 * noise.fbm(at / 210, 3, 41) + .012 * np.abs(y)
    ground += 34 * np.exp(-((x - TREE[0]) ** 2 + (y - TREE[1]) ** 2) / 105. ** 2)
    ground -= 14 * np.exp(-((y - _river(x)) / 34) ** 2) * smooth(120, 260, x)
    # Mountains on both sides, and one that is higher than all of them.
    d = np.hypot(x - 3300, (y + 760) * 1.1)
    peak = np.clip(1 - d / 1250, 0, 1)
    # The hills and mountains have no effect before their respective ramps.
    mountains = (far > 0) | (peak > 0)
    sharp = np.zeros(len(x), np.float32)
    if mountains.any():
        sharp[mountains] = noise.ridged(at[mountains] / 1150 + np.float32([.35, .2, 0]), 5 if fine else 4, 47, .5)
    wall = np.clip(sharp - .52, 0, 1) * 1750 * far * (.40 + .60 * smooth(60, 900, np.abs(y + 130)))
    wall = np.maximum(wall, 1180 * peak ** 1.25 * (.72 + .5 * sharp))
    foot = 120 * smooth(420, 900, x)
    hills = foot > 0
    if hills.any():
        foot[hills] *= noise.fbm(at[hills] / 380 + 3, 3, 53).clip(0)
    return ground + foot + wall


_loom_left, _loom_right, _loom_gap = -900., 640., 30.


def _loom(c, glow, ray, depth):
    """The Loom of Worlds. Its threads come down out of the night, and what is woven of them is the land."""
    far, left, right, top = 1650., _loom_left, _loom_right, 1120.
    reach = far / ray[:, 0]
    y, z = ray[:, 1] * reach, EYE[2] + ray[:, 2] * reach
    seen = (depth > reach) & (z > -60)

    def flat(h):
        return np.tile(linear(h), (len(y), 1))

    def lay(tone, shine, cover):
        nonlocal c, glow
        cover = np.clip(cover, 0, 1) * seen
        c, glow = mix(c, tone, cover), glow * (1 - cover) + shine * cover
    grain = noise.fbm(np.stack([y / 40, z / 170, y * 0], 1).astype(np.float32), 3, 111)
    x = np.clip((y - left) / (right - left), 0, 1)
    lane = (y - left) / _loom_gap
    which = np.round(lane)
    near = np.abs(lane - which) * _loom_gap
    inside = (y > left + 40) & (y < right - 40)
    # The edge of what is woven. It is not straight, because some of the threads are longer than others.
    fell = 330 + 46 * np.sin(x * 7.4 + .6) + 7 * np.sin(which * 2.4)
    # Warp: every thread is a road that somebody can still take. It is brightest where it is being woven.
    pull = .5 + .5 * np.sin(which * 5.1)
    close = np.exp(-np.maximum(z - fell, 0) / 210)
    lay(flat(0xff9a2e), .50 + .3 * close, .30 * smooth(15, 2, near) * inside * close * (z > fell))
    lay(mix(flat(0xe8901c), flat(0xffd678), np.clip(.35 * pull + .75 * close, 0, 1)), .72 + .5 * close, smooth(7, 2.5, near) * inside * (z > fell - 6) * (.45 + .30 * pull + .25 * close))
    # Weft: the light of all six, one flowing into the next, over a dark ground.
    hues = np.stack([linear(h) for h in HUES.values()])
    place = np.clip(x * 5.0 + .75 * np.sin(z / 105 + 3 * x), 0, 4.999)
    low = place.astype(int)
    hue = mix(hues[low], hues[low + 1], (place - low)) ** 1.35
    fall = z / 20 + .5 * np.sin(y / 85) + .2 * np.sin(y / 31 + 2)
    row = np.mod(fall, 1)
    over = np.mod(which + np.floor(fall), 2)  # Over one thread and under the next.
    bead = np.clip(1 - np.hypot(near / 19, (row - .5) * 2.1), 0, 1) ** .7
    folds = .5 + .5 * np.sin(y / 70 + 1.5 * np.sin(z / 120))
    woven = mix(hue * .22, np.clip(hue * 1.15, 0, 1), np.clip(bead * (.45 + .55 * over), 0, 1)) * (.55 + .45 * folds)[:, None]
    lay(woven, .74 + .2 * bead, inside * smooth(fell + 3, fell - 3, z))
    lay(flat(0xfff2c0), 1.15, .9 * inside * smooth(13, 3, np.abs(z - fell)))
    # Two posts higher than any mountain, and the beam that carries it all. Only their edges have light.
    light = np.clip(.5 + .7 * grain, 0, 1)
    wood = mix(flat(0x120e30), flat(0x3a2450), light)
    for post, side in ((left, 1), (right, -1)):
        wide = 46 + 95 * np.exp(-np.maximum(z + 20, 0) / 170) + 22 * smooth(top - 190, top + 40, z)
        lean = post + side * 26 * np.sin(z / 260)
        off = (y - lean) / wide
        rim = smooth(.45, .95, off * side)
        lay(mix(wood, flat(0xffb45c), .75 * rim), .62 + .3 * rim, smooth(1.03, .95, np.abs(off)) * (z < top + 150 - 95 * np.abs(off)))
    sag = 70 * (2 * x - 1) ** 2
    height = (z - top + 60 - sag) / 44
    rim = smooth(-.35, -.95, height)
    lay(mix(wood, flat(0xffb45c), .75 * rim), .62 + .3 * rim, smooth(1.05, .92, np.abs(height)) * (y > left - 150) * (y < right + 150))
    return c, glow


def _view(u, v):
    """What somebody sees through the opening at u, v: color and brightness."""
    count = len(u)
    ray = np.stack([np.ones(count), u / 330, (v + 46) / 330], 1)
    ray /= np.linalg.norm(ray, axis=1)[:, None]

    def flat(c):
        return np.tile(linear(c), (count, 1))
    toward = np.clip(ray @ SUN, 0, 1)
    up = np.clip(ray[:, 2], 0, 1)
    sky = mix(mix(flat(0xffa65c), flat(0x8a5aa8), smooth(.0, .20, up)), mix(flat(0x33408e), flat(0x0c1440), smooth(.34, .74, up)), smooth(.12, .40, up))
    sky = mix(sky, flat(0xffd089), .62 * toward ** 7)
    who, _, star = noise.cells((ray * 60).astype(np.float32), 57)
    sky = mix(sky, flat(0xeaf4ff), smooth(.16, .06, who) * (star % 3 == 0) * smooth(.22, .5, up))
    # Clouds lie in one layer, so they get flatter towards the horizon.
    lie = np.stack([ray[:, 0], ray[:, 1], ray[:, 0] * 0], 1) / np.maximum(.05, ray[:, 2] + .06)[:, None]
    puff = noise.fbm((lie * 1.05 + 4).astype(np.float32), 5, 61)
    lit = noise.fbm((lie * 1.05 + 4 + SUN * .16).astype(np.float32), 5, 61)
    cover = smooth(.04, .24, puff) * smooth(.01, .10, up)
    sky = mix(sky, mix(flat(0x3a3478), flat(0xffb488), np.clip(.42 + 2.4 * (puff - lit), 0, 1)), .80 * cover)
    c, glow = sky, .62 + .35 * toward ** 8 - .16 * smooth(.2, .6, up)

    # Walk along every ray until it is under the ground, then look closer.
    where, before = np.full(count, 6.), np.full(count, 6.)
    hit = np.zeros(count, bool)
    for _ in range(300):
        live = np.flatnonzero(~hit & (where < 6200))
        if not len(live):
            break
        q = EYE + ray[live] * where[live, None]
        over = q[:, 2] - _land(q[:, 0], q[:, 1])
        down = over < 0
        hit[live[down]] = True
        go = live[~down]
        before[go] = where[go]
        where[go] += np.clip(over[~down] * .5, .010 * where[go] + .35, 90)
    on = np.flatnonzero(hit)
    a, b, r = before[on], where[on], ray[on]
    for _ in range(9):
        m = (a + b) / 2
        q = EYE + r * m[:, None]
        under = q[:, 2] < _land(q[:, 0], q[:, 1])
        a, b = np.where(under, a, m), np.where(under, m, b)
    q = EYE + r * b[:, None]
    x, y, z = q.T
    e = np.maximum(.9, b * .0042)
    n = np.stack([_land(x - e, y) - _land(x + e, y), _land(x, y - e) - _land(x, y + e), 2 * e], 1)
    n /= np.linalg.norm(n, axis=1)[:, None]
    # Does something stand between here and the sun?
    shade = np.ones(len(on))
    for s in (.03, .07, .13, .22, .36, .55):
        w = q + SUN * (s * b + 8)[:, None]
        shade = np.minimum(shade, smooth(-.02, .03, (w[:, 2] - _land(w[:, 0], w[:, 1], False)) / (s * b + 8)))
    sun = np.clip(n @ SUN * 1.25 + .12, 0, 1) * (.18 + .82 * shade)

    def tone(dark, light, k):
        return mix(np.tile(linear(dark), (len(on), 1)), np.tile(linear(light), (len(on), 1)), k)
    at = q.astype(np.float32)
    patch = np.clip(.5 + .9 * noise.fbm(at / 26, 4, 67), 0, 1)
    grass = tone(0x17513f, 0x9fc53a, np.clip(sun * .85 + .30 * (patch - .5), 0, 1))
    grass = mix(grass, tone(0x3a6b3a, 0xf0d868, sun), .55 * smooth(.45, .8, patch))
    # Woods gather in the hollows.
    wood = smooth(.03, .16, noise.fbm(at / 95 + 9, 3, 71)) * smooth(70, 150, x) * smooth(2100, 700, x) * smooth(150, 60, z)
    crowns = np.clip(.5 + 1.3 * noise.fbm(at / 9, 2, 73), 0, 1)
    grass = mix(grass, tone(0x0f3a38, 0x5f9a3c, np.clip(sun * .8 * crowns + .12, 0, 1)), wood * .92)
    rock = tone(0x3a4674, 0xe2a878, np.clip(sun + .25 * (patch - .5), 0, 1))
    steep = smooth(.86, .62, n[:, 2])
    c2 = mix(grass, rock, np.maximum(steep, smooth(130, 260, z)) * smooth(40, 90, z))
    snow = smooth(330, 440, z + 90 * noise.fbm(at / 130, 3, 79)) * smooth(.30, .55, n[:, 2])
    c2 = mix(c2, tone(0x6f8cd0, 0xfffaf0, np.clip(sun * 1.15, 0, 1)), snow)
    wet = np.exp(-((y - _river(x)) / 13) ** 4) * smooth(130, 240, x) * smooth(1500, 1100, x)
    c2 = mix(c2, tone(0x3f9fc0, 0xe8fbff, np.clip(.35 + .9 * noise.fbm(at * np.float32([.02, .12, 0]), 3, 83), 0, 1)), wet * .95)
    # The threads of the Loom go on as roads of light, over the hills and to wherever somebody stands.
    line = (y - _loom_left) / (2 * _loom_gap)
    off = np.abs(line - np.round(line)) * 2 * _loom_gap
    goes = smooth(5 + x * .0052, 1.5 + x * .0018, off + 9 * np.abs(noise.fbm(at / 60, 2, 97))) * smooth(120, 520, x) * smooth(1750, 1600, x) * smooth(150, 60, z) * (y > _loom_left) * (y < _loom_right)
    c2 = mix(c2, tone(0xf09a24, 0xffdc80, np.clip(.4 + sun, 0, 1)), .9 * goes)
    # The path that leads there from here.
    wide = 3.4 + 1.0 * noise.fbm(at / 7, 2, 87)
    road = smooth(1.15, .75, np.abs(y - _path(x)) / wide) * (x < TREE[0])
    c2 = mix(c2, tone(0x7a5a3c, 0xffe2a4, np.clip(.25 + sun * .75 * (.7 + .6 * patch), 0, 1)), .95 * road)
    # Flowers, in drifts, as far as they can be told apart.
    drift = smooth(.02, .2, noise.fbm(at / 30 + 5, 2, 89)) * smooth(150, 60, b) * (1 - road)
    f1, _, who = noise.cells(at / 2.1, 91)
    petals = np.stack([linear(h) for h in (0xfff6de, 0xff9ec4, 0xffd24a, 0xb79aff)])[who % 4]
    c2 = mix(c2, petals * (.45 + .55 * sun)[:, None], drift * (f1 < .34))
    # Air: warm towards the sun, blue away from it.
    haze = 1 - np.exp(-(b / 3000) ** 1.25)
    c2 = mix(c2, mix(np.tile(linear(0x5a58a8), (len(on), 1)), np.tile(linear(0xffb878), (len(on), 1)), toward[on] ** 3), .74 * haze)
    c = c.copy()
    c[on] = c2
    # Dusk lies on everything that the low sun does not reach.
    c[on] = mix(c[on] * np.float32([.42, .50, .92]), c[on] * np.float32([1.06, .92, .74]), np.clip(sun * 1.1 + goes, 0, 1))
    glow[on] = np.maximum(.40 + .36 * sun, 1.05 * goes)
    c, glow = _loom(c, glow, ray, np.where(hit, where, 1e9))
    # The young world tree, in front of all that.
    foot = _land(TREE[:1], TREE[1:])[0]
    k = TREE[0]
    ty, tz = ray[:, 1] / ray[:, 0] * k - TREE[1], EYE[2] + ray[:, 2] / ray[:, 0] * k - foot
    bend = 5 * np.sin(tz * .035)
    stem = 7.5 * (1 - .45 * np.clip(tz / 95, 0, 1)) + 9 * np.exp(-np.maximum(tz + 3, 0) / 7)
    trunk = smooth(1.06, .9, np.abs(ty - bend) / stem) * (tz > -9) * (tz < 92)
    c = mix(c, mix(flat(0x3a2a34), flat(0xe0a468), np.clip(.40 + .5 * (ty - bend) / stem + .3 * noise.fbm(np.stack([ty * .5, tz * .05, tz * 0], 1), 3, 95), 0, 1)), trunk)
    glow = np.where(trunk > .5, .74, glow)
    for i, (oy, oz, size) in enumerate(((-34, 84, 27), (36, 88, 30), (-14, 112, 34), (20, 122, 30), (0, 82, 26), (-52, 96, 17), (57, 103, 17), (4, 142, 22))):
        py, pz = (ty - oy) / size, (tz - oz) / (size * .78)
        at = np.stack([py * 1.6, pz * 1.6, py * 0 + i * 5], 1).astype(np.float32)
        leaf = np.hypot(py, pz) + .34 * noise.fbm(at * 1.4, 3, 97)
        inside = smooth(1.0, .93, leaf)
        lift = np.clip(.34 + .42 * py + .44 * pz + .55 * noise.fbm(at * 2.4, 3, 99), 0, 1)
        c = mix(c, mix(mix(flat(0x1f5a50), flat(0x86b848), np.clip(lift * 1.7, 0, 1)), flat(0xfff09a), smooth(.55, 1, lift)), inside)
        glow = glow * (1 - inside) + inside * (.66 + .34 * lift)
    return c, glow


def way(name):
    """The other side. It opens from its middle, so `order` grows outwards."""
    made = Model(name)
    line = np.linspace(-250, 250, 641)
    u, v = np.meshgrid(line, line, indexing='ij')
    q = np.hypot(u, v)
    y, z = u.ravel(), v.ravel()
    c, glow = np.zeros((len(y), 3)), np.zeros(len(y))
    # A crown or the edge of the cloth would run in steps from point to point. So every point takes the mean of four looks around it.
    seen, near = np.flatnonzero(q.ravel() < 252), .29 * (line[1] - line[0])
    for some in np.array_split(seen, 8):
        looks = [_view(y[some] + a, z[some] + b) for a, b in ((-near, -.4 * near), (.4 * near, -near), (near, .4 * near), (-.4 * near, near))]
        c[some], glow[some] = sum(look[0] for look in looks) / 4, sum(look[1] for look in looks) / 4
    # Close to the ring the air is still the air of the Void.
    c = mix(c, np.tile(linear(0xffa8e4), (len(y), 1)), .5 * smooth(214, 247, q.ravel()))
    k = np.arange(u.size).reshape(u.shape)
    quads = np.stack([k[:-1, :-1], k[1:, :-1], k[1:, 1:], k[:-1, 1:]], -1).reshape(-1, 4)
    keep = q.ravel()[quads].max(1) < 249
    used = np.unique(quads[keep])
    index = np.zeros(u.size, np.int64)
    index[used] = np.arange(len(used))
    made.join(np.zeros((0, 3), int), index[quads[keep]], point=np.stack([np.full(u.size, 14.), y, z], 1)[used], normal=(-1, 0, 0), dye=np.clip(c, 0, 1)[used], rough=1., spec=0., wear=0., glow=(glow * SHINE)[used],
              order=(q.ravel() / 250)[used])
    return made
