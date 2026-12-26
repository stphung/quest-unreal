"""Layer 30. The Root Cathedral, the Rootbound Guardian, and the gate.

"Beyond it is not a place. It is why places exist." """
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

reset(fog=(.0095, 0xa884c8, 3, 110), sky=0x0a0716, glow=.5, exposure=.6)
VOID = paint(0x352c4d, .85, top=0x6a5890, under=0x0a0714)
LIVING = paint(0x4a4468, .85, top=0x8579b4, under=0x0c0918, bump=.5)
BARK = bark(0x5a4a4e, 0xff7a4a)
flags(VOID, -7, 7, -14, 40, 0, 5, 1.7, .4, .04)
for i in range(120):
    r = random.Random(i)
    s = r.choice((-1, 1))
    place(boulder(i % 9, VOID, squash=(1, .9, .5), level=3), (s * r.uniform(7.4, 26), r.uniform(-12, 46), r.uniform(-1., .1)), (0, 0, i), r.uniform(1.2, 2.8))
# Roots come down from thirty layers overhead and stand as pillars.
for j, y in enumerate((-4, 7, 18, 29)):
    for s in (-1, 1):
        for k, x in enumerate((10.5, 19.5)):
            r = random.Random(j * 10 + k + (s > 0) * 100)
            b = r.uniform(-1.5, 1.5)
            root([(s * (x - 3.4), y + b, 36), (s * (x - 1.4), y + b * .6, 25), (s * x, y, 14), (s * (x + .2), y, 5), (s * x, y, -.6)], [3.2, 2.3, 1.75, 1.85, 3.], BARK, 5, .8, j * 7 + k, 8, 44)
            for q in range(3):
                a = tau * q / 3 + j
                root([(s * x + 1.3 * cos(a), y + 1.3 * sin(a), 2.2), (s * x + 2.9 * cos(a), y + 2.9 * sin(a), .7), (s * x + 5. * cos(a), y + 5 * sin(a), -.5)], [.95, .6, .14], BARK, 3, .5, q, 7, 24)
        if j < 3:
            root([(s * 7.6, y, 33), (s * 3.5, y + 4, 28.5), (-s * 3.5, y + 8, 28.5), (-s * 7.6, y + 12, 33)], [1.1, .85, .8, 1.1], BARK, 4, .9, 50 + j, 8, 32)

# The gate.
GY, W, TOP = 40., 13., 21.
masonry(paint(0x2b2440, .9, top=0x4a3f6a, under=0x08060f), -30, 30, 0, 34, GY + 3, 9, 1.7, 3.4, hole=lambda x, z: hypot(x, max(0, z - 13.5)) < 8.2)
arch(LIVING, (0, GY, 0), W, TOP, 3.4, 15, 2.5)
RUNES = ([((-3, -7), (-3, 7)), ((-3, 7), (4, 3)), ((4, 3), (-3, 0)), ((-3, 0), (4, -7))], [((0, -8), (0, 8)), ((0, 8), (5, 3)), ((0, 3), (5, -2))],
         [((-4, -7), (0, 7)), ((0, 7), (4, -7)), ((-2.4, -1), (2.4, -1))], [((-4, 7), (4, -7)), ((4, 7), (-4, -7))], [((-4, -7), (-4, 7)), ((4, -7), (4, 7)), ((-4, 3), (4, -3))])
runes = []
for i in range(23):
    u = i / 22
    if u < .27 or u > .73:
        s = -1 if u < .5 else 1
        v = u / .27 if u < .5 else (1 - u) / .27
        at, tilt = V((s * (W / 2 + 1.25), GY - 1.95, 1.4 + 11.6 * v)), 0.
    else:
        a = pi * (1 - (u - .27) / .46)
        at, tilt = V(((W / 2 + 1.25) * cos(a), GY - 1.95, TOP - W / 2 + (W / 2 + 1.25) * sin(a))), pi / 2 - a
    m = own(emit(0xffd59a, 0, f"rune{i}"))
    e = empty(at)
    e.rotation_euler = (0, tilt, 0)
    for (a0, b0), (c0, d0) in RUNES[i % 5]:
        tube([(a0 * .1, 0, b0 * .1), (c0 * .1, 0, d0 * .1)], .07, m, 6, parent=e)
    runes.append((m, i))
