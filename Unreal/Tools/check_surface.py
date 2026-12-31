"""Check the heroes' fitting surfaces without exporting a second hero."""
from pathlib import Path
import sys


def require(ok, message):
    if not ok:
        raise ValueError(message)


def calf_profile(points, knee, ankle, side, tag):
    """An upright shin and a bowed shin can have identical front views.
    Measure both edges against the chord from knee hollow to Achilles."""
    import numpy as np
    from company.forge import norm

    bone = ankle - knee
    forward = norm(np.cross([1., 0., 0.], bone))
    lateral = norm(np.cross(bone, forward)) * side
    delta = points[side * points[:, 0] > 0.] - knee
    t = delta @ bone / (bone @ bone)
    front, out = delta @ forward, delta @ lateral
    stations = np.arange(1, 34) / 40.
    bands = []
    for level in stations:
        near = abs(t - level) < .013
        inner, outer = near & (out < -1.5), near & (out > 1.5)
        require(inner.any() and outer.any(), f'Missing {tag} calf at {level:g}')
        bands.append((front[near].min(), front[near].max(), front[inner].min(), front[outer].min()))
    back, shin, inside, outside = np.array(bands).T
    depth = shin - back

    def bow(edge):
        return (np.linspace(edge[0], edge[-1], len(edge)) - edge) / depth[0]

    swell = bow(back)
    peak = np.argmax(swell)
    require(.245 < swell[peak] < .35 and .28 < stations[peak] < .46,
            f'{tag} calf has lost its profile behind the shin')
    require(.055 < max(bow(shin)) < .14 and .52 < depth[-1] / depth[peak] < .65,
            f'{tag} leg does not taper into the ankle')
    require(np.argmin(inside) > np.argmin(outside),
            f'{tag} calf needs a lower curve on the inside of the leg')


def extension(hip, upper, side, tag, skin, cloth, bones, table, faces):
    """Compare the actual edges of both surfaces in a long stride."""
    import numpy as np
    from company import road

    # The trailing thigh reaches 28 degrees behind the pelvis. Cutting
    # the mesh at fixed heights keeps a dense mesh and a sparse trouser
    # panel comparable at the turn just below the hem.
    swing = road.between(upper, np.array([.07 * side, -.47, -.88])) - np.eye(3)
    levels = np.arange(-23., -2., 1.)

    def curve(points, triangles, weights, name):
        active = (points[:, 2] > hip[2] - 48.) & (points[:, 2] < hip[2] + 21.)
        active &= (points[:, 0] * side > 3.) & (points[:, 0] * side < 26.)
        selected = triangles[active[triangles].all(1)]
        a, b, c = (np.cumsum(active) - 1)[selected].T
        thigh = weights[bones[0]] + weights[road.FOLD[side][0]]
        p = points[active] - hip
        p += thigh[active, None] * (p @ swing.T)
        edge = np.r_[a, b, c]
        other = np.r_[b, c, a]
        # Only one crossing of each shared edge contributes to the outline.
        low = p[edge, 2] < p[other, 2]
        y, z = p[edge[low], 1:].T
        dy, dz = (p[other[low], 1:] - p[edge[low], 1:]).T
        back = []
        for level in levels:
            here = (z <= level) & (z + dz > level)
            require(here.any(), f'Missing {tag} {name} contour below the hem')
            back.append(-(y[here] + dy[here] * (level - z[here]) / dz[here]).min())
        back = np.array(back)
        tilt = np.degrees(np.arctan((back[3:] - back[:-3]) / 3.))
        turn = np.max(abs(tilt[3:] - tilt[:-3]))
        require(turn < 46., f'{tag} {name} changes direction by {turn:.1f} degrees in extension')
        return back

    body = curve(skin.points, skin.faces, skin.weights, 'thigh')
    panel = curve(cloth, faces, table, 'trousers')
    # A panel can follow the thigh at both ends yet pinch in between.
    # Check both the short crease and the wider hollow on the back edge.
    for span, limit in ((6, .55), (12, 1.25)):
        half = span // 2
        hollow = np.max(.5 * (panel[:-span] + panel[span:]) - panel[half:-half])
        require(hollow < limit, f'{tag} trousers pinch inward by {hollow:.2f} cm over {span} cm in extension')
    gap = np.max(abs(panel[:-3] - body[:-3]))
    require(gap < 2.7, f'{tag} trousers depart from the extended thigh by {gap:.1f} cm')


