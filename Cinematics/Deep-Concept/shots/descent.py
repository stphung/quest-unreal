"""The Descent. One shaft, one root, six tiers. Nothing here is a cut."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from well import *  # noqa

lift = Hoist((0, 1.6, 0), 4.7, 3., 74)
SQUAD = (("Vanguard", -1.75, -.35, -44), ("Medic", -.5, .75, -62), ("Scout", .75, -.45, -52), ("Arcanist", 1.9, .55, -84))
crew = []
for i, (who, x, y, a) in enumerate(SQUAD):
    f = Figure(who, (0, 0, 0), a, lift=.035)
    f.root.parent = lift.root
    f.root.location = (x, y, 0)
    crew.append((f, Lamp(f, energy=38), i))
# In the Abyss the same squad passes them, going up.
mirror = Hoist((0, 1.6, 0), 4.7, 3., 12, ghost=0x7f5cff)
other = []
for i, (who, x, y, a) in enumerate(SQUAD):
    f = Figure(who, (0, 0, 0), a, ghost=0x9a78ff)
    f.root.parent = mirror.root
    f.root.location = (x, y, 0)
    other.append((f, i))
key = light((-3.6, -4, 0), 0xffd9b0, 150, 2.5, "AREA", look=(0, 1.6, 0))
rim = light((3, 5, 0), 0x9fc0ff, 260, .6, shadow=False)
LENGTH = 17.


def frame(t):
    # Slow start, a steady fall, and a long settle into the last tier.
    u = clamp(t / (LENGTH - 1.2))
    z = lerp(4.3, FLOOR[5] + 2.4, lerp(u, u * u * (3 - 2 * u), .62))
    lift.move(z, t)
    lead = 1.35 * ease(0, 2.5, t) * (1 - ease(LENGTH - 4, LENGTH - 1, t))
    camera((lerp(-1.1, 1.2, ease(0, LENGTH, t)), lerp(-14.5, -16.6, ease(2, 6, t)) + 1.5 * ease(LENGTH - 5, LENGTH, t), z + 2.5 - lead * .4), (.35, 3, z + 1.75 - lead), 31)
    key.location.z, rim.location.z = z + 4.4, z + 3.4
    live(t, z)
    pulse(BARK, head=99, lit=0, idle=lerp(1.5, 3.4, clamp(-z / 55)))
    # The other squad crosses ours in the middle of the Abyss.
    m = FLOOR[4] + 4.4 - (z - (FLOOR[4] + 4.4)) * 1.
    show = abs(z - FLOOR[4] - 4) < 6.5
    mirror.root.location = (-.0, 4.6, m)
    for o in (mirror.root, *family(mirror.root)):
        hide(o, not show)
    if show:
        for f, i in other:
            f.stand(t + .5, i * 2)
            f.apply()
    for f, lamp, i in crew:
        f.stand(t, i * 2)
        f.pitch("Head", 7 + 5 * sin(t * .5 + i), yaw=11 * sin(t * .4 + i * 2))
        f.apply()
        lamp.update(t, i, 1., 1.6)


shoot("descent", LENGTH, frame)