leaves = []
for s in (-1, 1):
    hinge = empty((s * W / 2, GY + .5, 0))
    r, spring = W / 2, TOP - W / 2
    line = [(0, 0)] + [(-s * W / 2, 0), (-s * W / 2, TOP)] + [(-s * W / 2 + s * r * sin(a), spring + r * cos(a)) for a in np.linspace(0, pi / 2, 14)][1:]
    n = len(line)
    solid("Leaf", [(x, y, z) for y in (-.55, .55) for x, z in line], [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(i, i + n, (i + 1) % n + n, (i + 1) % n) for i in range(n)], LIVING, smooth=False, parent=hinge)
    for k in range(4):
        x = -s * (1. + k * 1.5)
        h = spring + .84 * (r * r - (r - abs(x)) ** 2) ** .5
        o = root([(x, -.62, .3), (x + s * .35 * sin(k), -.7, 5), (x - s * .4 * cos(k), -.7, 10), (x, -.62, h)], [.62, .42, .34, .08], BARK, 3, .7, 70 + k, 8, 24)
        o.parent = hinge
    leaves.append((hinge, s))
sockets, shards = [], []
for i, c in enumerate(CORES.values()):
    a = pi * (1 - (i + .5) / 6)
    at = V(((W / 2 - 2.0) * cos(a), GY - .55, TOP - W / 2 + (W / 2 - 2.0) * sin(a)))
    m = own(gemstone(c, .1))
    g = empty(at)
    crystal(m, (0, 0, -.75), 1.5, .5, parent=g)
    crystal(m, (0, 0, .75), .1, .5, parent=g)
    tube([(.95 * cos(b), .1, .95 * sin(b)) for b in np.linspace(0, tau, 33)], .11, paint(0xc98f38, .4, .75, bump=.05), 8, closed=False, parent=empty(at))
    l = light(at + V((0, -1.4, 0)), c, 0, .4, shadow=False)
    shards.append((g, m, l, at, c))

# Beyond it: not a place. Threads, and the light they are drawn from.
beyond = own(emit(0xffe9c4, 0, "why"))
solid("Beyond", [(-8, GY + 16, -1), (8, GY + 16, -1), (8, GY + 16, 24), (-8, GY + 16, 24)], [(0, 1, 2, 3)], beyond, smooth=False)
threads = []
hues = (0xffd98a, 0xfff2d0, 0xffb0e0, 0xa8e0ff, 0xffc46a)
silk = [own(emit(h, 0, f"silk{i}")) for i, h in enumerate(hues)]
for i in range(90):
    r = random.Random(400 + i)
    x, z = r.uniform(-7, 7), r.uniform(-.5, 21)
    p = curve([(x * .2, GY + 15, 10 + (z - 10) * .2), (x * .6, GY + 8, 10 + (z - 10) * .6 + r.uniform(-1, 1)), (x, GY + 2.4, z), (x * 1.35, GY - 10, 10 + (z - 10) * 1.25)], 9)
    threads.append(tube(p, .022, silk[i % 5], 5, closed=False))
flood = light((0, GY + 5, 10), 0xffe2b0, 0, 3.)
sun = light((0, GY + 6, 9), 0xffe6c0, 0, 2., "SPOT", look=(0, 0, 0), spot=80)

# The guardian.
G = V((-1.2, 32.5, 0))
golem = Figure("HighGolem", G, -90, 4.3)
wake_up = petrify(golem, 0x6a5c66, 0xff7a3a, .15, .5)
binds = []
for i in range(16):
    r = random.Random(700 + i)
    a = r.uniform(-1.2, 1.2) + (pi if i % 2 else 0)
    p = G + V((3.6 * sin(a) + r.uniform(-1, 1), 1.5 + r.uniform(-3.8, 2), 0))
    o = root([p + V((r.uniform(-2.4, 2.4), 2.5, -.5)), p + V((0, -1.6, r.uniform(2.4, 4))), p + V((r.uniform(-2, 2), -1., r.uniform(5, 7))), p + V((r.uniform(-4, 4), 4., r.uniform(7, 11)))], [.55, .42, .34, .16], BARK, 3, .8, i, 7, 24)
    binds.append((o, i))