def legs(body, skin):
    """Measure one leg at a time. Changing the stance must not pass a width check."""
    import numpy as np
    from company import road
    from company.forge import norm

    guard, rest = skin.guard, skin.points
    a, b, c = skin.faces.T
    start, end = np.r_[a, b, c], np.r_[b, c, a]
    # Paces.Measure uses one pair of segment lengths for both legs.
    # The two thighs have different lengths in the fighting stance.
    walk_thigh, walk_calf = np.mean([
        [np.linalg.norm(body.s.at[u] - body.s.at[v]) for u, v in zip(leg, leg[1:])]
        for leg in road.LEG.values()
    ], axis=0)
    for side, tag in road.SIDE.items():
        bones = road.LEG[side]
        hip, knee, ankle = (body.s.to[key] for key in bones)

        def width(points, top, bottom, station):
            down = bottom - top
            axis = norm(np.cross(np.cross(down, [1., 0., 0.]), down))
            t = (points - top) @ down / (down @ down)
            section = (points[:, 0] * side > 0.) & (abs(t - station) < .012)
            require(section.any(), f'Missing {tag} leg at {station}')
            return np.ptp(points[section] @ axis)

        thigh = width(guard, hip, knee, .5)
        joint = width(guard, hip, knee, 1.)
        calf = width(guard, knee, ankle, .25)
        shin = width(guard, knee, ankle, .75)
        require(20.5 < thigh < 22.5 and 13.5 < joint < 15., f'{tag} leg tapers too soon or too late')
        require(1.14 < calf / joint < 1.26 and 6.5 < shin < 7.7, f'{tag} calf or ankle out of proportion')

        calf_profile(guard, knee, ankle, side, tag)

        # The foot and shin meet at the ankle. Two sets of landmarks
        # at the join used to make a round collar above the heel.
        x, _, z = guard.T
        levels = np.arange(-3., 10., .5)
        widths = []
        for level in levels:
            strip = x[(x * side > 0.) & (abs(z - ankle[2] - level) < .48)]
            require(len(strip) > 2, f'Missing {tag} ankle section at {level:g} cm')
            widths.append(np.ptp(strip))
        ratio = max(widths[:12]) / min(widths[14:])
        require(1.12 < ratio < 1.36, f'{tag} ankle is {ratio:.2f} times the narrowest part of the shin')

        # Flex about the actual hinge in the bind pose. The inside must
        # still have some room at the deepest part of a step up.
        hip, knee, ankle = (body.s.at[key] for key in bones)
        upper, lower = norm(knee - hip), norm(ankle - knee)
        # Both exports share the bind pose. Sample the back of the
        # thigh below the tunic, away from the side and inside seams.
        behind = norm(np.cross(upper, [1., 0., 0.]))
        across = np.cross(behind, upper)
        length = np.linalg.norm(knee - hip)
        trousers = np.asarray(body.names) == 'trousers' + tag
        cloth = body.points[trousers]
        # The exposed surface and the panels use different meshes. Check
        # the trouser leg in bind space as well as the open fitting pose.
        wrapped = width(cloth, knee, ankle, .25)
        require(.1 < wrapped - calf < 1.7, f'{tag} trouser width differs from the calf by {wrapped - calf:.2f} cm')
        thigh_fold, calf_fold = road.FOLD[side]
        thigh_weight = skin.weights[bones[0]] + skin.weights[thigh_fold]
        calf_weight = skin.weights[bones[1]] + skin.weights[calf_fold]
        # Include points carried by the pelvis across the same thigh.
        # A threshold on the thigh alone cuts the back off during a stride.
        flank = rest[(thigh_weight + skin.weights['Pelvis'] > .52) &
                     (guard[:, 0] * side > 0.) & (abs(guard[:, 0]) < 31.)]

        def depth(points, station):
            delta = points - hip
            section = (abs(delta @ across) < 8.) & (abs(delta @ upper / length - station) < .04)
            require(section.any(), f'Missing {tag} thigh section at {station}')
            return (delta[section] @ behind).max()

        for station in (.3, .4, .5):
            ease = depth(cloth, station) - depth(flank, station)
            require(-1.8 < ease < 3.2, f'{tag} trousers depart from the thigh by {ease:.1f} cm at {station}')

        # Both straight views can pass while the outside corner sticks
        # out below the hem. Measure that diagonal on the same thigh.
        diagonal = norm(behind + side * across)

        def corner(points, station):
            delta = points - hip
            here = abs(delta @ upper / length - station) < .03
            require(here.any(), f'No {tag} hip at {station}')
            return (delta[here] @ diagonal).max()

        for station in (.16, .2, .25):
            slack = corner(cloth, station) - corner(flank, station)
            require(-1.5 < slack < 2.8, f'{tag} diagonal trouser fold differs by {slack:.1f} cm')

        # At the hem it is the pelvis that turns, not the thigh.
        # Check the upper edge as well as the lower fold. A hollow
        # here makes a sharp corner even on a well fitted thigh.
        quarter = norm(np.array([1.2 * side, -1., 0.]))

        def hem(points, level):
            band = abs(points[:, 2] - level) < 1.
            require(band.any(), f'Missing {tag} hip at height {level}')
            return (points[band] @ quarter).max()

        for height in (110., 112., 114.):
            gap = hem(cloth, height) - hem(flank, height)
            require(abs(gap) < 2.5, f'{tag} trouser edge departs by {gap:.1f} cm below the hem')

        # The cuff rises behind the leg. Check the last exposed band,
        # before the trousers narrow to fit down inside the boot.
        rear = norm(np.cross(lower, [1., 0., 0.]))
        shank = rest[calf_weight > .45]

        def calf_edge(points, below):
            delta = points - knee
            band = abs(delta @ lower - below) < 1.
            require(band.any(), f'Missing {tag} calf at {below:g} cm')
            return (delta[band] @ rear).max()

        for below in (7., 11., 14., 16.):
            margin = calf_edge(cloth, below) - calf_edge(shank, below)
            require(-.25 < margin < 1.45, f'{tag} trouser calf differs by {margin:.1f} cm at {below:g} cm')

        axis = norm(np.cross(upper, lower))
        angle = np.arccos(np.clip(upper @ lower, -1., 1.))

        def raised(points, moved, follows, shin, name):
            # In a high step the shin pivots at the solved joint. The
            # unscaled thigh ends slightly ahead of it or behind it.
            p = moved + np.outer((1. - follows) * (length - walk_thigh), upper)
            along = p @ shin / walk_calf
            depth = p @ norm((upper @ shin) * shin - upper) / walk_calf
            shaft = (follows >= .5) & (np.linalg.norm(points - knee, axis=1) < 38.)
            front, back = [], []
            for station in (.2, .3, .4, .5, .6):
                strip = depth[shaft & (abs(along - station) < .015)]
                require(strip.size > 0, f'{name} has no calf at {station:g}')
                front.append(strip.min())
                back.append(strip.max())
            # Look for a shallow, continuous bow in the back and a long
            # straight edge in front. Both can fail on an intact mesh.
            bow = back[2] - .5 * (back[0] + back[-1])
            bend = np.max(abs(front - np.linspace(front[0], front[-1], len(front))))
            require(.009 < bow < .035, f'{name} calf bows out by {bow:.1%} of shin length')
            require(bend < .011, f'{name} has a kink in the shin of {bend:.1%}')

        # Reproduce Footfalls on both surfaces. A long, rounded cutout
        # behind a raised knee can pass an edge-length check by itself.
        def flex(points, reference, begin, end, follows, support, material):
            near = np.linalg.norm(points - knee, axis=1) < 22.
            use = near[begin] & near[end] & (begin < end)
            i, j = begin[use], end[use]
            lengths = np.linalg.norm(reference[i] - reference[j], axis=1)
            for bend in (10., 30., 45., 57., 75., 82., 92., 95.):
                turn = road.spin(axis * (np.radians(bend) - angle))
                shin = turn @ lower
                back, down = norm(shin - upper), norm(shin + upper)
                offset = 6.5 * road.ramp(.02, .92, 1. - upper @ shin)
                p = points - knee
                moved = p + follows[:, None] * (p @ (turn - np.eye(3)).T)
                moved += np.outer(support * offset, back)
                ratio = np.linalg.norm(moved[i] - moved[j], axis=1) / lengths
                name = f'{tag} {material} at {bend:g} degrees'
                require(ratio.min() > .4 and ratio.max() < 2., name + ' folds too sharply')
                band = near & (abs(moved @ down) < 1.)
                require(band.any(), name + ' has no knee section')
                depth = (moved[band] @ back).max()
                if bend in (75., 92.):
                    raised(points, moved, follows, shin, name)
                if bend >= 75.:
                    require(9. < depth < 13., name + ' has lost the fold behind the knee')
                elif bend == 10.:
                    require(5. < depth < 8.5, name + ' has changed the straight leg')

        flex(rest, guard, start, end, calf_weight, skin.weights[thigh_fold] + skin.weights[calf_fold], 'skin')
        indices = np.flatnonzero(trousers)
        faces = np.asarray(body.faces)
        faces = np.searchsorted(indices, faces[trousers[faces].all(axis=1)])
        u, v, w = faces.T
        table = dict(zip(body.bones, body.table[trousers].T))
        follows = table[bones[1]] + table[calf_fold]
        straight = cloth + follows[:, None] * ((cloth - knee) @ (road.between(lower, upper) - np.eye(3)).T)
        flex(cloth, straight, np.r_[u, v, w], np.r_[v, w, u], follows, table[thigh_fold] + table[calf_fold], 'cloth')
        extension(hip, upper, side, tag, skin, cloth, bones, table, faces)


