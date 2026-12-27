"""Layer 3. The first core wakes in the root and its light goes up."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

reset(fog=(.016, 0x8f86b0, 2, 46), sky=0x080a14, glow=.46)
ST, DK = paint(0x4c5472, .88, top=0x7480a0, under=0x141826), paint(0x303750, .9, top=0x4d5a7e, under=0x0c0f1a)
flags(ST, -12, 12, -5.5, 8, 0, 2, 1.25)
masonry(DK, -14, 14, 0, 19, 8.4, 4, .82, 1.6, hole=lambda x, z: hypot(x * .8, z - 4.6) < 4.3 + .7 * sin(x * 3 + z * 2))
cave(paint(0x2b2733, .95, top=0x4a4252, under=0x07060a), -9, 9, -1, 13, 13, 5, 2., 1.5)
for i in range(26):
    r = random.Random(i)
    x = r.choice((-1, 1)) * r.uniform(2.6, 6.6)
    block((r.uniform(.4, 1.2), r.uniform(.4, .8), r.uniform(.35, .7)), ST, .06, (x, r.uniform(5.4, 7.6), r.uniform(.1, .6)), (r.uniform(-.5, .5), r.uniform(-.5, .5), r.uniform(0, 3)), seed=i % 5)
for s in (-1, 1):
    for y in (0., 6.):
        lathe([(0, 1.05), (.45, 1.05), (.58, .8), (8.6, .7), (9., .95), (9.7, 1.15)], ST, 14, (s * 8.3, y, 0))
    banner((s * 8.3, -1.05, 7.2), 1.2, 2.8)
BARK = bark(0x54423f, 0xff4326)
CORE = V((0, 4.6, 3.5))
root([(2.2, 9., 22), (1.2, 8.6, 15), (.5, 8., 10), (-.3, 7.2, 6.6), (.3, 6.9, 3.4), (-.2, 7.2, .6), (.6, 8., -3)], [2., 1.9, 1.8, 1.65, 1.6, 1.9, 2.3], BARK, 5, 1.1)
for k in range(9):
    a = tau * k / 9 + .2
    q = V((cos(a), 0, sin(a)))
    root([CORE + q * 3.2 + V((0, 3.2, 0)), CORE + q * 2.75 + V((0, 1.2, 0)), CORE + q * 2.2 + V((.3 * sin(k), -.35, .3 * cos(k))), CORE + q * 1.62 + V((0, -.6, 0))], [.62, .46, .3, .06], BARK, 3, .7, k, 8, 32)
for i, (x, h) in enumerate(((-4.4, 9), (4.8, 8.4), (-7.4, 11), (7.2, 11))):
    root([(x * .25, 8, 6.5), (x * .6, 7.8, 5 + i * .4), (x, 7.4, h * .3), (x * 1.18, 6.6, -.4)], [.7, .55, .42, .2], BARK, 3, .8, 20 + i, 8, 32)
core = Core(CORE, 3, 1.28)
fires = [Torch((s * 6.9, 4.8, 3.2), 420, size=1.05, seed=s) for s in (-1, 1)]
light((0, -8, 7.5), 0xa9bcff, 520, 6, "AREA", look=(0, 2, 1))
light((0, 11.5, 6), 0x6c8cff, 1500, 2, shadow=False)
light((-7, -4, 6), 0xffc490, 330, 3, "AREA", look=(-2, 1, 1))
burst = light(CORE + V((0, -2.2, .2)), 0xff4a2a, 0, .7)
crew = party((("Vanguard", -2.9, -1.1, 0, 52), ("Medic", -4.7, .6, 0, 40), ("Scout", 4.4, .3, 0, 142), ("Arcanist", 2.9, -1.0, 0, 128)), 46)
wave = tube([(cos(a), sin(a), 0) for a in np.linspace(0, tau, 97)], .035, own(emit(0xff6a3c, 8., "wave")), 6, closed=False)
wave.location = (0, 4., .12)
dust = Motes(180, ((-8, -5, 0), (8, 8, 9)), 0xffb090, .012, 3., (0, 0, .12), 2)
embers = Motes(260, ((-4, 1.5, .5), (4, 7, 13)), 0xff5a2a, .022, 9., (0, -.1, 2.4), 7, .5)
LENGTH, WAKE = 9., 3.3


def frame(t):
    up = ease(WAKE + 2.5, LENGTH + .6, t)
    push = ease(0, WAKE + 1., t)
    camera(V((lerp(-1.1, 0, push), lerp(-11.6, -8.3, push), lerp(2.3, 2.7, push) + 1.5 * up)) + quake(t, WAKE, .13), V((0, 4, lerp(2.5, 3.1, push) + 4.6 * up)) + quake(t, WAKE, .05), lerp(33, 30, push))
    stir = ease(1.4, WAKE, t)
    on = t > WAKE
    core.update(t * (1 if on else .25), (1.05 + 2.6 * exp(-(t - WAKE) * 2.2)) if on else .05 * stir * (1 + sin(t * 21)), 1500, 1 + 1.5 * stir)
    pulse(BARK, head=lerp(CORE.z - 1, 21, ease(WAKE, WAKE + 4., t)) if on else -99, lit=15., idle=.25 + .9 * stir + 1.2 * on, tail=22)
    burst.data.energy = (900 + 9000 * exp(-(t - WAKE) * 3.)) if on else 0
    a = max(0., t - WAKE)
    wave.scale = (.01 + 11 * a,) * 2 + (1,)
    power(wave.data.materials[0], 9 * exp(-a * 2.4))
    hide(wave, not 0 < a < 1.7)
    hide(embers.obj, not on)
    if on:
        embers.update(t - WAKE, ease(0, .5, a))
    dust.update(t)
    for f in fires:
        f.update(t, 1 - .75 * exp(-a * 1.6) if on else 1)
    b = ease(WAKE, WAKE + .2, t) * (1 - ease(WAKE + 1.2, WAKE + 2.6, t))
    awe = ease(WAKE + 1.6, WAKE + 3., t)
    for i, (m, lamp) in enumerate(crew):
        m.stand(t, i * 2)
        m.pitch("Body", -5 * b).pitch("Chest", -10 * b).pitch("Head", -9 - 4 * b - 20 * awe)
        if m.model == "Vanguard":
            m.pitch("BicepFar", 14 - 50 * b).pitch("ElbowFar", 26 - 66 * b)
        elif m.model == "Arcanist":
            k = ease(.8, 1.7, t) * (1 - .6 * ease(WAKE + 1.2, WAKE + 2.4, t))
            m.pitch("BicepNear", -44 * k).pitch("ElbowNear", -32 * k).pitch("HandNear", 6 * k)
        else:
            m.pitch("BicepFar", 14 - 48 * b).pitch("ElbowFar", 26 - 70 * b)
        m.cloth(t * (1 + b), i, 1 + 3 * b, drag=30 * b)
        m.apply()
        lamp.update(t, i, 1., 1. + 7 * b)


shoot("redfault", LENGTH, frame)
