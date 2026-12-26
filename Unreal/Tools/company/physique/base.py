"""What a body offers to whoever dresses it.

Space: centimeters, the figure faces +Y, +X is the far side, Z is up. `s` is a
company.anatomy.Stance: joints, limb frames and the turned frames of hips, chest and
head. Every form takes points as an (n, 3) float32 array in that space and returns the
signed distance to the skin, negative inside. A garment is the same form a little further
out: `plate(form(P), edge(P), lift, thick)` in company.forge.
"""
import numpy as np

from ..anatomy import FAR, NEAR, SIDE  # noqa: F401
from ..figure import Stuff
from ..forge import R, smin

SHIRT = Stuff(0x5b7f92, 0x34546c, rough=.92, mottle=.12, scale=.05, deep=0x101a2e)
TROUSERS = Stuff(0x3d5870, 0x28405a, rough=.93, mottle=.12, scale=.05, deep=0x0e1628)
LEATHER = Stuff(0x7a4c30, 0x53322c, rough=.70, mottle=.18, scale=.09, deep=0x1b0f16)


class Physique:
    """One body in one stance. m collects what is cast, fine > 1 is a quicker, coarser cast."""
    def __init__(self, m, s, fine=1.):
        self.m, self.s, self.fine = m, s, fine

    # Forms. Pure functions of space. They never cast anything.
    def torso(self, P):
        """From the base of the neck to the hips, with the roots of arms and legs."""
        raise NotImplementedError

    def upper(self, side, P):
        """Shoulder cap, upper arm and elbow."""
        raise NotImplementedError

    def leg(self, side, P):
        """Hip, thigh, knee, calf and ankle, down to the shoe."""
        raise NotImplementedError

    def foot(self, side, P):
        raise NotImplementedError

    def whole(self, P, soft=2.):
        """The body without forearms, hands, neck and head."""
        d = self.torso(P)
        for side in (NEAR, FAR):
            d = smin(d, self.upper(side, P), soft)
            d = smin(d, smin(self.leg(side, P), self.foot(side, P), 1.), soft)
        return d

    def tuck(self, P):
        """The points of the head's own neck, moved under a plain shirt where they would show through it."""
        return P

    # Garments. Each casts named parts into m and binds them to the bones of the company.
    def shirt(self, stuff=SHIRT):
        raise NotImplementedError

    def sleeve(self, side, stuff=SHIRT, long=False):
        """To just above the elbow, rolled. `long` goes on to the wrist."""
        raise NotImplementedError

    def trousers(self, side, stuff=TROUSERS):
        raise NotImplementedError

    def shoe(self, side, stuff=LEATHER):
        raise NotImplementedError

    def cast(self, shape, mid, half, step, *rest, **more):
        mid, half = np.asarray(mid, float), np.asarray(half, float)
        return self.m.cast(lambda P: shape(P.astype(R)), mid - half, mid + half, step * self.fine, *rest, **more)