def profile(hero, skin):
    """Check depth separately from the front view, with the arms out of the way."""
    import numpy as np

    def section(points, level):
        strip = points[(abs(points[:, 2] - level) < .9) & (abs(points[:, 0]) < 15.)]
        require(len(strip) >= 6, f'No torso section at {level}')
        return strip[:, 1].min(), strip[:, 1].max()

    # Compare the seat, small of the back, lower ribs and chest in the
    # same open pose. A narrower stance must not disguise a flat profile.
    # The high hip should already have gained about half of the width
    # between the narrow waist and the widest part of the seat.
    x, y, z = skin.guard.T

    def width(height):
        strip = x[(abs(z - height) < .45) & (abs(x) < 29.)]
        require(len(strip) > 8, f'Missing flank at height {height}')
        return np.ptp(strip)

    narrow, high, broad = (width(h) for h in (148., 133., 111.))
    require(51. < broad < 55. and .45 < narrow / broad < .5,
            f'Waist and hip widths are {narrow:.1f} and {broad:.1f} cm')
    require(broad > high > narrow and .45 < (high - narrow) / (broad - narrow) < .65,
            'Waist widens too early or too late on the way to the hip')
    # At a fifth of the hip width below the peak, each thigh should still
    # carry the curve. A combined outline lets one leg hide the other.
    for side in (-1, 1):
        leg = skin.guard[side * x > 0.]
        peak = section(leg, 118.)[0]
        drop = section(leg, 118. - .2 * broad)[0] - peak
        require(.032 < drop / broad < .052,
                f'Hip profile retreats by {drop / broad:.1%} of its width above the thigh on side {side}')
    # At a rear three-quarter angle the flank can make a corner even
    # if the front and side measurements agree. Compare adjacent slopes.
    outward = .5 * abs(x) - np.sqrt(.75) * y
    edge = []
    for level in range(130, 141, 2):
        band = outward[(abs(z - level) < .35) & (abs(x) < 23.)]
        require(band.size, f'Missing hip section at {level} cm')
        edge.append(band.max())
    slope = np.degrees(np.arctan(np.diff(edge) / 2.))
    require(np.max(abs(np.diff(slope))) < 16., 'Abrupt change from the waist to the upper hip')
    # Keep the chest high and the small of the back below the ribs.
    # Measure in the fitting pose so camera and idle lean have no effect.
    trunk = skin.guard[(abs(x) < 15.) & (z > 151.) & (z < 182.)]
    peak = trunk[np.argmax(trunk[:, 1]), 2]
    require(164. < peak < 169., f'Chest peaks at {peak:.1f} cm')
    seat, front = section(skin.guard, 118.)
    back, waist = section(skin.guard, 143.)
    _, chest = section(skin.guard, 164.)
    require(32. < front - seat < 38. and 8. < back - seat < 13., 'Hip lost its depth above the thigh')
    require(22. < waist - back < 26. and -10. < back < -5.,
            f'Waist profile spans {back:.1f} to {waist:.1f} cm')
    require(9. < chest - waist < 14., 'Chest and lower ribs lost their contour')
    shirt = hero.guard[np.asarray(hero.names) == 'shirt']
    for level in (130., 164.):
        behind, ahead = section(skin.guard, level)
        inner, outer = section(shirt, level)
        require(inner < behind and outer > ahead, f'Shirt misses the profile at {level}')

    # Leave room for the waist to turn under the belt and the side of
    # the riding coat. Measure the rear quarters, where the layers cross.
    x, y, z = shirt.T
    for level, side, low, high in ((142., 6., 15., 16.), (128., 10., 20., 22.)):
        back = (abs(z - level) < 2.) & (y < -4.) & (abs(x) > side)
        require(back.any() and low < np.hypot(x[back], y[back]).max() < high,
                f'Shirt fails to sit under the belt or coat at {level}')
    # The travel coat is shorter than the armored panels. A loose lining
    # peeks out at the back and can break through the side below the belt.
    sides = abs(x[abs(z - 137.) < 1.])
    require(sides.size and 11. < sides.max() < 12.8,
            'Shirt misses the waist under the travel belt')
    require(119. < z.min() < 122.,
            'Shirt lining misses the hem of the travel coat')


