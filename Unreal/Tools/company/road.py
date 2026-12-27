"""The heroes of the overworld in the same two bodies as the mercenaries.

rowan.py and aspen.py own the head, the hair, the neck, the skeleton and the measures of a
hero. Shirt, trousers, shoes and forearms are the sculptors' (physique). Three steps
bring them here:

1. They are cast in the guard a hero holds in play and not in the pose the skeleton rests
   in, so that muscles, folds and wrists are right where they are seen. The limbs are as long
   as in the company, because the sculptures are drawn for that.
2. Every bone carries its share to the size of the hero: so much longer, and as thick as the
   measures say. The gear in Traveler.cpp is fitted to these.
3. The skin is bent back from the guard to the rest pose with the weights it will be bent
   by in the game. There it returns to exactly what was sculpted.

Space here is that of the company: +X is the shield side, +Y ahead, Z up. A hero has X ahead
and Y to the left. Swapping the two mirrors every face.
"""
from collections import Counter
from copy import copy

import numpy as np

from .anatomy import FAR, NEAR, SIDE, Limb, Stance, Turned
from .figure import Figure, Stuff, pigment
from .forge import R, arr, egg, norm, ramp, smax, smin
from .physique import body as physique
from .physique.hands import ASPEN, ROWAN, Hand, slab

ARM = {NEAR: ('SwordArm', 'Forearm', 'Grip'), FAR: ('GuardArm', 'GuardForearm', 'GuardGrip')}
LEG = {NEAR: ('RearThigh', 'RearCalf', 'RearFoot'), FAR: ('LeadThigh', 'LeadCalf', 'LeadFoot')}
TWIST = {NEAR: 'ForearmTwistR', FAR: 'ForearmTwistL'}
BICEP = {NEAR: 'ArmTwistR', FAR: 'ArmTwistL'}
ROLL = .12, .92  # Where down an upper arm its skin begins to roll about the bone, and where all of it has.
# How far the thumbs are turned from the bend of the elbow at ease, and how much of any further
# turn the elbow takes. Flesh in Anatomy.h turns by the same numbers.
EASE = {NEAR: -50., FAR: 10.}
SHARE = .35
OPEN = 72.  # How far the elbow of a bare arm is bent while its skin is made.
CROOK = 4.  # How much more of it than the outside of the elbow gives way there, to either side.
HEAD = 164.  # The height of the skull's joint in the company, and how much smaller a neck is there.
NECK = 1.40


def swap(p):
    """From a hero to the company and back."""
    return np.asarray(p)[..., [1, 0, 2]]


def spin(v):
    """The rotation about v by its length."""
    v = np.asarray(v, float)
    a = np.linalg.norm(v)
    if a < 1e-9:
        return np.eye(3)
    x, y, z = v / a
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + np.sin(a) * k + (1 - np.cos(a)) * k @ k


def soft(x, y, at, wide):
    """A running mean of y over x, weighted by distance."""
    w = np.exp(-.5 * ((np.asarray(at)[:, None] - x) / wide) ** 2)
    return (w * y).sum(1) / w.sum(1)


def extent(t, v, at, wide, cut=2.):
    """How far a tube reaches to each side at places along it, without its last few points."""
    lo, hi, have = [], [], []
    for a in at:
        near = v[np.abs(t - a) < wide]
        if len(near) > 40:
            lo.append(np.percentile(near, cut)), hi.append(np.percentile(near, 100 - cut)), have.append(a)
    return soft(np.array(have), np.array(lo), at, wide), soft(np.array(have), np.array(hi), at, wide)


