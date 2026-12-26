"""Layer 8. The outpost rises where three tunnel mouths meet.

Four construction missions, hours each, as one time lapse. The walls pulse faster
while they build and slower once the roof goes up, as the layer 11 log says."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

s = reset(fog=(.014, 0x6a93d6, 3, 60), sky=0x070b16, glow=.42)
COLD = paint(0x3a4868, .85, top=0x62799f, under=0x0a0d18)
FLOOR = paint(0x46557a, .85, top=0x7088b4, under=0x0a0d18)
MOUTHS = ((-9.4, 2.), (.2, 1.7), (11.6, 2.1))
flags(FLOOR, -15, 1.3, -4.6, 9, 0, 3, 1.3)
flags(FLOOR, 6.9, 16, -4.6, 9, 0, 4, 1.3)
for i in range(46):
    r = random.Random(i)
    side = 1.1 if i % 2 else 7.1
    place(boulder(i % 9, COLD, level=3), (side + r.uniform(-.2, .2), -4.4 + i * .3, -1.1 - (i % 3) * 1.4), (i, i * 2, 0), r.uniform(1., 1.45))
cave(COLD, -17, 18, -5, 13, 10.4, 6, 2., 1.6, hole=lambda x, z: any(hypot(x - c, max(0, z - 2)) < w + 1.5 for c, w in MOUTHS))
cave(paint(0x3f6aa0, .9, top=0x8fc0ff), -17, 18, 0, 7, 19, 9, 2.4, 1.)
cave(COLD, -17, 18, 11, 15, 6, 8, 2.4, 3)
for c, w in MOUTHS:
    arch(FLOOR, (c, 9.4, 0), w * 2, w + 2.3, 1.2, 9, .8)
    light((c, 14, 2.6), 0x5fa4ff, 3000, 1.4, shadow=False)
    for q in (-1, 1):
        for h in range(3):
            place(boulder(h + 3, COLD, level=3), (c + q * (w + 1.6), 10.2, .6 + h * 1.5), (h, q, 0), (1., 1., 1.1))

violet, cyan = own(gemstone(0x7d58ff, .5)), own(gemstone(0x2fc4f5, .5))
for i, (x, y, z, h, m, d) in enumerate(((-14, 7, 0, 4.6, violet, 0), (-12.4, 8, 0, 3, cyan, 0), (-5, 8.6, 0, 3.4, cyan, 0), (7.7, 8.2, 0, 3.8, violet, 0), (13.9, 6.6, 0, 7.4, cyan, 0), (-7, 7.4, 12, 3.4, violet, 1),
                                        (.8, 7, 12.4, 4.2, cyan, 1), (12.6, 7, 12, 3.6, violet, 1), (-15, -2.8, 0, 2.2, violet, 0), (15.2, -2.6, 0, 2.4, cyan, 0), (3.6, 9, -4.4, 4.4, violet, 0))):
    spire((x, y, z), m, h, 6, i, down=bool(d))
glows = [light(p, c, 620, .6, shadow=False) for p, c in (((-13, 5, 3), 0x9a7bff), ((-4.8, 6.6, 2.6), 0x59c8ff), ((8.2, 6.4, 3), 0x9a7bff), ((14, 5, 3), 0x59d8ff), ((4, 5, -2.6), 0x8a6bff))]
BARK = bark(0x54423f, 0xff5a2c)
root([(5.6, 8.8, 15), (4.6, 8, 9), (4.9, 7.6, 4), (4., 7.4, -1), (4.4, 7.2, -8)], [1.5, 1.35, 1.25, 1.15, 1.], BARK, 5, 1.1)
root([(4.8, 7.6, 6), (2.8, 8.4, 7.2), (.4, 9., 6.9), (-1.6, 9.8, 8.4)], [.55, .42, .3, .1], BARK, 3, .6, 3, 8, 30)

stream = water(.6, 7.6, -5, 10, -2.6, 0x04161d, .05, .5)
camp = Outpost((-4.6, 3.3, 0), 1.3)
tower = Watchtower((10.4, 3.7, 0), .98)
span = Bridge((1.4, .4, .1), (6.85, .4, .1), 2., .36)
store = Cache((-9.7, 4.2, 0), 1.1)

dagna = Figure("Saboteur", (-2.0, .9, 0), 160, .92, lift=.035)
holt = Figure("Vanguard", (.05, -1.0, 0), 18, lift=.035)
quill = Figure("Arcanist", (-7.7, -1.1, 0), 40, lift=.035)
zora = Figure("Medic", (-4.7, -.6, .0), -50, .97, lift=.035)
hilde = Figure("Scout", (0, 0, 0), 0, .97, lift=.035)
lamps = [Lamp(f, energy=46) for f in (dagna, holt, quill, zora, hilde)]
hits = [Sparks(34, seed=1), Sparks(44, 0xffa040, seed=2)]
lifted = [timber((-.9, 0, 0), (.9, 0, 0), .2, paint(0x74492c, .84, top=0xa8774a)) for _ in range(2)]
charm = own(emit(0xb48aff, 2.4, "charm"))
halos = [tube([(.42 * cos(a), 0, .42 * sin(a)) for a in np.linspace(0, tau, 33)], .022, charm, 6, closed=False) for _ in range(2)]
quill_light = light((-7.9, -1.6, 3.2), 0xa87bff, 0, .3, shadow=False)

sweep = light((-10, -7, 11), 0xffd2a0, 2600, 1.2, "SPOT", look=(0, 3, 0), spot=74)
light((0, -9, 8), 0x9ab8ff, 760, 8, "AREA", look=(0, 3, 1), shadow=False)
light((10, -5, 7), 0xffc590, 420, 4, "AREA", look=(10, 4, 3), shadow=False)
dust = Motes(200, ((-14, -6, 0), (15, 8, 10)), 0xbfe0ff, .012, 2.6, (.02, 0, .09), 5)
LENGTH, DONE = 10.5, 8.4


def frame(t):
    camera((lerp(-3.4, 1.9, ease(0, LENGTH, t)), lerp(-13.4, -16.8, ease(1, LENGTH, t)), lerp(2.9, 5., ease(1, LENGTH, t))), (lerp(-3.2, 1.35, ease(0, LENGTH, t)), 3, lerp(1.9, 3.2, ease(0, LENGTH, t))), 28)
    u = t / DONE
    camp.grow(clamp(u * 1.75 - .02), t)
    store.grow(clamp(u * 1.9 - .55), t)
    span.grow(clamp(u * 1.75 - .42), t, .8)
    tower.grow(clamp(u * 1.62 - .62), t)
    # Shifts pass: the overhead light swings and changes temperature while they work.
    day = t * 1.5
    k = 1 - ease(DONE - .8, DONE + .4, t)
    sweep.location = V((9 * sin(day) * k - 7 * (1 - k), -8, 11 + 1.5 * cos(day * 2) * k))
    sweep.rotation_euler = (V((0, 3, 0)) - sweep.location).to_track_quat("-Z", "Y").to_euler()
    sweep.data.energy = 2700 * (.62 + .38 * cos(day * 1.3) * k)
    sweep.data.color = V(rgb(0xffcf9a)).lerp(V(rgb(0x9ec4ff)), k * (.5 + .5 * sin(day * 1.3)))
    busy = t < DONE - .5
    for f, seed, rate, spark, at in ((dagna, 0., 1.25, hits[0], V((-3.3, 1.5, 1.25))), (holt, .45, 1.05, hits[1], V((1.35, -.6, 1.45)))):
        if busy:
            q = f.hammer(t, seed, rate)
            spark.update(at, (q - .69) / rate)
        else:
            f.stand(t, seed * 5)
            spark.update(at, -1)
        f.apply()
    quill.stand(t, 2)
    up = ease(.2, .9, t) * (1 - ease(DONE - 1.4, DONE - .6, t))
    quill.pitch("BicepNear", -48 * up).pitch("ElbowNear", -34 * up).pitch("HandNear", -8 * up).pitch("Head", -13 * up)
    quill.apply()
    quill_light.data.energy = 210 * up
    for i, b in enumerate(lifted):
        q = (t * .42 + i * .5) % 1
        way = curve([(-9.2, .6, 1.8), (-8., .4, 3.7), (-6.4, 1.6, 4.8), (-5, 3, 4.7)], 12)
        b.location = way[min(len(way) - 1, int(q * len(way)))].lerp(way[min(len(way) - 1, int(q * len(way)) + 1)], q * len(way) % 1)
        b.rotation_euler = (.3 * sin(t + i), pi / 2 + .4 * sin(t * 1.3 + i), t * .7 + i)
        b.scale = (max(.001, up * sin(pi * q) ** .3),) * 3
        halos[i].location = b.location
        halos[i].rotation_euler = (t * 2 + i, 0, t * 1.4)
        halos[i].scale = b.scale
    zora.stand(t, 4)
    zora.pitch("BicepFar", -8 + 10 * sin(t * 2)).apply()
    # The Scout is first over, as soon as there is something to stand on.
    w = ease(5.6, 9.2, t)
    x = lerp(-1.6, 7.9, clamp((t - 5.5) / 3.9))
    hilde.root.location = V((x, .5 - 2.6 * (1 - ease(-1.6, 1., x)), 0)) if not 1.4 < x < 6.85 else span.line((x - 1.4) / 5.45) + V((0, .1, .06))
    hilde.face(0)
    if 5.5 < t < 9.4:
        hilde.walk(t, 1.35, 27)
    else:
        hilde.stand(t, 1)
        look = ease(9.4, 9.9, t)
        hilde.pitch("BicepFar", 14 - 62 * look).pitch("ElbowFar", 26 - 66 * look)
    hilde.apply()
    for i, l in enumerate(lamps):
        l.update(t, i, 1., 1.4)
    calm = ease(DONE - 1.6, DONE + .3, t)
    beat = 7.4 * min(t, DONE - .6) + 1.7 * max(0, t - DONE + .6)
    thump = max(0., sin(beat)) ** 3
    for m in (violet, cyan):
        power(m, .26 + lerp(.95, .4, calm) * thump)
    for i, l in enumerate(glows):
        l.data.energy = 330 + lerp(900, 420, calm) * thump
    tide(stream, t)
    pulse(BARK, head=99, lit=0, idle=1.9 + .4 * sin(t * 1.4))
    dust.update(t)


shoot("raise", LENGTH, frame)
