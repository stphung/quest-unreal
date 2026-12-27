"""Class sheet. The five on today's Recruit tab, front, then turned to show the gear."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

s = reset(1920, 900, sky=0x10141f, glow=.3, exposure=.5)
FLOOR = paint(0x343d58, .9, top=0x4a5678, under=0x141826)
flags(FLOOR, -9, 9, -5, 6, 0, 3, 1.25)
back_ = paint(0x1c2234, .95, top=0x2a3350)
masonry(back_, -11, 11, 0, 7, 5.6, 4, .8, 1.6)
light((-4, -7, 6), 0xffe0b8, 900, 3, "AREA", look=(0, 0, 1))
light((6, -5, 4), 0x9ab8ff, 420, 4, "AREA", look=(0, 0, 1))
light((0, 3, 6.6), 0x7f9cff, 700, 3, "AREA", look=(0, 5.6, 1.5))
light((0, 4.4, 4.5), 0xffb060, 420, 2, "AREA", look=(0, 0, 1.4))
WHO = (("Vanguard", 1.), ("Scout", .97), ("Arcanist", 1.), ("Medic", .97), ("Saboteur", .9))
crew = [Figure(w, ((i - 2) * 2.75, 0, 0), 0, k, lift=.035) for i, (w, k) in enumerate(WHO)]


def frame(t):
    camera((0, -17, 2.3), (0, 0, 1.3), 45)
    for i, f in enumerate(crew):
        f.face(-62 + t * 45)
        f.stand(t, i * 1.7)
        f.pitch("Head", 0, yaw=-14 * cos(radians(t * 45)))
        f.apply()


shoot("lineup", 8, frame)
