"""The two heroes of the overworld, borrowed as the people inside the armor.

rowan.py and aspen.py own their faces, hair and necks. This module runs those sculpts,
turns them to face +Y and stands them in the company's resting pose. The bodies below the
neck are the ones in physique, which the heroes of the overworld wear too (road.py).
"""
from pathlib import Path
import sys

import numpy as np

from .forge import R, arr, norm

HEAD, NECK, MANE, FORE = 5, 6, 14, 15
TORSO, ARM_R, ARM_L, HAND_R, HAND_L = range(5)
ELBOW_R, ELBOW_L, REAR, LEAD, SHOE_R, SHOE_L = range(7, 13)
_kept = {}


class Hero:
    """One hero in their own rest pose. +X is their near side, as in the company."""
    def __init__(self, name):
        import bpy
        sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
        module = __import__(name.lower())
        made = []

        def new(label, vertices, faces):
            data = bpy.data.meshes.new(label)
            data.from_pydata(vertices, [], faces)
            made.append(bpy.data.objects.new(label, data))
            return made[-1]
        bones, weights, finishes = module.build(new, body=False)
        data = made[0].data
        n = len(data.vertices)
        flat = np.empty(n * 3, R)
        data.vertices.foreach_get('co', flat)
        raw = flat.reshape(-1, 3)
        part, finish, hair = (np.empty(n, np.int32) for _ in range(3))
        data.attributes['part_index'].data.foreach_get('value', part)
        data.attributes['finish_index'].data.foreach_get('value', finish)
        data.attributes['hair_region'].data.foreach_get('value', hair)
        dye = np.empty(n * 4, R)
        data.color_attributes['Dye'].data.foreach_get('color', dye)
        self.part, self.finish, self.hair = part, np.array([finishes[i] for i in finish], R), hair
        # Some locks share the skin's roughness. Keep the authored patch IDs.
        self.skin = np.isin(finish, (module.SKIN, module.LIP, module.SCAR))
        self.gilt = finish == module.GILT
        self.dye = dye.reshape(-1, 4)[:, :3]
        self.faces = [tuple(p.vertices) for p in data.polygons]
        # The heroes face +X with their left at +Y. Their sword arm is the near one here.
        turn = lambda p: np.stack([p[..., 1], p[..., 0], p[..., 2]], -1)
        self.points = turn(raw)
        self.joints = {key: (turn(np.array(a, float)), turn(np.array(b, float)), parent) for key, a, b, parent in bones}
        self.weights = [weights(*map(float, p), int(k), i) for i, (p, k) in enumerate(zip(raw, part))]
        for obj in made:
            bpy.data.objects.remove(obj)


def hero(name):
    if name not in _kept:
        _kept[name] = Hero(name)
    return _kept[name]


def frame(way, front):
    z = norm(way)
    y = np.asarray(front, R)
    y = norm(y - z * float(y @ z))
    return np.column_stack([np.cross(y, z), y, z]).astype(np.float64)


class Reposed:
    """A hero moved into the company's stance. `size` is the scale of the body."""
    def __init__(self, name, stance, size=.80, head=.68, girth=.60, arms=.50):
        h, s = hero(name), stance
        self.hero = h
        J = {k: v[0] for k, v in h.joints.items()}
        move = {}

        def set_(bone, at, to, turn=None, scale=(1, 1, 1), rest=None):
            """Carry a bone from its rest frame to a new one with a scale along each axis."""
            rest = np.eye(3) if rest is None else rest
            turn = np.eye(3) if turn is None else turn
            move[bone] = (at, turn @ np.diag(scale) @ rest.T, np.asarray(to, float))

        c, hips, k = s.chest.frame.astype(float), s.hips.frame.astype(float), size
        for bone, turn in (('Pelvis', hips), ('Spine', (c + hips) / 2), ('Chest', c)):
            set_(bone, J['Pelvis'], s.hips.at(0, 0, 97), turn, (k, k, k))
        set_('ClavicleR', J['Pelvis'], s.hips.at(0, 0, 97), c, (k, k, k))
        move['ClavicleL'] = move['ClavicleR']
        # The head keeps its own scale. The neck shares both.
        skull = s.head.frame.astype(float)
        for bone in ('Head', 'Blink', 'Focus', 'Jaw', 'Hair1', 'Hair2', 'Hair3'):
            set_(bone, J['Head'], s.skull, skull, (head,) * 3)
        set_('Neck', J['Head'], s.skull, (c + skull) / 2, (head * 1.05, head * 1.05, k))
        for side, key, upper, fore, twist, hand in ((-1, 'R', 'SwordArm', 'Forearm', 'ForearmTwistR', 'Grip'), (1, 'L', 'GuardArm', 'GuardForearm', 'ForearmTwistL', 'GuardGrip')):
            a, b, g = J[upper], J[fore], J[hand]
            A, B, W = s.shoulder[side], s.elbow[side], s.wrist[side]
            r0, r1 = frame(b - a, g - b), frame(B - A, W - B)
            long = float(np.linalg.norm(B - A) / np.linalg.norm(b - a))
            set_(upper, a, A, r1, (arms, arms, long), r0)
            r0, r1 = frame(g - b, a - b), frame(W - B, A - B)
            long = float(np.linalg.norm(W - B) / np.linalg.norm(g - b))
            set_(fore, b, B, r1, (arms, arms, long), r0)
            move[twist], move['ArmTwist' + key] = move[fore], move[upper]
            set_(hand, g, W, r1, (arms,) * 3, r0)
        for side, key in ((-1, 'Rear'), (1, 'Lead')):
            a, b, g = J[key + 'Thigh'], J[key + 'Calf'], J[key + 'Foot']
            A, B, W = s.hip[side], s.knee[side], s.ankle[side]
            for bone, p, q, P, Q in ((key + 'Thigh', a, b, A, B), (key + 'Calf', b, g, B, W)):
                long = float(np.linalg.norm(Q - P) / np.linalg.norm(q - p))
                set_(bone, p, P, frame(Q - P, s.toe[side]), (girth, girth, long), frame(q - p, (0, 1, 0)))
            set_(key + 'Foot', g, W, frame((0, 0, 1), s.toe[side]), (k, k, k), frame((0, 0, 1), (0, 1, 0)))
            move[key + 'Toe'] = move[key + 'Foot']
        out, total = np.zeros((len(h.points), 3)), np.zeros(len(h.points))
        bones = sorted({b for w in h.weights for b in w})
        for bone in bones:
            w = np.array([x.get(bone, 0.) for x in h.weights])
            hit = w > 0
            at, turn, to = move[bone]
            out[hit] += w[hit, None] * ((h.points[hit] - at) @ turn.T + to)
            total += w
        self.points = (out / total[:, None]).astype(R)
        self.move = move

    def place(self, bone, p):
        at, turn, to = self.move[bone]
        return (np.asarray(p, float) - at) @ turn.T + to

    def pieces(self, parts, where=None):
        """Points and faces of some regions, with their paint and the index of each point."""
        keep = np.isin(self.hero.part, parts)
        if where is not None:
            keep &= where(self.points)
        index = np.full(len(keep), -1)
        ids = np.flatnonzero(keep)
        index[ids] = np.arange(len(ids))
        # Mirroring turned every face around.
        faces = [tuple(int(index[i]) for i in f[::-1]) for f in self.hero.faces if all(keep[i] for i in f)]
        return self.points[ids], faces, ids