def between(a, b):
    """The rotation that brings one direction to another."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    c = np.cross(a, b)
    return spin(c / max(1e-9, np.linalg.norm(c)) * np.arctan2(np.linalg.norm(c), a @ b))


def hinge(a, b, c):
    """A forearm b-c as the hinge of its elbow turns it."""
    y, n = norm(np.subtract(c, b)), np.cross(np.subtract(b, a), np.subtract(c, b))
    n = norm(n - (n @ y) * y)
    return np.stack([y, n, np.cross(y, n)], -1).astype(float)


def unit(v):
    """Every row at a length of one."""
    return v / np.maximum(1e-9, np.linalg.norm(v, axis=-1, keepdims=True))


def normals(v, faces):
    """One at every point, from the faces around it."""
    out = np.zeros((len(v), 3))
    for n in {len(f) for f in faces}:
        f = np.array([f for f in faces if len(f) == n])
        c = np.cross(v[f[:, 2]] - v[f[:, 0]], v[f[:, -1]] - v[f[:, 1]])
        for i in range(n):
            np.add.at(out, f[:, i], c)
    return unit(out)


def iron(v, faces, plain, sharp=.5, step=1., require_smooth=False):
    """Take the tiny kinks out of a surface. Light shows each as a cut. Where it is `plain`, such
    as on an arm above the wrist, there is no sharp crease at all."""
    v = v.astype(float)
    tri = np.array([(f[0], f[i], f[i + 1]) for f in faces for i in range(1, len(f) - 1)])
    near = [set() for _ in v]
    for f in faces:
        for i in f:
            near[i].update(f)
    limit = np.where(plain[tri].all(1), .88, sharp)
    for attempt in range(31):
        way = np.cross(v[tri[:, 1]] - v[tri[:, 0]], v[tri[:, 2]] - v[tri[:, 0]])
        flat = (unit(way) * unit(normals(v, faces)[tri].sum(1))).sum(1)
        some = np.unique(tri[flat < limit])
        if not len(some):
            break
        if attempt == 30:
            if require_smooth:
                raise ValueError(f"A triangle folds across the bare forearm at {v[some[0]]}")
            break
        target = np.array([v[list(near[i])].mean(0) for i in some])
        v[some] = target if step == 1. else v[some] + step * (target - v[some])
    return v.astype(R)


def forearm(v, faces, elbow, wrist):
    """Stretching the arm to fit the hero can fold a narrow triangle back on
    itself. Ease only the smooth shaft, clear of the elbow and the cut end."""
    axis = wrist - elbow
    along = (v - elbow) @ axis / (axis @ axis)
    plain = (along > .4) & (along < .95)
    return iron(v, faces, plain, sharp=-1., step=.15, require_smooth=True)


class Shin(Limb):
    """The sculptures cut a trouser leg off with a wide tube around the shin, which a thigh leaves
    when the knee bends. Above the knee this one counts nothing as further than that."""
    def __call__(self, P):
        q = super().__call__(P)
        reach = np.sqrt((q[:, :2] ** 2).sum(-1))
        near = 1 - ramp(-3, -9, q[:, 2]) * (1 - np.minimum(1, 8 / np.maximum(reach, 1e-6)))
        q[:, :2] *= near[:, None]
        return q


class Guard(Stance):
    """The guard of a hero with the limbs of the company. `to` keeps where the joints of the
    hero are in the same pose."""
    def __init__(self, woman, joints, guard, yaw, palm, heels):
        super().__init__(woman)
        base = {k: dict(getattr(self, k)) for k in ('shoulder', 'elbow', 'wrist', 'hip', 'knee', 'ankle')}
        up = {'shoulder': self.chest, 'hip': self.hips}
        level = {k: {s: up[k].pivot + (p - up[k].pivot) @ up[k].frame for s, p in base[k].items()} for k in up}
        self.hips, self.chest = Turned(self.hips.pivot, self.hips.size), Turned(self.chest.pivot, self.chest.size, yaw=yaw)
        self.palm = palm
        # Turn the hero into the guard first. Every bone rotates about its own joint.
        self.turn, self.at, self.to = {}, {k: swap(np.array(v, float)) for k, v in joints.items()}, {}
        for side, bones in ARM.items():
            # The lower half of an upper arm has a bone of its own, which here is where the whole one is.
            self.turn[BICEP[side]] = spin(guard[bones[0]])
            self.to[BICEP[side]] = self.at[bones[0]] + self.turn[BICEP[side]] @ (self.at[BICEP[side]] - self.at[bones[0]])
        for bones in (*ARM.values(), *LEG.values()):
            self.to[bones[0]] = self.at[bones[0]]
            for i, bone in enumerate(bones):
                self.turn[bone] = spin(guard[bone])
                if i < 2:
                    self.to[bones[i + 1]] = self.to[bone] + self.turn[bone] @ (self.at[bones[i + 1]] - self.at[bone])

        def far(a, b):
            return float(np.linalg.norm(b - a))
        for s in SIDE:
            upper, fore, grip = ARM[s]
            # The shoulders stay where the shirt was drawn for them. `lag` brings them to the hero's.
            p = level['shoulder'][s]
            self.shoulder[s] = self.chest.at(s * abs(p[0]), p[1], p[2])
            self.elbow[s] = arr(*(self.shoulder[s] + norm(self.to[fore] - self.to[upper]) * far(base['shoulder'][s], base['elbow'][s])))
            self.hold(s, heels[s], far(base['elbow'][s], base['wrist'][s]))
            thigh, calf, foot = LEG[s]
            p = level['hip'][s]
            a, b = norm(self.to[calf] - self.to[thigh]), norm(self.to[foot] - self.to[calf])
            la, lb = far(base['hip'][s], base['knee'][s]), far(base['knee'][s], base['ankle'][s])
            # The foot stands on the ground of the company, so the leg may be a little longer.
            k = (9.5 - p[2]) / (a[2] * la + b[2] * lb)
            self.hip[s] = arr(s * abs(p[0]), 0, p[2])
            self.knee[s] = arr(*(self.hip[s] + a * la * k))
            self.ankle[s] = arr(*(self.knee[s] + b * lb * k))
            self.toe[s] = arr(0, 1, 0)
        g = self.girth
        for s in SIDE:
            bend = self.wrist[s] - self.elbow[s]
            self.thigh[s] = Limb(self.hip[s], self.knee[s], (s * .16, 1, 0), s, g)
            self.shin[s] = Shin(self.knee[s], self.ankle[s], self.toe[s], s, g)
            # The biceps lies on the side to which the elbow bends, and the thumb is on that side too.
            self.upper[s] = Limb(self.shoulder[s], self.elbow[s], norm(bend) + arr(0, .35, 0), s, g)
            self.fore[s] = Limb(self.elbow[s], self.wrist[s], self.thumb(s), s, g)
        self.neck = arr(0, -1.5, 156)

    def thumb(self, s):
        """Which side of a forearm faces the upper arm."""
        a = norm(self.shoulder[s] - self.elbow[s])
        return a + arr(0, .15, .35)

    def hold(self, s, heel, long):
        """Find the wrist of a hand that is closed around the hero's grip. `heel` leads there from
        the grip: out of the back of the hand, along the fingers and to the thumb."""
        fore, grip = ARM[s][1:]
        heel = np.array(heel, float) * (s, 1, 1)
        # A strike turns the grip further than any wrist bends. ArmHarness.cpp lets a fist
        # slide around the handle until its wrist is on the side of the elbow, and so does this. It
        # turns the end of the forearm about that wrist, so this bone lies in it.
        bar = self.turn[grip][:, 2]
        a, b = (v - (v @ bar) * bar for v in (self.turn[grip] @ heel, self.to[fore] - self.to[grip]))
        self.turn[grip] = spin(bar * np.arctan2(np.cross(a, b) @ bar, a @ b)) @ self.turn[grip]
        self.to[TWIST[s]] = self.to[grip] + self.turn[grip] @ heel
        self.wrist[s] = arr(*(self.elbow[s] + norm(self.to[TWIST[s]] - self.to[fore]) * long))
        heel = self.to[TWIST[s]] - self.to[grip]
        self.at[TWIST[s]] = self.at[grip] + self.turn[grip].T @ heel
        self.turn[TWIST[s]] = between(heel, self.to[fore] - self.to[TWIST[s]]) @ self.turn[grip]
        upper = ARM[s][0]
        e, thumb = norm(self.to[TWIST[s]] - self.to[fore]).astype(float), self.turn[TWIST[s]][:, 2]
        root = np.cross(e, self.to[upper] - self.to[fore])
        turned = np.arctan2(thumb @ root, thumb @ np.cross(root, e)) - np.radians(EASE[s])
        self.turn[fore] = (spin(e * np.sin(turned) * SHARE) @ hinge(self.to[upper], self.to[fore], self.to[TWIST[s]])
                           @ hinge(self.at[upper], self.at[fore], self.at[grip]).T)
        # A folded arm touches itself, and skin that is made there tears when the elbow opens. So
        # the upper arm swings back from the forearm for that long.
        u, f = norm(self.to[fore] - self.to[upper]).astype(float), e
        axis, bent = np.cross(f, u), np.arccos(np.clip(u @ f, -1, 1))
        self.swing = getattr(self, 'swing', {}) | {s: spin(axis / np.linalg.norm(axis) * min(0, np.radians(OPEN) - bent))}

    def fold(self, s, v, bind):
        """Points of a bare arm in the guard."""
        E = self.elbow[s]
        return v + bind['Bicep' + SIDE[s]][:, None] * ((v - E) @ self.swing[s] + E - v)

    def reach(self, m, s, fine=1.):
        """The bare arm, with the elbow opened."""
        view, turn, E = copy(self), self.swing[s], self.elbow[s]
        view.shoulder = self.shoulder | {s: arr(*(E + turn @ (self.shoulder[s] - E)))}
        view.upper = self.upper | {s: Limb(view.shoulder[s], E, turn @ self.upper[s].y, s, self.girth)}
        # The frame of the hand: its back, the thumb and the fingers.
        return Wrist(m, view, s, (self.turn[ARM[s][2]] * (s, 1, 1))[:, (0, 2, 1)], self.thumb(s), fine)


class Wrist(Hand):
    """A bare arm from inside the rolled sleeve to the wrist. Gloves.cpp puts the hand on it, whose
    fingers move."""
    def __init__(self, m, s, side, frame, thumb, fine):
        self.m, self.s, self.side, self.pose, self.fine = m, s, side, 'arm', fine
        self.kin, self.tag, self.digits = ASPEN if s.woman else ROWAN, SIDE[side], []
        # The muscle bellies share a layer of flesh across the elbow.
        self.kin = dict(self.kin, sinew=.62 * self.kin['sinew'])
        self.soft = 1 - self.kin['sinew']
        self.o, self.frame = s.wrist[side], frame.astype(R)
        # Forearms were drawn hanging or held out. This one may point anywhere, and it turns with the hand.
        self.arm = Limb(s.elbow[side], self.o, thumb, side)
        d = self.frame[:, 0] @ self.arm.frame
        self.roll = float(np.arctan2(d[1], d[0]))

    def skin(self, P):
        a, (h, w), g, L = self.around(P), self.kin['wrist'], self.kin['girth'], self.arm.long
        # Its last part is the plain bar that Hand.h begins with. The very end shrinks away under the
        # hand's skin, so that no seam shows. The end of the ulna stands out just above.
        plain = ramp(L - 7, L - 2, a[:, 2])
        d = self.fore(P) * (1 - plain) + slab(a, w, h, h * .887) * plain + .3 * g * ramp(L - 1.1, L - .3, a[:, 2])
        d = smin(d, egg(a, (h * (.55 - .15 * self.soft), -w * .58, L - 4.), (1.2 * g, 1.2 * g, 1.6 * g)), (.9 + .6 * self.soft) * g)
        return smax(d, a[:, 2] - L + .4, .4)

    def finger(self, i):
        return [self.o], None


class Body:
    """What a hero wears under the gear, and the bare forearms."""
    def __init__(self, name, joints, measure, fine=1., budget=40000):
        self.name, self.size, self.woman = name, measure, name == 'Aspen'
        self.s = s = Guard(self.woman, joints, measure['guard'], measure['yaw'], measure['palm'], measure['heels'])
        self.m = m = Figure(name)
        s.bones(m)
        b = physique(name, m, s, fine)
        shirt, trousers, leather, skin = (Stuff(*c, **k) for c, k in (*measure['cloth'], measure['skin']))
        if not measure.get('belt'):
            b.belt = lambda *a: None  # Traveler.cpp straps its own around every coat.
        b.shirt(shirt)
        self.hands = {}
        for side in SIDE:
            b.sleeve(side, shirt)
            b.trousers(side, trousers)
            b.shoe(side, leather)
            self.hands[side] = s.reach(m, side, fine)
            self.hands[side].cast(skin)
        m.rich = {'hand': 1.3, 'sleeve': 1.8, 'shoe': .35, 'trousers': 1.1, 'laces': .8, 'shirt lace': .8, 'breast': .5}
        self.cast = sum(len(p[1]) for p in m.parts)
        if budget:
            m.thin(budget)
        self.smooth()
        self.paint(fine > 1.2)
        self.shaped()
        self.dress()

    def smooth(self):
        """Iron the bare arms and the top of the shoulders."""
        parts = {p[0]: p for p in self.m.parts}
        for i, (k, v, f, *rest) in enumerate(self.m.parts):
            if k.startswith('hand'):
                side = NEAR if 'Near' in k else FAR
                limb = self.hands[side].s.upper[side]
                plain = (rest[1]['Hand' + SIDE[side]] < .01) & (limb(v)[:, 2] > limb.long - 6)
            elif k == 'shirt':
                plain = (v[:, 2] > 146) & (np.abs(v[:, 0]) > 10)
                for tag in SIDE.values():
                    seam = parts['sleeve' + tag][1]
                    plain[plain] = ((v[plain][:, None] - seam) ** 2).sum(-1).min(-1) > 1.5 ** 2
            else:
                continue
            self.m.parts[i] = k, iron(v, f, plain, .5 if k != 'shirt' else -1), f, *rest

    # The size of the hero.
    def shaped(self):
        """Work out how much wider the hero is than the sculpture at every height and along every limb."""
        m, s, size = self.m, self.s, self.size
        parts = {p[0]: p for p in m.parts}

        def share(p, *keys):
            return sum((w for k, w in p[4].items() if k.startswith(keys)), np.zeros(len(p[1]), R))
        head = self.s.at['Head']
        shoulders = (s.at['SwordArm'][2] + s.at['GuardArm'][2]) / 2
        mid = np.mean([s.shoulder[k][2] for k in SIDE])
        self.rise = np.array([(80, s.at['RearThigh'][2] - 1.2 * (98 - 80)), (98, s.at['RearThigh'][2]), *size.get('rise', ()),
                              (mid, shoulders), (HEAD, head[2]), (HEAD + 10, head[2] + 12.5)], float).T
        z = np.arange(82., 148, 1.5)
        top = np.array([mid, 157, HEAD, HEAD + 10])
        across = abs(s.at['SwordArm'][0] - s.at['GuardArm'][0]) / abs(s.shoulder[NEAR][0] - s.shoulder[FAR][0])
        neck = size['neck']
        even = shoulders / mid
        v = parts['shirt'][1][share(parts['shirt'], 'Bicep') < .15]
        lo, hi = extent(v[:, 2], np.abs(v[:, 0]), z, 2.2)
        back, front = extent(v[:, 2], v[:, 1], z, 2.2)
        if 'trunk' in size:
            rows = np.array(size['trunk'], float).T
            at, wide, deep = (np.interp(self.lift(z), rows[0], rows[i]) for i in (1, 2, 3))
            sx, sy, middle, chest = wide / hi, 2 * deep / (front - back), (front + back) / 2, neck - 1.5
        else:
            # As it was sculpted, standing where the hips and the shoulders of the hero are.
            # Carry the waist into the pelvis without flaring out at the hem.
            sx = even * (1 - .11 * ramp(114, 91, z))
            sy = even * (1 - .09 * ramp(116, 96, z))
            chest = np.mean([s.at[ARM[k][0]][1] - s.shoulder[k][1] * even for k in SIDE])
            middle, at = np.zeros(len(z)), np.interp(z, (98, mid), (s.at['RearThigh'][1], chest))
            rows = self.lift(z), at + (front + back) / 2 * sy, hi * sx, (front - back) / 2 * sy
        self.outline = rows
        self.span = np.concatenate([z, top]), np.concatenate([sx, [across, (across + NECK) / 2, NECK, NECK]])
        self.depth = self.span[0], np.concatenate([sy, [(sy[-1] + NECK) / 2, NECK * .97, NECK, NECK]])
        self.centre = self.span[0], np.concatenate([middle, [-.4 + .4 * middle[-1], -.6, -.6, -.6]])
        self.lead = self.span[0], np.concatenate([at, [chest, neck - .6, neck, neck]])
        smooth = np.arange(80., 175, .5)
        for key in ('span', 'depth', 'centre', 'lead'):
            t, y = getattr(self, key)
            setattr(self, key, (smooth, soft(smooth, np.interp(smooth, t, y), smooth, 2.5)))
        self.lag = {}
        self.lag = {k: s.at[ARM[k][0]] - self.trunk(s.shoulder[k][None])[0] for k in SIDE}
        # A limb is as thick as its row says, front to back and side to side.
        self.girths = {}
        for side, tag in SIDE.items():
            for bone, part, limb, key in (('Bicep', 'sleeve', s.upper[side], 'arm'), ('Leg', 'trousers', s.thigh[side], 'thigh'),
                                          ('Shin', 'trousers', s.shin[side], 'calf')):
                # The boot is the outside of a leg where it covers the trousers.
                names = [part + tag] + (['shoe' + tag] if bone == 'Shin' else [])
                key_ = 'Leg' + tag + 'Shin' if bone == 'Shin' else bone + tag
                q = np.vstack([(parts[k][1][parts[k][4][key_] > .6] - limb.a) @ limb.frame for k in names])
                t = np.linspace(0, limb.long, 15)
                row = np.array(size.get(key, ()), float).T
                (x0, x1), (y0, y1) = extent(q[:, 2], q[:, 0], t, 2.6, 2), extent(q[:, 2], q[:, 1], t, 2.6, 2)
                t = t / limb.long
                rows = [2 * np.interp(t, *row) / (x1 - x0), 2 * np.interp(t, *row) / (y1 - y0)] if key in size else [even + 0 * t] * 2
                if bone != 'Shin' and 'root' in size:
                    # It begins at the scale of the trunk, so that a sleeve or a hip grows out of it.
                    root, by = size['root'][key != 'arm'], ramp(0, size['root'][2], t)
                    rows = [root + (k - root) * by for k in rows]
                elif bone == 'Leg' and key not in size:
                    rows = [r * (.9 + .1 * ramp(.08, .52, t)) for r in rows]
                if bone == 'Bicep':
                    # The bare arm inherits the sleeve's scale. If the ribs cut
                    # off one side of the sleeve, its flat end pokes out when bent.
                    sx, sy = (scale[t > .75] for scale in rows)
                    if np.any(np.maximum(sx, sy) > 1.5 * np.minimum(sx, sy)):
                        raise ValueError(f"{self.name} would stretch the elbow across its sleeve ({tag})")
                # Muscles lie around a bone unevenly. Armor turns about its middle.
                mid = ramp(0, .3, t) * (ramp(1.05, .75, t) if bone != 'Shin' else 1) * size['middle']
                self.girths[bone, side] = t, *rows, (x0 + x1) / 2 * mid, (y0 + y1) / 2 * mid
            row = np.array(size.get('fore', ((0, even), (1, size['palm']))), float).T
            self.girths['Elbow', side] = row[0], row[1], row[1], 0 * row[0], 0 * row[0]

    def lift(self, z):
        return np.interp(z, *self.rise)

    def trunk(self, v):
        z = v[:, 2]
        sx, sy, c, at = (np.interp(z, *k) for k in (self.span, self.depth, self.centre, self.lead))
        out = np.stack([v[:, 0] * sx, at + (v[:, 1] - c) * sy, self.lift(z)], -1)
        for side, off in self.lag.items():
            near = np.linalg.norm((v - self.s.shoulder[side]) * (1, .8, 1), axis=1)
            out += off * np.exp(-(near / 9.) ** 2)[:, None]
        return out

    def tuck(self, p):
        """The neck of a hero, moved under the shirt of this body where it would show through."""
        z = np.interp(p[:, 2], self.rise[1], self.rise[0])
        sx, sy, c, at = (np.interp(z, *k) for k in (self.span, self.depth, self.centre, self.lead))
        v = np.stack([p[:, 0] / sx, c + (p[:, 1] - at) / sy, z], -1).astype(R)
        by = physique(self.name, self.m, self.s).tuck(v) - v
        return p + by * np.stack([sx, sy, np.interp(z, self.rise[0][1:], np.diff(self.rise[1]) / np.diff(self.rise[0]))], -1)

    def limb(self, v, limb, a, b, girth):
        q = (v - limb.a) @ limb.frame
        t = q[:, 2] / limb.long
        sx, sy, x, y = (np.interp(t, girth[0], k) for k in girth[1:])
        F = limb.frame.astype(float)
        return a + ((q[:, 0] - x) * sx)[:, None] * F[:, 0] + ((q[:, 1] - y) * sy)[:, None] * F[:, 1] + (t * np.linalg.norm(b - a))[:, None] * F[:, 2]

    def bicep(self, v, side):
        """An upper arm. The one in the sleeve was made with its elbow open."""
        s, (a, b, _) = self.s, ARM[side]
        turn, E = s.swing[side] if self.bare else np.eye(3), s.elbow[side]
        v = self.limb((v - E) @ turn + E, s.upper[side], s.to[a], s.to[b], self.girths['Bicep', side])
        return (v - s.to[b]) @ turn.T + s.to[b]

    def grow(self, v, bind):
        """Points of the sculpture at the size of the hero, still in the guard."""
        s, v = self.s, v.astype(float)
        out, total = np.zeros_like(v), np.zeros(len(v))

        def share(w, to):
            nonlocal total
            out[:] += w[:, None] * to
            total = total + w
        none = np.zeros(len(v))
        trunk = bind.get('Body', none) + bind.get('Chest', none)
        if self.loose:
            # The skirt hangs from the hips. It is moved by the legs but it is not one.
            trunk = trunk + bind.get('LegNear', none) + bind.get('LegFar', none)
        share(trunk, self.trunk(v))
        for side, tag in SIDE.items():
            b, (h, k, f) = ARM[side][1], LEG[side]
            wrist = s.to[TWIST[side]]
            rows = [('Bicep' + tag, lambda: self.bicep(v, side)),
                    ('Elbow' + tag, lambda: self.limb(v, s.fore[side], s.to[b], wrist, self.girths['Elbow', side])),
                    ('Hand' + tag, lambda: wrist + (v - s.wrist[side]) * s.palm),
                    ('Leg' + tag + 'Shin', lambda: self.limb(v, s.shin[side], s.to[k], s.to[f], self.girths['Shin', side])),
                    ('Leg' + tag + 'Foot', lambda: self.tread(v, side))]
            if not self.loose:
                rows.append(('Leg' + tag, lambda: self.limb(v, s.thigh[side], s.to[h], s.to[k], self.girths['Leg', side])))
            for key, made in rows:
                if key in bind and bind[key].any():
                    share(bind[key], made())
        return out / total[:, None]

    def tread(self, v, side):
        wide, long, high = self.size['foot']
        return self.s.to[LEG[side][2]] + (v - self.s.ankle[side]) * (wide, long, high)

    def crease(self, v, bind, near):
        """In its crook an elbow bends over more of the arm than a sleeve does, or the skin there
        folds through itself."""
        side = NEAR if near else FAR
        tag, limb = SIDE[side], self.hands[side].s.upper[side]
        along, crook = norm(limb.z + self.s.fore[side].z), norm(self.s.fore[side].z - limb.z)
        half = 4.5 + CROOK * ramp(0, 4, (v - limb.b) @ crook)
        w, hand = ramp(-1, 1, (v - limb.b) @ along / half), bind['Hand' + tag]
        return {'Bicep' + tag: (1 - w) * (1 - hand), 'Elbow' + tag: w * (1 - hand), 'Hand' + tag: hand}

    def ankle(self, v, near):
        """What is low belongs to the foot, however far the shin leans over it."""
        w, tag = ramp(15, 8.5, v[:, 2]), 'Leg' + SIDE[NEAR if near else FAR]
        return {tag + 'Foot': w, tag + 'Shin': 1 - w}

    def skin(self, name, v, bind, p):
        """Bones of the hero for points of the sculpture v, which are at p in the guard."""
        s, size, none = self.s, self.size, np.zeros(len(v))
        out = {}

        def put(bone, w):
            out[bone] = out.get(bone, none) + w
        trunk = bind.get('Body', none) + bind.get('Chest', none)
        x, z = p[:, 0], p[:, 2]
        (a, b), (c, d) = size['pelvis'], size['ribs']
        pelvis, ribs = ramp(a, b, z), ramp(c, d, z)
        lo, hi, inner, outer = size['collar']
        blade = .32 * ramp(lo, hi, z) * ramp(inner, outer, np.abs(x))
        put('Pelvis', trunk * pelvis), put('Spine', trunk * (1 - pelvis - ribs)), put('Chest', trunk * (ribs - blade))
        put('ClavicleR', trunk * blade * (x < 0)), put('ClavicleL', trunk * blade * (x >= 0))
        for side, tag in SIDE.items():
            (upper, fore, _), (thigh, calf, foot) = ARM[side], LEG[side]
            w = bind.get('Bicep' + tag, none)
            pull = .30 * ramp(lo, hi, z) * ramp(outer + 6, inner, np.abs(x))
            roll = ramp(*ROLL, (p - s.to[upper]) @ (s.to[fore] - s.to[upper]) / np.sum((s.to[fore] - s.to[upper]) ** 2))
            put('ClavicleR' if side == NEAR else 'ClavicleL', w * pull)
            put(upper, w * (1 - pull) * (1 - roll)), put(BICEP[side], w * (1 - pull) * roll)
            w = bind.get('Elbow' + tag, none) + bind.get('Hand' + tag, none)
            t = np.clip((v - s.fore[side].a) @ s.fore[side].z / s.fore[side].long, 0, 1)
            twist = ramp(.15, .85, t)
            put(TWIST[side], w * twist), put(fore, w * (1 - twist))
            put(thigh, bind.get('Leg' + tag, none)), put(calf, bind.get('Leg' + tag + 'Shin', none))
            w = bind.get('Leg' + tag + 'Foot', none)
            toe = ramp(*size['toe'], p[:, 1] - s.to[foot][1])
            put(foot, w * (1 - toe)), put(foot[:4] + 'Toe', w * toe)
        out = {k: w for k, w in out.items() if w.max() > 1e-3}
        total = sum(out.values())
        return {k: w / total for k, w in out.items()}

    def rest(self, p, out, weights, side=None):
        """Undo the guard, or for a bare arm the pose it was made in. A crook that is folded in the
        rest pose has no normals of its own there, so they are brought along."""
        s = self.s
        A, b = np.zeros((len(p), 3, 3)), np.zeros((len(p), 3))
        for bone, w in weights.items():
            key = bone.replace('Toe', 'Foot')
            turn = s.turn.get(key, np.eye(3))
            at, to = (s.at[key], s.to[key]) if key in s.turn else (np.zeros(3), np.zeros(3))
            if side and bone in (ARM[side][0], BICEP[side]):
                fore = ARM[side][1]
                turn, at, to = s.swing[side] @ turn, s.at[fore], s.to[fore]
            A += w[:, None, None] * turn
            b += w[:, None] * (to - turn @ at)
        q = np.linalg.solve(A, np.stack([p - b, out], -1))
        return q[..., 0], unit(q[..., 1])

    def paint(self, fast):
        """Paint it as it stands: folds, shadows and wear. A folded arm shades itself, and that
        would stay on it when it opens. So the arms are painted a second time on their own."""
        import bpy
        parts, bare = self.m.parts, {'hand' + tag: s for s, tag in SIDE.items()}

        def colors(some):
            self.m.parts = some
            obj = self.m.mesh(fast)
            data = obj.data
            dye = np.empty(len(data.vertices) * 4, R)
            data.color_attributes['Dye'].data.foreach_get('color', dye)
            bpy.data.objects.remove(obj)
            bpy.data.meshes.remove(data)
            return dye.reshape(-1, 4)[:, :3]
        self.dye = colors([(p[0], self.s.fold(bare[p[0]], p[1], p[4]), *p[2:]) if p[0] in bare else p for p in parts])
        arms = colors([p for p in parts if p[0] in bare])
        self.dye[np.concatenate([np.full(len(p[1]), p[0] in bare) for p in parts])] = arms
        self.m.parts, at = parts, 0
        for name, v, faces, *_ in parts:
            if name in bare:
                self.dye[at:at + len(v)] = self.wash(self.dye[at:at + len(v)], v, faces, self.hands[bare[name]])
            at += len(v)

    def wash(self, dye, v, faces, hand):
        """Take single dark points out of the paint of an arm, and let it end in the plain skin that
        the hand in Gloves.cpp begins with."""
        edges = np.array([(f[i], f[i - 1]) for f in faces for i in range(len(f))])
        count = np.bincount(edges.ravel(), minlength=len(v))[:, None]
        for _ in range(3):
            around = np.stack([np.bincount(edges[:, 0], dye[edges[:, 1], k], len(v)) + np.bincount(edges[:, 1], dye[edges[:, 0], k], len(v))
                               for k in range(3)], -1)
            dye = np.where(count, around / np.maximum(count, 1), dye)
        a = hand.around(v)
        turn, end = np.arctan2(a[:, 1], a[:, 0]), ramp(hand.arm.long - 7, hand.arm.long - 2.5, a[:, 2])[:, None]
        plain = pigment(self.size['skin'][0][0])[:3] * (.96 + .12 * np.sin(turn) + .04 * np.cos(turn))[:, None]
        return dye * (1 - end) + np.minimum(plain, 1) * end

    def dress(self):
        """Bring every part to the hero."""
        n, at = len(self.dye), 0
        self.guard, self.faces, self.names, self.weights = np.zeros((n, 3)), [], [], {}
        cast, out = np.zeros((n, 3)), np.zeros((n, 3))
        for name, v, faces, _, bind, _ in self.m.parts:
            self.loose, self.bare = not name.startswith(('trousers', 'shoe')), name.startswith('hand')
            if name.startswith('shoe') and 'sole' not in name:
                bind = self.ankle(v, 'Near' in name)
            if self.bare:
                bind = self.crease(v, bind, 'Near' in name)
            here = slice(at, at + len(v))
            cast[here], out[here] = v, normals(v.astype(float), faces)
            self.guard[here] = p = self.grow(v, bind)
            for bone, x in self.skin(name, v, bind, p).items():
                self.weights.setdefault(bone, np.zeros(n))[here] = x
            # Thinning leaves a few pairs of faces back to back. They enclose nothing.
            twins = Counter(frozenset(f) for f in faces)
            # The mirror turns every face around.
            self.faces.extend(tuple(i + at for i in f[::-1]) for f in faces if twins[frozenset(f)] == 1)
            self.names.extend([name] * len(v))
            at += len(v)
        self.bones = sorted(self.weights)
        self.table = np.stack([self.weights[k] for k in self.bones], -1)
        cast, self.guard, self.dye = self.close(cast, self.guard, self.dye)
        self.ease(cast, out)
        self.points, self.shade = np.zeros((n, 3)), np.zeros((n, 3))
        bare = {'hand' + tag: s for s, tag in SIDE.items()}
        for name in set(self.names):
            mine = np.array([k == name for k in self.names])
            here = np.flatnonzero(mine)
            first = here[0]
            faces = [tuple(i - first for i in f[::-1]) for f in self.faces if mine[f[0]]]
            if name in bare:
                side = bare[name]
                self.guard[here] = forearm(self.guard[here], faces, self.s.to[ARM[side][1]], self.s.to[TWIST[side]])
            out = normals(self.guard[here], faces)
            self.points[here], self.shade[here] = self.rest(self.guard[here], out, dict(zip(self.bones, self.table[here].T)), bare.get(name))

    def close(self, v, *more, rim=4):
        """An arm that hangs along the ribs cuts a long hole into the shirt, whose lid reaches far
        down into the sleeve. Draw the lid flat across the ribs, or it hangs there like a tongue
        when the arm is raised."""
        names, table = np.array(self.names), self.table
        lid = np.zeros(len(v), bool)
        for side in SIDE:
            held = table[:, np.isin(self.bones, (*ARM[side], TWIST[side], BICEP[side]))].sum(-1)
            lid |= (names == 'shirt') & (held > .06) & (self.s.upper[side](v)[:, 2] > 6)
        ways = np.array([(a, b) for f in self.faces if names[f[0]] == 'shirt' for a, b in zip(f, f[1:] + f[:1])])
        ways = np.unique(np.sort(ways, -1), axis=0)
        ways = np.concatenate([ways, ways[:, ::-1]])
        for _ in range(rim):
            lid[ways[lid[ways[:, 0]], 1]] = True
        ways = ways[lid[ways[:, 0]]]
        many = np.maximum(1, np.bincount(ways[:, 0], minlength=len(v)))[lid, None]
        out = []
        for what in (v, *more):
            what = what.astype(float)
            for _ in range(400):
                what[lid] = np.stack([np.bincount(ways[:, 0], what[ways[:, 1], i], len(v))[lid] for i in range(3)], -1) / many
            out.append(what)
        return out

    def ease(self, v, out, wide=3., keep=1.35, give=6., seam=1.2, root=(.5, 0.), pit=8.):
        """Cloth is stretched more around a hero than along. A fold would grow into a blade, and
        two layers would cut through each other where one follows an arm or a leg more closely.
        So all cloth in one place moves together, and its relief grows the same in every direction.
        `give` is how far a joint is spread over the cloth, or a raised arm folds the shoulder.
        `root` is the share of an arm that the ribs do not follow at all. The sword arm would drag
        the shirt out of the armor. The other one crosses the chest and needs the softer turn.
        `seam` holds what touches together, whichever way it faces."""
        names = np.array(self.names)
        cloth = np.flatnonzero(~(np.char.startswith(names, 'hand') | np.char.startswith(names, 'shoe')))
        small = np.isin(names, ('laces', 'shirt lace', 'belt'))
        main = cloth[~small[cloth] & (names[cloth] != 'breast')]
        # The underside of a sleeve lies on the ribs, but it is as far from them as the way through
        # the armpit. How far down an arm it is counts like a fourth direction and keeps them apart.
        down, below = np.zeros(len(v)), {}
        for side, tag in SIDE.items():
            along = self.s.upper[side](v)[:, 2]
            down += np.clip(along, 0, np.where(names == 'sleeve' + tag, along, pit))
            below[side] = (names == 'sleeve' + tag) * ramp(pit, pit + 10, along)
        V, N = np.column_stack([v, down]).astype(np.float32), out.astype(np.float32)

        def around(some, reach, facing):
            """How near all cloth is to some of it."""
            a, b = V[some], V[main]
            d = (a ** 2).sum(-1)[:, None] + (b ** 2).sum(-1) - 2 * a @ b.T
            w = np.exp(-d / (2 * reach * reach))
            if facing:
                w *= np.where(small[some][:, None], 1, np.clip(N[some] @ N[main].T + .15, 1e-6, 1))
            return w

        def mean(what, reach, facing=True):
            """Of the cloth around every point. Where points crowd, each counts for less, so that
            no corner pulls at its neighbors."""
            area = np.concatenate([1 / around(k, reach, facing).sum(-1) for k in np.array_split(main, 40)])
            rows = []
            for some in np.array_split(cloth, 40):
                w = around(some, reach, facing) * area
                rows.append((w / w.sum(-1, keepdims=True)).astype(float) @ what[main])
            return np.vstack(rows)
        p, table = self.guard.copy(), self.table.copy()
        p[cloth] = mean(self.guard, wide) + (v[cloth] - mean(v, wide)) * keep
        chest = np.eye(len(self.bones))[self.bones.index('Chest')]
        for side, most in zip(SIDE, root):
            arm = np.isin(self.bones, (*ARM[side], TWIST[side], BICEP[side]))
            held = table[cloth][:, arm].sum(-1, keepdims=True)
            stays = np.where(held > .98, chest, table[cloth] * ~arm / np.maximum(.02, 1 - held))
            follows = table[cloth] * arm / np.maximum(.02, held)
            goes = np.where(held > .02, ramp(most, 1, held), 0)
            # Below the armpit all of a sleeve belongs to the arm.
            goes = np.maximum(goes, below[side][cloth, None])
            table[cloth] = follows * goes + stays * (1 - goes)
        table[cloth] = mean(table, give)
        table[cloth] = mean(table, seam, False)
        for side, tag in SIDE.items():
            limb = self.s.upper[side]
            hem = (names == 'sleeve' + tag) & (limb(v)[:, 2] > limb.long - 5)
            if table[hem][:, np.isin(self.bones, (*ARM[side], TWIST[side], BICEP[side]))].sum(-1).min() < .9:
                raise ValueError(f"{self.name} would lift an arm out of its sleeve ({tag})")
            # A cuff cut off by the armhole can pass the whole-arm test above:
            # the forearm alone carries it, leaving the upper arm bare on a raise.
            upper = np.isin(self.bones, (ARM[side][0], BICEP[side]))
            if table[hem][:, upper].sum(-1).mean() < .5:
                raise ValueError(f"{self.name} would leave its sleeve on the forearm ({tag})")
        self.guard, self.table = self.seat(p, names), table
        # The cloth should run back down the shin just below the kneecap. Scaling a
        # bent leg radially leaves a bulge there, especially on the leading knee.
        for side, tag in SIDE.items():
            hip, knee, ankle = (self.s.to[k] for k in LEG[side])
            down = norm(norm(knee - hip) + norm(ankle - knee))
            front = norm(norm(knee - hip) - norm(ankle - knee))
            leg = names == 'trousers' + tag
            off = self.guard[leg] - knee
            radius = self.girths['Shin', side][1][0] * 6
            low = np.exp(-((off @ down - radius * .6) / radius) ** 2)
            self.guard[leg] -= np.outer(low * ramp(0, radius, off @ front) * (.22 * radius), front)
        self.cover(v, out, names)

    def seat(self, p, names, span=11.):
        """Root the sleeves inside the armhole of a cuirass. On its edge they would slide along
        the leather when an arm swings, and the shirt would come out through the side."""
        p, sewn = p.copy(), np.isin(names, ('shirt', 'sleeveNear', 'sleeveFar'))
        for side in SIDE:
            some = np.flatnonzero(sewn & (p[:, 0] * side > 0))
            shoulder = self.s.to[ARM[side][0]]
            q, top = p[some], shoulder[2]
            # A fixed inset can swallow the entire inside of a narrow sleeve.
            deep = .105 * abs(shoulder[0])
            z, at, *half = self.outline
            off = q[:, :2] - np.outer(np.interp(q[:, 2], z, at), (0, 1))
            half = np.stack([np.interp(q[:, 2], z, k) for k in half], -1)
            far = np.linalg.norm(off, axis=1)
            beyond = (np.linalg.norm(off / half, axis=1) - 1) * half[:, 0] - 3
            by = deep * np.cos(np.clip(beyond / span, -1, 1) * np.pi / 2) ** 2 * ramp(.5, .85, np.abs(q[:, 0]) / far)
            by *= ramp(top + 5, top - 5, q[:, 2]) * ramp(top - 44, top - 34, q[:, 2])
            p[some, :2] -= off * (by / far)[:, None]
        return p

    def cover(self, v, out, names, wide=3.):
        """Lift the skirt of the shirt off the trousers wherever a leg would show through it. Cloth
        and lining are lifted together and gently, so that no hem is torn."""
        from mathutils.bvhtree import BVHTree
        legs = [f[::-1] for f in self.faces if names[f[0]].startswith('trousers')]
        tree = BVHTree.FromPolygons(self.guard.tolist(), legs)
        low = np.flatnonzero((names == 'shirt') & (v[:, 2] < 106))
        far = ((v[low][:, None] - v[low]) ** 2).sum(-1)
        near = np.exp(-far / (2 * wide ** 2))
        crowd = near.sum(-1)
        # The way out of the cloth, the same for the cloth and its lining. Never down, or it hangs out below.
        way = v[low] - (0, v[low][:, 1].mean(), 0)
        face = np.array([(out[i] @ (w * (1, 1, 0))) > 0 for i, w in zip(low, way)])
        way = unit(near[:, face] @ out[low[face]] * (1, 1, 0))
        raised = np.zeros(len(low))
        for _ in range(30):
            need = np.zeros(len(low))
            for k in np.flatnonzero(face):
                # From a little under the cloth, is the outside of a leg still ahead?
                start = self.guard[low[k]] - way[k]
                _, n, _, far_ = tree.ray_cast(start.tolist(), way[k].tolist(), 8.)
                if n is not None and np.dot(n, way[k]) > .2:
                    need[k] = far_
            if need.max() < .15:
                break
            # As much as the neighbors need that need anything, times how many of them do.
            weigh = near * (need > 0)
            much = weigh @ need / np.maximum(weigh.sum(-1), 1e-9) * ramp(0, .35, weigh.sum(-1) / crowd)
            self.guard[low] += (much * ramp(106, 100, v[low][:, 2]))[:, None] * way
            raised = np.maximum(raised, need)
        # What lay inside a leg was painted in its shadow.
        clean = np.exp(-far / (2 * 3.6 ** 2)) * ramp(1.5, .2, raised) + 1e-9
        self.dye[low] += ((clean @ self.dye[low] / clean.sum(-1, keepdims=True) - self.dye[low]) * ramp(.2, 1.5, raised)[:, None])

    # Into the sculpt of the hero.
    def join(self, m, finish, region):
        """Add everything to a Sculpt. `finish` and `region` turn the name of a part into numbers."""
        from mathutils import Vector
        self.start = len(m.vertices)
        m.vertices.extend(Vector(p) for p in swap(self.points).tolist())
        m.dyes.extend(np.column_stack([self.dye, np.ones(len(self.dye), R)]).ravel().tolist())
        m.faces.extend(tuple(i + self.start for i in f) for f in self.faces)
        m.finishes.extend(finish(k) for k in self.names)
        m.regions.extend(region(k) for k in self.names)
        m.leans.update((self.start + i, (Vector(n), 1.)) for i, n in enumerate(swap(self.shade).tolist()))
        m.locks.extend([0] * len(self.names))
        m.expression.extend([(0., 0.)] * len(self.names))

    def joints(self, bones):
        """The skeleton with the end of either forearm where the wrists of this body are."""
        seat = {bone: tuple(swap(self.s.at[bone]).tolist()) for bone in TWIST.values()}
        return [(key, seat.get(key, at), tail, parent) for key, at, tail, parent in bones]

    def bend(self, index):
        """The weights of one point of that Sculpt."""
        row = self.table[index - self.start]
        return {k: float(w) for k, w in zip(self.bones, row) if w > .004}


def wear(m, bones, measure, **how):
    """Give a Sculpt of a hero its body."""
    import figure as kit
    body = Body(m.name, {key: at for key, at, _, _ in bones}, measure, **how)
    skin, leather = ('hand', 'breast'), ('shoe', 'belt', 'laces', 'shirt lace')
    zones = {'sleeveNear': kit.ARM_R, 'sleeveFar': kit.ARM_L, 'trousersNear': kit.REAR, 'trousersFar': kit.LEAD,
             'handNear': kit.HAND_R, 'handFar': kit.HAND_L}
    neck = np.flatnonzero(np.array(m.regions) == kit.NECK)
    for i, p in zip(neck, swap(body.tuck(swap(np.array([m.vertices[i] for i in neck]))))):
        m.vertices[i] = m.vertices[i].__class__(p)
    body.join(m, lambda k: kit.SKIN if k.startswith(skin) else kit.HIDE if k.startswith(leather) else kit.CLOTH,
              lambda k: zones.get(k, (kit.SHOE_R if k.endswith('Near') else kit.SHOE_L) if k.startswith('shoe') else kit.TORSO))
    return body