def darts(hero, skin):
    """Measure the same rings on the fitting and the shirt, from above
    the belt tuck to just below the armholes."""
    import numpy as np
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    shirt = np.asarray(hero.names) == 'shirt'
    faces = np.asarray(hero.faces)
    cloth = BVHTree.FromPolygons(hero.guard, faces[shirt[faces[:, 0]]], all_triangles=True)
    body = BVHTree.FromPolygons(skin.guard, skin.faces, all_triangles=True)
    for i, j in body.overlap(body):
        if i < j:
            require(not set(skin.faces[i]).isdisjoint(skin.faces[j]),
                    f'Skin crosses itself in open guard at triangles {i} and {j}')

    # Cast outwards from the ribs to miss the arms. Measure the outer
    # face of the shirt coming back, clear of any turned-under edges.
    angles = np.deg2rad(np.arange(0, 360, 2))
    directions = [Vector((np.sin(a), np.cos(a), 0.)) for a in angles]
    for z in np.arange(151., 163., .25):
        centre = Vector((0., 5., z))
        gaps = []
        for out in directions:
            inner = body.ray_cast(centre, out, 40.)[3]
            outer = cloth.ray_cast(centre + 40. * out, -out, 40.)[3]
            require(inner is not None and outer is not None, f'Incomplete shirt or fitting at {z} cm')
            gaps.append(40. - outer - inner)
        require(min(gaps) > .02, f'Shirt clearance at {z} cm is only {min(gaps):.3f} cm')
        if z == 154.:
            sides = gaps[len(gaps) // 4::len(gaps) // 2]
            require(all(.6 < gap < 2. for gap in sides), f'Shirt ease over the lower ribs is {sides} cm')


def sleeves(hero):
    """Sample the actual exposed arm below each sleeve. At rest and
    mid-stride it should widen gently without a lump at the elbow."""
    import numpy as np
    from company import road
    from company.forge import norm

    s = hero.s
    for side, tag in road.SIDE.items():
        upper, fore, _ = road.ARM[side]
        sleeve = hero.guard[np.asarray(hero.names) == 'sleeve' + tag]
        edge = sleeve[abs(sleeve[:, 2] - 175.) < 1., 0] * side
        require(edge.size and 23. < edge.max() < 29., f'{tag} sleeve misses the shoulder cap')
        skin = np.asarray(hero.names) == 'hand' + tag
        arm = norm(s.to[fore] - s.to[upper])
        down = norm(s.to[road.TWIST[side]] - s.to[fore])
        hinge = norm(np.cross(down, arm))
        upper_weight = sum(hero.table[skin, hero.bones.index(k)] for k in (upper, road.BICEP[side]))
        v = hero.points[skin] - s.at[fore]
        # The grip rolls the wrist beyond the sections sampled here.
        w = upper_weight[:, None]
        for angle in (15., 35.):
            turn = road.between(arm, road.spin(hinge * np.radians(angle)) @ down) @ s.turn[upper]
            posed = w * (v @ turn.T) + (1. - w) * (v @ s.turn[fore].T)
            along = posed @ down
            radius = np.linalg.norm(posed - np.outer(along, down), axis=1)
            # A narrow dent at the hinge can hide in a normal median
            # radius. Compare the inner outline on both sides of the fold.
            inside = posed @ np.cross(hinge, down)
            above, crease, below = (inside[abs(along - at) < .45].max() for at in (-1.5, -.5, .5))
            require(min(above, below) - crease < .15, f'{tag} elbow pinches at {angle} degrees of bend')
            widths = []
            for at in np.arange(.5, 10., 1.):
                ring = radius[abs(along - at) < .45]
                require(len(ring) >= 12, f'{tag} forearm missing at {at} cm')
                low, middle, high = np.percentile(ring, [2, 50, 98])
                require(high - low < 1.06, f'{tag} forearm bulges at {at} cm with {angle} degrees of bend')
                widths.append(middle)
            require(.19 < max(widths) - widths[0] < .82, f'{tag} arm lost the turn below the elbow')

        # An almost straight arm with a rolled wrist is the worst case
        # for the supporting elbow. Check the winding through the crease.
        faces = np.asarray(hero.faces)
        tri = (np.cumsum(skin) - 1)[faces[skin[faces].all(1)]][:, ::-1]
        tri = tri[np.linalg.norm(v, axis=1)[tri].max(1) < 10.]
        require(len(tri) > 0, f'{tag} elbow has no surface')
        turn = road.between(arm, road.spin(hinge * np.radians(10.)) @ down) @ s.turn[upper]
        for roll in (-20., 0., 20.):
            twist = road.spin(down * np.radians(roll)) @ s.turn[fore]

            def move(points):
                return w * (points @ turn.T) + (1. - w) * (points @ twist.T)

            a, b, c = move(v)[tri.T]
            shading = road.unit(move(hero.shade[skin]))[tri].mean(1)
            require(np.all((np.cross(b - a, c - a) * shading).sum(1) > 0.),
                    f'{tag} elbow turns inside out near extension at {roll} degrees of roll')


def closed(v, faces):
    import numpy as np

    # Every directed edge must have exactly one opposite. A separate closed
    # cap or floating toe also changes the Euler characteristic.
    a, b, c = faces.T.astype(np.int64)
    start, end = np.r_[a, b, c], np.r_[b, c, a]
    edges = np.unique(start * len(v) + end)
    require(len(edges) == len(start) and np.array_equal(edges, np.sort(end * len(v) + start)),
            'Open seam, coincident face or inconsistent winding')
    require(len(v) - len(edges) // 2 + len(faces) == 2, 'Unexpected island or hole in the skin')


def check_rowan():
    """Check the same surface, dressed mesh and wrist frames used by the exporter."""
    import numpy as np
    import rowan
    from company import road
    from company.physique.rowan_form import roll_bones, roll_joints
    from company.physique.rowan_skin import neckline
    from figure import Sculpt

    # The fitted collar replaces the old neck. Exercise the export path
    # with no neck vertices until the shirt has been fitted.
    mesh = Sculpt('Rowan')
    bones = rowan.skeleton()
    hero = road.wear(mesh, bones, rowan.FIGURE)
    skin = hero.form
    before = len(mesh.vertices)
    collar = neckline(mesh, skin)
    require(len(mesh.vertices) > before, 'No fitted neck above the collar')
    for i in range(before, len(mesh.vertices)):
        require(abs(1. - sum(collar(i).values())) < .02, 'Lost Rowan neck weight')
    closed(skin.points, skin.faces)
    for rows in (skin.rest, skin.normals, skin.dye):
        require(rows.shape == skin.points.shape and np.isfinite(rows).all(), 'Incomplete Rowan skin')
    require(np.allclose(np.linalg.norm(skin.normals, axis=1), 1.), 'Degenerate Rowan skin normal')
    require(np.min(skin.dye) >= 0. and np.max(skin.dye) <= 1., 'Out of range Rowan paint')
    for label, table in [('skin', np.column_stack(list(skin.weights.values()))), ('outfit', hero.table)]:
        require(np.min(table) >= 0. and np.allclose(table.sum(axis=1), 1.), f'Lost Rowan {label} weight')
    joints = hero.joints([*bones, *roll_joints(hero.s)])
    keys = {k for k, *_ in joints}
    require(len(keys) == len(joints) and set(hero.bones) <= keys, 'Missing or duplicate Rowan joint')
    for side, (_, elbow, _) in road.ARM.items():
        wrist = road.TWIST[side]
        rolls = roll_bones(side)
        require(len(rolls) == 7, 'ArmHarness expects seven intermediate forearm joints')
        for key in rolls:
            require(hero.table[:, hero.bones.index(key)].max() > .5, f'Unused {key} on dressed Rowan')
        # Each joint must carry the same line into both the guard and the
        # open cast. A turn around the grip instead bows the exposed arm.
        for frame in (hero.s, skin.open.s):
            shaft = frame.at[wrist] - frame.at[elbow]
            axis = frame.to[wrist] - frame.to[elbow]
            # The offset grip turns in the guard. Its wrist can be closer
            # to the elbow than in the bind pose. Test direction at the
            # posed span, and each roll joint's actual position separately.
            require(min(np.linalg.norm(shaft), np.linalg.norm(axis)) > 1., f'Collapsed {wrist}')
            shaft = shaft * (np.linalg.norm(axis) / np.linalg.norm(shaft))
            for i, key in enumerate((elbow, *rolls, wrist)):
                along = frame.to[elbow] + axis * i / (len(rolls) + 1)
                require(np.linalg.norm(frame.to[key] - along) < .001, f'{key} misplaced along Rowan forearm')
                require(np.linalg.norm(frame.turn[key] @ shaft - axis) < .001, f'{key} bends Rowan forearm')
    print(f"Rowan's skin is closed over {len(skin.faces)} triangles. Both forearms share their wrist axes.")


def check(hero, skin):
    import numpy as np
    from company import road
    from company.physique import surface

    body = surface.undress(hero)
    s = body.s
    form = surface.Traveler(None, s)
    sleeves(hero)
    darts(hero, skin)
    legs(body, skin)
    profile(hero, skin)
    v, faces = skin.cast, skin.faces
    for rows in (skin.guard, skin.points, skin.normals, skin.dye):
        require(rows.shape == v.shape and np.isfinite(rows).all(), 'Incomplete skin data')
    require(np.allclose(np.linalg.norm(skin.normals, axis=1), 1.), 'Degenerate skin normal')
    require(np.min(skin.dye) >= 0. and np.max(skin.dye) <= 1., 'Out of range paint')
    weights = np.column_stack(list(skin.weights.values()))
    require(np.min(weights) >= 0. and np.allclose(weights.sum(axis=1), 1.), 'Lost skin weight')
    require(np.all((weights > .001).sum(axis=1) <= 6), 'Too many bones influence one point')

    closed(v, faces)

    # Sample the actual cast, after surface relaxation, in the moving frame
    # of the rib cage. Looking only at the analytic sculpt misses lost relief.
    x, y, z = form.spine(v).T

    def sample(width, height):
        distance = (x - width) ** 2 + (z - height) ** 2
        near = np.flatnonzero((distance < .55 ** 2) & (y > 4))
        require(len(near) >= 3, f'No skin at {width}, {height}')
        ids = near[np.argsort(distance[near])[:3]]
        return (skin.guard[ids] @ s.chest.frame[:, 1]).mean()

    # Measure in the open fitting pose along the rib cage. A fixed world
    # height would break when the rig leans forward. Compare the centre of
    # the narrow band with the recess in units of the waist's own width.
    across, _, height = (skin.guard @ s.chest.frame).T
    trunk = (abs(x) < 19.) & (abs(y) < 19.)
    levels = np.arange(112., 130.1, .25)
    widths, heights = [], []
    for level in levels:
        band = trunk & (abs(z - level) < .30)
        require(np.any(band), 'Missing section of the waist')
        widths.append(np.ptp(across[band]))
        heights.append(np.median(height[band]))
    width = min(widths)
    waist = np.mean(np.asarray(heights)[np.asarray(widths) < width * 1.012])
    centre = (abs(x) < .5) & (abs(z - form.NAVEL) < .5) & (y > 4.)
    require(centre.any(), 'No point at the navel')
    drop = (waist - np.median(height[centre])) / width
    require(.22 < drop < .41, f'Navel is {drop:.2f} waist widths below the narrowest section')

    # Read the relief relative to the local slope of the abdomen. A dark
    # patch of paint on the coarse torso must not substitute for a fold.
    h = z - form.NAVEL
    close = (y > 4.) & (abs(x) < 3.4) & (abs(h) < 3.4)
    middle = close & (x * x + h * h < .25)
    count = np.count_nonzero(middle)
    require(count >= 100, f'Only {count} points describe the navel')
    sides = close & (abs(x) > 1.88) & (abs(x) < 2.4) & (abs(h) < 1.75)
    require(sides.any(), 'Missing skin alongside the navel')
    depth = skin.guard @ s.chest.frame[:, 1]
    # The two strips either side of the recess describe the plane and
    # its gentle vertical curvature, even if the waist changes shape.
    plane = np.column_stack((x, h, h ** 2, np.ones_like(h)))
    fit = np.linalg.lstsq(plane[sides], depth[sides], rcond=None)[0]

    def relief(u, v):
        level = np.array([u, v, v ** 2, 1.]) @ fit
        return level - sample(u, form.NAVEL + v)

    hollow = max(relief(-.04, t) for t in (.18, .28, .38, .48))
    require(.30 < hollow < .75, f'Navel depth {hollow:.2f} cm is outside the fitted range')
    require(hollow - relief(0., 1.14) > .20 and hollow - relief(0., 0.) > .016,
            'The upper fold has flattened into the recess')
    require(hollow - relief(-.23, -.21) > .12 and hollow - relief(0., -.8) > .18,
            'The inner fold and lower wall should rise out of the navel')

    # Leave the strongest shadow to the lights. Compare the unlit paint
    # with the adjacent skin in linear space so a palette change is safe.
    luminance = skin.dye @ np.array([.2126, .7152, .0722])
    pigment = luminance[middle].min() / np.median(luminance[sides])
    require(.42 < pigment < .86, f'Navel paint has {pigment:.0%} of the surrounding luminance')

    local = faces[close[faces].all(axis=1)]

    def areas(points, triangles):
        a, b, c = points[triangles.T]
        return np.cross(b - a, c - a)

    require(np.all(areas(skin.guard, local) @ s.chest.frame[:, 1] > 0.), 'The navel folds through the skin')
    # Watch the underarm as it closes over the ribs. A sliver can
    # lose its area in the bind pose even with a clean open guard.
    a, b, c = (skin.points[i] for i in faces.T)
    longest = np.maximum.reduce([np.sum(edge * edge, axis=1) for edge in (b - a, c - b, a - c)])
    require(np.all(np.linalg.norm(np.cross(b - a, c - a), axis=1) > .015 * longest),
            'Skin pinches into a thin triangle in the bind pose')
    # Unreal stores LocalXY and LocalZ in half precision. If they collapse
    # along an edge, the triplanar skin grain loses its projection there.
    grain = skin.points.copy()
    grain[:, 2] = surface.skin_height(grain[:, 2])
    texels = grain.astype(np.float16).astype(np.float32)
    require(np.all(np.linalg.norm(areas(texels, faces), axis=1) > 0.), 'Collapsed skin projection on the fitting surface')

    centre = sample(0., 132.75)
    for side, tag in road.SIDE.items():
        require(3. < sample(6.5 * side, 132.75) - centre < 7., f'{tag} chest lost its inner contour')
        local = body.hands[side].around(v)
        tone, end_weight = body.wrist_paint(body.hands[side], local)
        ring = (end_weight == 1.) & (np.linalg.norm(local[:, :2], axis=1) < 4.)
        require(ring.any() and np.allclose(tone[ring], skin.dye[ring]), f'{tag} wrist paint changes at the hand')

        # Rotate the bend plane from the rig's bind pose into this fitting
        # pose. Check the roll the live arm will apply just above the joint.
        upper, fore, grip = road.ARM[side]
        # Follow the outside of the deltoid, upper arm and elbow along
        # the humerus. The elbow should never be the widest of the three.
        shaft = s.to[fore] - s.to[upper]
        outside = road.norm(np.cross(shaft, np.cross([1., 0., 0.], shaft))) * side
        delta = skin.guard - s.to[upper]
        along = delta @ shaft / (shaft @ shaft)

        def reach(station):
            band = abs(along - station) < .014
            require(band.any(), f'Missing {tag} arm section at {station}')
            return (delta[band] @ outside).max()

        cap = max(reach(t) for t in (.045, .11, .18, .25))
        middle, low = reach(.47), reach(.75)
        require(8.3 < cap < 10.2 and 1.44 < cap / low < 1.74 and low < middle < cap, f'{tag} upper arm lost its taper')

        old = road.hinge(s.at[grip], s.at[fore], s.at[upper])
        new = road.hinge(s.to[road.TWIST[side]], s.to[fore], s.to[upper])
        roll = new.T @ s.turn[road.BICEP[side]] @ old
        angle = np.degrees(np.arctan2(roll[2, 1], roll[1, 1]))
        require(abs(angle - (53.5 if side > 0 else 29.)) < .1, f'{tag} elbow roll is {angle:.1f} degrees')

        foot = form.ground(side, v)
        boot = road.LEG[side][2]
        # Measure the sole at rest, clear of the different knee bends in guard.
        across, along, up = ((skin.guard - s.to[boot]) @ s.turn[boot]).T
        height = up + s.at[boot][2]
        same = skin.guard[:, 0] * side > 0.
        require(abs(height[same].min()) < .1, f'{tag} sole misses the floor')
        # The ball should slope down to the toe joints without a ledge.
        ball = height[same & (abs(across) < 7.) & (abs(along - 17.) < .4) & (height < 20.)]
        require(ball.size and 3.6 < ball.max() < 5., f'{tag} forefoot misses the toe joints')
        tips = []
        for at in (-2.82, -.72, .90, 2.26, 3.43):
            strip = (abs(foot[:, 0] - at) < .27) & (foot[:, 2] < 3.1)
            toe = foot[strip, 1]
            require(len(toe), f'{tag} toe missing at {at}')
            tips.append(toe.max())
            pad = height[strip][toe > tips[-1] - 1.2].min()
            require(abs(pad) < .12, f'{tag} toe at {at} sits {pad:.2f} cm off the floor')
        require(max(np.diff(tips)) < -.16, f'{tag} toes have merged or lost their lengths')
    print(f"Aspen's skin is closed over {len(faces)} triangles. Both elbows, wrists and feet fit.")


def run():
    import aspen
    import numpy as np
    from company import road
    from company.physique import surface

    hero = road.Body('Aspen', {k: p for k, p, *_ in aspen.skeleton()}, aspen.FIGURE)
    original = (hero.points.copy(), hero.table.copy(), hero.dye.copy())
    skin = surface.aspen(hero)
    for saved, now in zip(original, (hero.points, hero.table, hero.dye)):
        require(np.array_equal(saved, now), 'The fitting changed the dressed hero')
    check(hero, skin)


if __name__ == '__main__':
    if '--' not in sys.argv:
        import host
        sys.exit(host.blender(Path(__file__), *sys.argv[1:]))
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    if '--rowan' in sys.argv:
        check_rowan()
    else:
        run()
