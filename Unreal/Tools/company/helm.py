"""The folded helm of the Vanguard, and the wings that two crests have, the Vanguard's and the Medic's."""
import numpy as np

from .anatomy import FAR, NEAR, profile
from .forge import R, arr, border, cmax, egg, length, norm, outline, plate, ramp, rim, smax, smin


class Helm:
    def headroom(self, P):
        """How far a place is from the helm and from the neck below it."""
        q = self.local(P)
        x, y, z = q[:, 0], q[:, 1], q[:, 2]
        helm = np.maximum((np.sqrt((x / 12.4) ** 2 + ((y + .8) / 15.) ** 2) - 1) * 12.4, -18 - z)
        return np.minimum(helm, np.sqrt(x * x + (y + 2) ** 2) - 9) * self.G

    def helm(self, steel, wear=None):
        """Two folded planes with a keel between them."""
        o, turn, G, local = self.o, self.turn, self.G, self.local

        FACETS = [((.52, .82, .22), (0, 12.9, 2.0)), ((.50, .50, .71), (0, 9.4, 13.0)), ((.66, -.02, .75), (0, -2, 17.4)),
                  ((.985, .02, .17), (10.7, 0, 3.0)), ((.48, -.55, .68), (0, -9.0, 13.2)), ((.58, -.81, .02), (0, -13.4, 3)), ((.97, .10, -.22), (10.7, 0, 1.0))]

        def bowl(q):
            """Folded steel: two planes meet over the nose and two more over the crown."""
            p = np.stack([np.abs(q[:, 0]), q[:, 1], q[:, 2]], -1)
            d = egg(p, (0, -.6, .6), (11.9, 14.0, 17.2))
            for n, at in FACETS:
                n = norm(n)
                d = smax(d, p @ n - float(arr(*at) @ n), .45)
            return d

        def brow(q):
            return .3 + .50 * np.abs(q[:, 0])

        def cheek(q):
            """The front edge of the cheek plate: from the temple down to a point beside the chin."""
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            inner = profile(z, [(-17, 4.2), (-14.5, 4.1), (-10.5, 5.0), (-5, 6.7), (-1, 8.0), (4, 9.4), (6, 9.8)])
            return np.where(y > -2, (inner - x) * .85, -5)

        def foot(q):
            """Its lower edge, cut on a slant so that it ends in the point."""
            return -11.5 - .62 * np.maximum(q[:, 1] + 1.0, 0) * 1.0 - q[:, 2]

        def cheeks(q, d):
            z = q[:, 2]
            # It leans away from the jaw, the way a blade does.
            return d + .35 - .030 * np.maximum(0, -z - 4) ** 1.6, np.maximum(np.maximum(np.maximum(cheek(q), z - 6), foot(q) * .85), -4.5 - q[:, 1])

        def dome(P):
            q = local(P)
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            d = bowl(q)
            top = plate(d, np.where(y > -1, brow(q) - z, np.maximum(brow(q) - z, -3 - z)) * .87, .55, .95, .3)
            c, e = cheeks(q, d)
            side = plate(c, e, 0, .95, .25)
            # Three flared lames guard the nape.
            nape = None
            for k in range(3):
                f = d - .05 * np.maximum(0, -1 - 4 * k - z) ** 2
                p = plate(f, np.maximum(np.maximum(y + .8 + .16 * (z + 6), z - (brow(q) + 1.6 if k == 0 else 1 - 4 * k)), -5.5 - 4 * k - .25 * np.maximum(0, 6 - x) - z), 1.35 - .1 * k, .85, .2)
                nape = p if nape is None else np.minimum(nape, p)
            return np.minimum(np.minimum(top, side), nape) * G
        self.cast(dome, o + arr(0, 0, 1), (17, 18, 20), .20, steel, 'Head', wear, name='helm')

        def brass(P):
            q = local(P)
            x, y, z = np.abs(q[:, 0]), q[:, 1], q[:, 2]
            d = bowl(q)
            # The keel runs from the nape over the crown and down the nose, and stands
            # up like a blade above the brow.
            wide = np.where(y > 0, profile(z, [(-7, .2), (-4, .95), (0, 1.75), (6, 2.0), (14, 1.3)]), 1.2)
            tall = np.where(y > 0, profile(z, [(-6, 1.0), (0, 1.7), (8, 2.5), (15, 3.4)]), profile(y, [(-12, 1.2), (0, 3.4)]))
            keel = np.maximum(smax(d - tall - .7 + (np.sqrt(x * x + .3) - .55) * 1.1 * (tall + .6) / (wide + .6), x - wide, .25), -d - .9)
            keel = np.maximum(keel, np.where(y > 0, -6.0 - z, 1 - z))
            line = np.maximum(border(d, (brow(q) - z) * .87, .75, 2.1, 2.1, .45), -y - 1)
            c, e = cheeks(q, d)
            edge = np.maximum(border(c, e, 0, 1.6, 1.0, .3), np.maximum(z - brow(q), -y - 1.5))
            # A round boss at the temple carries the feathers.
            t = np.stack([x, y, z], -1) - arr(11.2, 1.2, 3.6)
            rr = length(t[:, 1:])
            root = np.minimum(cmax(np.abs(t[:, 0]) - 1.5, rr - 3.1, .5), np.maximum(rr - 1.6, np.abs(t[:, 0] - 1.6) + .45 * rr - 1.1))
            nape = None
            for k in range(3):
                f = d - .05 * np.maximum(0, -1 - 4 * k - z) ** 2
                low = -5.5 - 4 * k - .25 * np.maximum(0, 6 - x) - z
                p = np.maximum(rim(f, low, 1.35 - .1 * k, .48), y + .8 + .16 * (z + 6))
                if k == 0:  # A band down its front edge, where it lies over the cheek.
                    side_ = np.maximum(border(d - .05 * np.maximum(0, -5 - z) ** 1.6 * .5, y + .8 + .16 * (z + 6), 1.35, 1.5, 1.2, .3), np.maximum(z - brow(q) - 1.4, -13 - z))
                    nape = side_
                nape = p if nape is None else np.minimum(nape, p)
            return np.minimum(np.minimum(np.minimum(keel, line), edge), np.minimum(root, nape)) * G
        self.cast(brass, o + arr(0, 0, 2), (17, 19, 21), .18, self.trim, 'Head', name='helm trim')

        self.wings('wing', ((24.0, 10, 3.5, 0), (19.0, 29, 3.1, .9), (13.5, 50, 2.6, 1.8)))
        self.visage(bowl, lambda q: (q[:, 1] > 2.5) & (q[:, 2] < 2.2 + .45 * np.abs(q[:, 0])), snug=True)

    def wings(self, name, feathers, at=(12.0, .8, 2.6)):
        """Feathers of metal rise from either temple and open toward whoever stands in front. Each has
        its length, its angle from upright, half its width and how far back it starts."""
        turn, G, local = self.turn, self.G, self.local
        for side in (NEAR, FAR):
            for k, (long, lean, wide, back) in enumerate(feathers):
                a = np.deg2rad(lean)
                way = norm(arr(side * (.16 + .62 * np.sin(a)), -.55 * np.sin(a) - .10, np.cos(a)))
                face_ = arr(side * .62, .78, .06)
                face_ = norm(face_ - way * float(face_ @ way))
                M = np.column_stack([np.cross(way, face_), way, face_]).astype(R)
                root = arr(side * (at[0] + .3 * k), at[1] - back * 1.1, at[2] - .5 * k)
                shape = [(-wide * .40, 0), (wide * .40, 0), (wide * .92, long * .24), (wide * .95, long * .52), (wide * .55, long * .80), (0, long),
                         (-wide * .62, long * .74), (-wide * .95, long * .46), (-wide * .85, long * .20)]

                def feather(P, M=M, root=root, shape=shape, long=long, wide=wide):
                    q = (local(P) - root) @ M
                    u = np.clip(q[:, 1] / long, 0, 1)
                    v = np.abs(q[:, 0])
                    bow = q[:, 2] + 1.6 * u * u + .02 * v * v
                    quill = length(np.stack([q[:, 0], bow - .35], -1)) - .62 * (1 - .75 * u)
                    e = outline(q[:, :2], shape)
                    barbs = .17 * np.abs(np.sin((q[:, 1] - 1.5 * v) * 1.55)) * ramp(.4, 1.2, v) * ramp(0, -.7, e)
                    blade = cmax(e, np.abs(bow) + .10 * v - .72 + barbs, .15)
                    return np.maximum(smin(blade, quill, .3), e - .1) * G
                self.cast(feather, self.o + turn @ (root + way * long * .5) * G, np.abs(turn @ way) * long * .60 + 5, .20, self.trim, 'Head', name=f'{name}{side}{k}')
