"""The lights of a hall. Every region plays the same rig in its own colors.

A strong key comes from behind and throws the shadows towards the viewer, warm
lamps make islands in it, and every opening glows because there is a real place
behind it. The hall has no front wall, so a hidden card stands there and gives
back the light that a wall would.

Strengths are candela at the game's fixed exposure. Halls.cpp hangs the same
lamps in Unreal, and Descent.cpp owns what belongs to no hall: the air, the
light on the far rooms, and the two edges on people.
"""
from dataclasses import dataclass

import numpy as np

from .kit import Lamp, Model


@dataclass(frozen=True)
class Region:
    at: tuple            # Where the key hangs,
    aim: tuple           # and the spot on the floor that it finds.
    cone: tuple          # Half angles: full strength, and nothing.
    soft: float          # Radius of its source. More is softer.
    key: tuple           # Color and candela.
    window: tuple
    lamp: tuple
    card: tuple          # Color and strength of its glow,
    paint: float         # and how much light the card gives back.
    fog: int
    thick: float = .83
    far: float = 1.75    # Light on the far rooms, in lux.


REGIONS = dict(
    shallows=Region((400, -985, 610), (-40, 60, 30), (20, 40), 30, (0xd3e0ff, 1080), (0xc1cfff, 17), (0xffa24a, 10.6), (0xb9c6ff, .30), .40, 0x566590),
    warrens=Region((470, 640, 600), (-40, 20, 60), (18, 44), 60, (0xffc27a, 687), (0xffe7b8, 15), (0xffb45c, 9.3), (0xe3ffd7, .23), .40, 0x6e5e38),
    hollows=Region((470, 330, 250), (-60, 40, 70), (26, 58), 50, (0xbfb0ff, 403), (0xb3afff, 20), (0xffb878, 9.9), (0xa7b0ff, .37), .40, 0x5a55b5),
    reach=Region((500, -200, 620), (-60, 80, 20), (22, 50), 45, (0xc4f0e0, 473), (0xacfff9, 20), (0xffc98a, 10.4), (0xa5f3ff, .22), .40, 0x2f7470),
    abyss=Region((150, 40, 630), (-60, 60, 0), (11, 26), 12, (0xa9bce4, 264), (0xbad1ff, 6), (0xffcf96, 15), (0xbac8ff, .29), .30, 0x1e2a3e, .35, .5),
    void=Region((640, 120, 260), (-60, 60, 60), (26, 58), 80, (0xf5b4de, 419), (0xe7acff, 6), (0xffe2c4, 12.7), (0xbfb3ff, .22), .20, 0x35163f, .20, .4))
BALL, PANE = 4 * np.pi, np.pi  # From candela to the lamps of kit.


def key(name, share=1., at=None, aim=None, cone=None, color=None):
    r = REGIONS[name]
    at, aim, (full, none) = at or r.at, aim or r.aim, cone or r.cone
    return Lamp(at, color or r.key[0], r.key[1] * share * BALL, r.soft, 'SPOT', aim=np.subtract(aim, at), shape=(np.radians(2 * none), 1 - full / none), role='K')


def window(name, y, z, wide, tall, share=1., x=640, color=None, shadow=False):
    """Light that falls through one opening. Give the brightest one in the picture a shadow."""
    r = REGIONS[name]
    return Lamp((x, y, z), color or r.window[0], r.window[1] * share * PANE, 0, 'AREA', aim=(-1, 0, 0), shape=(tall, wide), shadow=shadow, role='W')


def lantern(name, at, share=1., color=None, shadow=True):
    """A lamp that somebody works by. Put it one or two meters from a face."""
    r = REGIONS[name]
    return Lamp(at, color or r.lamp[0], r.lamp[1] * share * BALL, 12, shadow=shadow)


def torch(name, at, share=.45, color=None):
    """A flame on a wall. Keep its light more than a meter away from the stones behind it."""
    r = REGIONS[name]
    return Lamp(at, color or r.lamp[0], r.lamp[1] * share * BALL, 14, role='F')


def star(name, at, aim, candela, color=None, wide=16):
    """A narrow light that grazes the one thing everybody should look at."""
    return Lamp(at, color or REGIONS[name].key[0], candela * BALL, 6, 'SPOT', aim=np.subtract(aim, at), shape=(np.radians(2 * wide), .5), role='A')


def card(name, share=1.):
    """The missing front wall."""
    r = REGIONS[name]
    return Lamp((-310, 0, 320), r.card[0], r.card[1] * share, r.paint * 1000, 'AREA', aim=(1, 0, 0), shape=(640, 2480), shadow=False, role='G')


def piece(name):
    """The card itself. The game gives it paint and glow."""
    made = Model(name)
    size = np.array([10, 1240, 320])
    for axis in range(3):
        for side in (-1, 1):
            way = np.roll([side, 0, 0], axis)
            a, b = np.roll([0, 1, 0], axis), np.roll([0, 0, side], axis)
            at = [(way + a * u + b * v) * size + (-310, 0, 320) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            made.join(np.zeros((0, 3), int), [(0, 1, 2, 3)], point=np.array(at), normal=way.astype(float), dye=.4, rough=1.)
    return made
