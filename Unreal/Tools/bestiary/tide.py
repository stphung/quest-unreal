"""The Drowned Coast and the silent depths.

Rig coordinates belong to the existing swimming, recoil and attack clips.
The skin, membranes and all of their relief share those bind positions.
"""
from .skin import V, FRONT, SIDES, SUN, FIRE, ICE
from . import tidal_sculpt as art

# Dorsal, shadow, ventral, lip, light.
TIDE = {
    'shark':      (0x296086, 0x102940, 0x9acdc9, 0x51b4b2, SUN),
    'ray':        (0x534295, 0x171838, 0x78d8cc, 0x998cdb, ICE),
    'leviathan':  (0x135e72, 0x10233a, 0xcfbb84, 0xd39739, ICE),
    'calcified':  (0x564056, 0x271c37, 0xe1be90, 0x53cbaa, ICE),
    'pressure':   (0x62304e, 0x221832, 0x9fbcc6, 0xc13e66, FIRE),
    'lurker':     (0x1d515a, 0x0f1b32, 0x659b79, 0x3cc6a6, ICE),
    'kraken':     (0xad3941, 0x391931, 0xe99967, 0xe36550, SUN),
    'mother':     (0x543674, 0x201738, 0x84d4bc, 0xa669db, ICE),
    'lake':       (0x345a85, 0x191f40, 0x92c1bc, 0x50abd2, ICE),
    'hydra':      (0x206565, 0x122639, 0xe6a852, 0x45ad94, SUN),
}


def shoal(m, kind):
    m.substrate = 'Skin' if kind in ('kraken', 'lake', 'mother', 'ray') else 'Scales'
    if kind in ('kraken', 'lake', 'mother'):
        return cephalopod(m, kind)
    if kind == 'hydra':
        return hydra(m)
    ray = kind == 'ray'
    h = V((-67, 0, 98))
    body = m.bone('Body', (17, 0, 98), (-29, 0, 99), 'Root')
    m.bone('Keel', (-12, 0, 99), h)
    m.bone('Head', h, h + FRONT*60, 'Keel')
    path = [(-66,0,98), (-22,0,99), (20,0,98), (64,0,94), (108,0,91), (145,3,101), (175,8,118)]
    binds = ['Keel', body]
    for i, (a, b) in enumerate(zip(path[2:], path[3:])):
        binds.append(m.bone(f'Fluke{i}', a, b, binds[-1]))
    binds.append(binds[-1])
    m.bone('Chin', h + V((4,0,-8)), h + V((-53,0,-27)), 'Head')
    m.pivot('Impact', h + V((-74,0,-6)), 'Head')
    for s, side in SIDES:
        start = (-28,31*s,89)
        mid = (25,103*s,107) if ray else (14,66*s,67)
        end = (99,172*s,145) if ray else (68,91*s,45)
        arm = m.bone('Fin'+side, start, mid, 'Keel')
        m.bone('Fan'+side, mid, end, arm)
    if kind in ('pressure','lurker'):
        m.pivot('Lure', h + V((0,0,31)), 'Head')
    if ray:
        art.velvet(m, TIDE[kind], binds, path)
    else:
        art.predator(m, TIDE[kind], binds, path, kind)


def cephalopod(m, kind):
    m.bone('Body', (18,0,84), (3,0,124), 'Root')
    m.bone('Head', (3,0,104), (-46,0,107))
    m.bone('Hood', (3,0,114), (58,0,188), 'Head')
    art.mantle(m, TIDE[kind], kind)
    for s, side in SIDES:
        for arm in range(4):
            x = arm*27-46
            y = s*(44 + 7*(3-arm))
            path = [
                [(x,s*24,91),(-65,y,68),(-98,y,53),(-137,y,64),(-145,y,95),(-127,y,117),(-108,y,109)],
                [(x,s*32,79),(-47,y,54),(-65,y,24),(-51,y,14),(-23,y,12),(4,y,18),(14,y,42)],
                [(x,s*34,81),(33,y,59),(61,y,32),(88,y,13),(116,y,15),(132,y,38),(118,y,54)],
                [(x,s*24,101),(71,y,64),(103,y,53),(140,y,75),(149,y,119),(136,y,142),(116,y,137)],
            ][arm]
            keys = []
            for i, (a, b) in enumerate(zip(path, path[1:])):
                keys.append(m.bone(f'Arm{arm}_{i}'+side, a, b, keys[-1] if keys else 'Body'))
            if s < 0 and arm == 0:
                m.pivot('Impact', path[-2], keys[-1])
            art.tentacle(m, TIDE[kind], keys + [keys[-1]], path, s, arm)


def hydra(m):
    m.bone('Body', (41,0,42), (-3,0,64), 'Root')
    art.haunch(m, TIDE['hydra'])
    for tag, points in [
        ('', [(12,0,42),(6,0,85),(19,0,130),(-16,0,157),(-65,0,147)]),
        ('Reef', [(25,-25,34),(32,-54,60),(-4,-71,86),(-31,-74,79),(-54,-70,68)]),
        ('Foam', [(53,16,55),(89,36,108),(93,45,169),(69,48,212),(32,48,222)]),
    ]:
        keys = []
        for i, (a, b) in enumerate(zip(points, points[1:])):
            keys.append(m.bone(f'{tag}Sway{i}', a, b, keys[-1] if keys else 'Body'))
        h = V(points[-1])
        head = m.bone(tag+'Head', h, h + V((-45,0,8)), keys[-1])
        m.bone(tag+'Chin', h + V((-7,0,-7)), h + V((-55,0,-18)), head)
        if not tag:
            m.pivot('Impact', h + V((-59*.95,-16,-9)), head)
        art.neck(m, TIDE['hydra'], keys + [keys[-1]], points, tag)
        art.maw(m, TIDE['hydra'], h, tag)
