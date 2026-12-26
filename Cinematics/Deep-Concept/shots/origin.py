"""Layer 30. The last core wakes, and the light climbs past everything you ever built."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from well import *  # noqa

LAYERS = [3, 7, 12, 18, 25, 30]
cores = []
for i, layer in enumerate(LAYERS):
    z = FLOOR[i] + (3.6 if i < 5 else 2.6)
    p = along(z)
    c = Core((p.x - .25, p.y - 2.15, z), layer, .78 if i < 5 else 1.05)
    # Fingers of the root hold each one.
    for k in range(5):
        a = tau * k / 5 + i
        q = V((cos(a), 0, sin(a))) * (1.5 if i < 5 else 2.1)
        root([p + V((q.x * .5, -.7, q.z * .9)), V(c.at) + q * 1.05 + V((0, .7, 0)), V(c.at) + q * .82 + V((0, -.3, 0)), V(c.at) + q * .34 + V((0, -.72, 0))], [.34, .25, .17, .04], BARK, 3, .4, k, 6, 24)
    cores.append(c)
isle = empty((-.6, .6, FLOOR[5] - .6))
place(boulder(3, paint(0x3a2f55, .8, top=0x8a6fb8, under=0x0a0714), squash=(1, .8, .5), level=4), (0, 0, -1.35), (0, 0, 0), 3., isle)
crew = party((("Vanguard", -2.1, -.5, 0, -8), ("Arcanist", -.75, .7, 0, 12), ("Medic", -1.9, 1.3, 0, 4), ("Scout", .15, -.75, 0, 18)), 40, isle)
flash = light((0, 0, 0), 0xffffff, 0, 1.2, shadow=False)
ring = tube([(cos(a), 0, sin(a)) for a in np.linspace(0, tau, 97)], .02, own(emit(0xffd6f2, 6., "wave")), 6, closed=False)
LENGTH, WAKE, GO = 15., 2.7, 4.4


def climb(t):
    """Height of the light. It gathers, then runs, faster at every layer."""
    x = clamp((t - WAKE - .25) / (LENGTH - WAKE - 1.1))
    return lerp(cores[5].at.z, 9., x ** 1.28)


when = []
for c in cores:
    k = WAKE
    while climb(k) < c.at.z and k < LENGTH:
        k += .02
    when.append(k if c.rank < 6 else WAKE)


def frame(t):
    head = climb(t)
    c6 = cores[5].at
    w = ease(GO - .7, GO + 1.5, t)
    z = lerp(c6.z, head - 1.2, w)
    live(t, z)
    near = V((lerp(-1.5, .5, ease(0, WAKE, t)), lerp(-9.6, -8.2, ease(0, WAKE, t)), c6.z + .6))
    far = V((.6, -15.4, z + 1.6))
    look = V((1.3, 3, c6.z - .35)).lerp(V((1.5, 3, z + .7)), w)
    camera(near.lerp(far, w) + quake(t, WAKE, .12), look + quake(t, WAKE, .06), lerp(34, 30, w))
    hue = V(rgb(cores[5].colour))
    for c, k in zip(cores, when):
        c.update(t, 0. if t < k else 1. + 2.2 * exp(-(t - k) * 2.6), 620, 1. if t > k else .12)
        hue = hue.lerp(V(rgb(c.colour)), ease(k - .35, k + .5, t)) if c.rank < 6 else hue
    pulse(BARK, head=head if t > WAKE else -99, lit=13., idle=1.1, tail=17., colour=tuple(hue))
    f = exp(-(t - WAKE) * 3.4) if t > WAKE else 0.
    flash.location, flash.data.energy = c6 + V((0, -1.8, 0)), 9000 * f
    a = max(0, t - WAKE)
    ring.location, ring.scale = c6, (.01 + a * 9,) * 3
    power(ring.data.materials[0], 7 * exp(-a * 2.6))
    hide(ring, not 0 < a < 1.6)
    isle.location.z = FLOOR[5] - .6 + .1 * sin(t * .8)
    for i, (m, lamp) in enumerate(crew):
        m.stand(t, i * 2)
        b = ease(WAKE, WAKE + .22, t) * (1 - .55 * ease(WAKE + 1., WAKE + 2.2, t))
        m.pitch("Chest", -9 * b).pitch("Head", -10 * ease(.4, 2., t) - 6 * b)
        if m.model == "Vanguard":
            m.pitch("BicepFar", 14 - 42 * b).pitch("ElbowFar", 26 - 58 * b)
        m.cloth(t * (1 + b), i, 1 + 3 * b, drag=24 * b)
        m.apply()
        lamp.update(t, i, 1., 1.5 + 5 * b)


shoot("origin", LENGTH, frame)