chunks = [(place(boulder(i % 9, LIVING, level=3), (0, 0, -9), (i, i, i), random.Random(i).uniform(.2, .75)), i) for i in range(34)]
mist = Motes(500, ((-16, -8, 0), (16, 40, 18)), 0xffd6b8, .03, 2.8, (0, 0, .16), 5)
SQUAD = (("Vanguard", 0., 0., 90), ("Scout", 1.75, -.9, 90), ("Medic", -1.8, -1., 90), ("Arcanist", 3.3, -2.2, 92), ("Saboteur", -3.4, -2.3, 88))
crew = party([(w, x, y, 0, a) for w, x, y, a in SQUAD], 95)
light((-10, -16, 15), 0xb59cff, 2600, 6, "AREA", look=(0, 6, 2), shadow=False)
for y in (3, 14, 25):
    light((0, y, 22), 0x8f7ae0, 2600, 4, shadow=False)
ember = [light((s * 8, y, 3.5), 0xff7a4a, 420, 1., shadow=False) for s in (-1, 1) for y in (2, 13, 24)]
far = light((0, GY - 4, 7), 0xffc48a, 1500, 2., shadow=False)
hit = light(G + V((0, -6, 8)), 0xff7a3a, 0, 1.5, shadow=False)
A, B, LENGTH = 5.2, 11., 19.
SLOT, OPEN = B + .7, B + 3.6


def frame(t):
    act = 0 if t < A else 1 if t < B else 2
    base = 0.
    if act == 0:
        base = lerp(-8.5, -3.2, t / A)
        k = ease(0, A, t)
        camera((lerp(-3.6, -1.6, k), base - lerp(6.2, 8.4, k), lerp(1.2, 2.2, k)), (lerp(.8, .2, k), base + 14, lerp(3.4, 8.2, k)), lerp(30, 21, k))
    elif act == 1:
        base = 15.
        k = ease(A, B, t)
        rise_ = ease(A + 1.2, A + 3.6, t)
        camera(V((lerp(3.6, 2.4, k), base - lerp(6., 7.4, k), lerp(1.5, 1.2, k))) + quake(t, A + 1.2, .16, 3.4) + quake(t, A + 4.1, .3, 1.6), V((-1., 32, lerp(4., 6.6, rise_))) + quake(t, A + 4.1, .1, 1.6), 26)
    else:
        base = 21.
        k = ease(B, B + 3., t)
        wide = ease(SLOT + 1.7, OPEN + 1.2, t)
        at = V((lerp(-3., 0, k), lerp(GY - 17, GY - 14.5, k), lerp(9., 12., k))).lerp(V((0, base - 11.5, 2.5)), wide)
        to = V((0, GY, lerp(14.5, 16., k))).lerp(V((0, GY, 8.6)), wide)
        camera(at + quake(t, OPEN, .1, 5.), to + quake(t, OPEN, .05, 5.), lerp(30, 25, wide) + 5 * ease(OPEN + 1.5, LENGTH, t))
    # The squad.
    for i, (m, lamp) in enumerate(crew):
        w, x, y, a = SQUAD[i]
        m.root.location = (x, base + y, 0)
        m.face(a)
        if act == 0:
            m.walk(t, .92, 21, i * .37, 0, 4)
            m.pitch("Head", -14 * ease(1, 3, t))
        elif act == 1:
            b = ease(A + 3.9, A + 4.2, t) * (1 - .4 * ease(A + 4.8, B, t))
            m.stand(t, i * 2)
            m.pitch("Head", -16 - 8 * ease(A + 1.4, A + 3.4, t)).pitch("Chest", -5 * b)
            if w == "Vanguard":
                m.pitch("BicepFar", 14 - 46 * b).pitch("ElbowFar", 26 - 60 * b)
            elif w in ("Arcanist", "Medic"):
                m.pitch("BicepNear", -34 * b).pitch("ElbowNear", -28 * b)
            m.cloth(t, i, 1 + 2 * b, drag=22 * b)
        else:
            glare = ease(OPEN + .6, OPEN + 2.6, t)
            m.stand(t, i * 2)
            m.pitch("Head", -13 + 4 * glare).cloth(t * (1 + glare), i, 1 + 2.4 * glare, drag=17 * glare)
        m.apply()
        lamp.update(t, i, 1. - .5 * ease(OPEN + 1, OPEN + 3, t), 1 + 2 * (act > 0))
    # The guardian unfolds, then yields.
    if act == 0:
        up, kneel = 0., 0.
    elif act == 1:
        up, kneel = ease(A + 1.2, A + 3.7, t), 0.
    else:
        up, kneel = 1., 1.
    golem.root.location = G + V((-9.2 * kneel, 1.5 * kneel, 0))
    golem.face(-90 + 34 * kneel)
    crouch = max(1 - up, .72 * kneel)
    golem.shift = V((0, 0, -30 * crouch + (1.2 * sin(t * 1.5) if up else 0)))
    for s, dx in (("Near", 16), ("Far", -14)):
        golem.leg(s, dx, drop=30 * crouch)
    roar = ease(A + 3.7, A + 4.2, t) * (1 - ease(A + 5., B, t)) if act == 1 else 0
    golem.pitch("Body", 26 * crouch - 6 * roar).pitch("Heart", 46 * crouch - 14 * roar).pitch("Head", 70 * crouch - 22 * roar + 13 * up * (1 - kneel) * (1 - roar)).pitch("Jaw", 70 * crouch + 8 * roar)
    for s in ("Near", "Far"):
        q = 1 if s == "Near" else -1
        golem.pitch(f"Arm{s}", 34 * crouch - 26 * roar - 6 * up, roll=q * (8 * crouch - 26 * roar)).pitch(f"Crook{s}", -34 * crouch - 30 * roar).pitch(f"Knuckle{s}", -40 * crouch - 20 * roar)
    golem.apply()
    wake_up(0 if act == 0 else 9 * ease(A + .7, A + 1., t) if act == 1 else .25)
    hit.data.energy = 5200 * ease(A + .8, A + 2.2, t) * (1 + .1 * sin(t * 23)) if act == 1 else 0
    snap = ease(A + 1.3, A + 2.1, t) if act == 1 else float(act == 2)
    for o, i in binds:
        d = V((sin(i * 2.4), -.6, .8))
        o.location = d * 7 * snap + V((0, 0, -9 * snap * snap))
        hide(o, snap >= .99)
    for o, i in chunks:
        r = random.Random(i)
        q = t - (A + 1.25 + r.uniform(0, 1.8))
        o.location = G + V((r.uniform(-5, 5), r.uniform(-4, 1), max(.1, r.uniform(5, 10) + r.uniform(0, 3) * q - 6 * q * q))) + V((r.uniform(-1.4, 1.4) * max(0, min(q, 1.3)), -1.4 * max(0, min(q, 1.3)), 0))
        o.rotation_euler = (i + 3 * min(max(0, q), 1.3), i, i)
        hide(o, act != 1 or q < 0)
    # Six lights slot into the arch, one for each core that woke on the way down.
    for i, (g, m, l, at, c) in enumerate(shards):
        k = ease(SLOT + i * .26, SLOT + i * .26 + .5, t)
        g.location = V((lerp(-1.5, 1.5, i / 5), at.y - 9, 4 + 1.4 * sin(i))).lerp(at, k) if t >= B else at + V((0, 0, -60))
        g.rotation_euler = (0, (1 - k) * 5, t * 1.4 * (1 - k))
        done = t - (SLOT + i * .26 + .5)
        lit = (1 + 3 * exp(-done * 3)) if done > 0 else .5
        power(m, 1.6 * lit)
        l.data.energy = 240 * lit if t >= B else 0
    last = SLOT + 5 * .26 + .5
    for m, i in runes:
        idle = .5 + .35 * sin(t * 2.6 - i * .5)
        chase = ease(last + i * .022, last + i * .022 + .25, t) if t >= B else 0
        power(m, 1. * idle + 6.5 * chase * (.8 + .2 * sin(t * 5 - i)))
    o_ = ease(OPEN, OPEN + 4.6, t) if act == 2 else 0
    for h, s in leaves:
        h.rotation_euler = (0, 0, -s * radians(84) * o_)
    shine = ease(OPEN + .1, OPEN + 3.6, t) if act == 2 else 0
    power(beyond, 1.2 * shine + 5 * ease(OPEN + 2.8, LENGTH, t))
    for i, m in enumerate(silk):
        power(m, (5. + 2 * sin(t * 2 + i)) * shine)
    for o in threads:
        hide(o, shine < .05)
    flood.data.energy, sun.data.energy = 16000 * shine, 42000 * shine
    far.data.energy = 1500 * (1 + .1 * sin(t * 2))
    pulse(BARK, head=99, lit=0, idle=1.2 + .5 * sin(t * 1.6) + 2.2 * shine)
    mist.update(t)


shoot("gateway", LENGTH, frame)
