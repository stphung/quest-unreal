"""Build both modular heads from the editable Meadow gallery and the installed UE bind poses."""

from pathlib import Path
import json
import sys
import bpy
import numpy as np
from mathutils import Matrix, Quaternion

gallery, folder = map(Path, sys.argv[sys.argv.index("--") + 1 :])
bodies = json.loads((folder / "mannequins.json").read_text())


def sculpt(hero):
    bpy.ops.wm.open_mainfile(filepath=str(gallery), load_ui=False, use_scripts=False)
    m = bpy.data.objects[hero].data

    def read(items, field, width=1, kind=np.float32):
        a = np.empty((len(items), width), kind)
        items.foreach_get(field, a.ravel())
        return a if width > 1 else a.ravel()

    m.calc_loop_triangles()
    return dict(
        p=read(m.vertices, "co", 3),
        f=read(m.loop_triangles, "vertices", 3, np.int32),
        tag=read(m.attributes["part_index"].data, "value", 1, np.int32),
        hair=read(m.attributes["hair_region"].data, "value", 1, np.int32),
        fin=read(m.attributes["finish_index"].data, "value", 1, np.int32),
        col=read(m.color_attributes.active_color.data, "color", 4),
    )


def rotate(p, degrees):
    return p @ np.array(Matrix.Rotation(np.deg2rad(degrees), 3, "X")).T


def smooth_ring(v, sigma, axis=0, mode="wrap"):
    # Periodic Gaussian across the sampled circumference.
    n = round(4 * sigma)
    offsets = range(-n, n + 1)
    weights = np.exp(-0.5 * (np.arange(-n, n + 1) / sigma) ** 2)
    return sum(np.roll(v, i, axis=axis) * w for i, w in zip(offsets, weights / weights.sum()))


def section(z, tilt=0.0):
    ids = np.array(list(map(int, body["points"])))
    p = np.array(list(body["points"].values()))
    p[:, 2] += tilt * p[:, 1]
    f = np.searchsorted(ids, body["faces"])
    w = np.zeros((len(p), len(names)))
    for j, line in enumerate(body["weights"].values()):
        for k, b in line.items():
            w[j, int(k)] = b
    ev = np.unique(np.sort(np.concatenate([f[:, [i, i - 1]] for i in range(f.shape[1])]), axis=1), axis=0)
    l, r = ev.T
    cut = (p[l, 2] > z) != (p[r, 2] > z)
    l, r = l[cut], r[cut]
    x = (z - p[l, 2]) / ((p[r, 2] - p[l, 2]))

    def lerp(a):
        return a[l] + x[:, None] * (a[r] - a[l])

    return lerp(p), lerp(w)


def S(a, b, x):
    x = np.clip((x - a) / (b - a), 0.0, 1.0)
    return x * x * (3.0 - 2.0 * x)


def G(x, a, b):
    return np.exp(-0.5 * ((x - a) / b) ** 2)


def cap(w, tol=0.003, n=8):
    w[w < tol] = 0.0
    j = np.flatnonzero((w > 0).sum(1) > n)
    if len(j):
        k = np.argpartition(-w[j], n, axis=1)[:, n:]
        w[j[:, None], k] = 0.0
    assert np.all(w.sum(1) > 0.01)
    return w / w.sum(1)[:, None]


COLZ = 156.0


def frame(v, weight=1.0, pitch=10.0, lift=1.4):
    h = Q[idx["head"], :3, 3]
    r = np.array(Matrix.Rotation(np.deg2rad(pitch), 3, "X"))
    p = (v - h) @ r.T + h + [0.0, -1.25, lift]
    return v + (p - v) * np.broadcast_to(weight, (len(v),))[:, None]


def remap_throat(v, w, rest, tag, main):
    sel = np.flatnonzero(tag)
    x, y, z = rest[sel].T
    srcy = (
        np.interp(
            z,
            [152.0, 154.0, 156.0, 157.0, 158.0, 159.0, 160.0, 162.0, 164.0],
            [-3.20, -3.25, -2.35, -2.0, -1.4, -1.15, -0.7, 0.1, 0.65],
        )
        if main
        else np.interp(
            z, [152.0, 154.0, 156.0, 157.0, 158.0, 159.0, 160.0], [-3.0, -2.38, -1.70, -1.5, -1.3, -1.05, -0.75]
        )
    )
    a = np.arctan2(x, y - srcy)
    rise = np.interp(z, [151.0, 155.0, 157.0, 160.0, 163.0], [0.0, 0.0, 0.72, 1.23, 1.44])
    angle = S(154.0, 160.0, z)
    height = z + rise + 0.44 * np.cos(a) * angle
    neck = np.column_stack(
        (
            (3.99 + 0.17 * S(156.0, 151.0, z)) * np.sin(a),
            -1.40 + 0.17 * (height - 156.0) + 4.04 * np.cos(a),
            height,
        )
    )
    t = S(160.7 if main else 159.4, 156.8, z)
    v[sel] = t[:, None] * neck + (1.0 - t[:, None]) * v[sel]
    t = S(160.0, 156.0, height)
    ww = np.zeros_like(w[sel])
    ww[:, idx["neck_01"]] = 0.32 + 0.45 * S(156.3, 153.0, height)
    ww[:, idx["head"]] = 0.15 * S(154.0, 157.0, height)
    ww[:, idx["neck_02"]] = 1.0 - ww.sum(1)
    w[sel] = w[sel] * (1.0 - t[:, None]) + t[:, None] * ww


def fitmain(r, w, tag):
    x, y, z = r.T
    long = tag == 14
    bang = tag == 15
    neck = tag == 6
    v = frame(r, 1.0 - np.where(long, S(164.0, 149.0, z), S(162.0, 149.0, z) * bang), 10.4, 1.46)
    # Keep the cut and the individual strands, let the ends fall along the back.
    heights, displacement = (
        [117.0, 121.0, 126.0, 132.0, 140.0, 146.0, 151.0, 155.0, 160.0, 164.0, 170.0],
        [13.0, 12.0, 10.3, 8.1, 5.8, 4.45, 3.8, 3.2, 1.8, 0.0, 0.0],
    )
    v[long, 1] += np.interp(z[long], heights, displacement)
    v[long, 2] -= S(157.0, 120.0, z[long]) * 2.2
    ww = w[long] * 0.0
    h = z[long]
    ww[:, idx["head"]] = 1.0 - S(164.0, 145.0, h)
    ww[:, idx["spine_04"]] = 0.86 * S(151.0, 130.0, h)
    ww[:, idx["spine_05"]] = 1.0 - ww.sum(1)
    # Carry shoulder-width locks over the moving clavicles while leaving the crown rigid.
    d = np.abs(x[long])
    side = S(2.2, 11.5, d)
    atbase = S(164.0, 151.0, h)
    offset = side * S(164.0, 153.1, h) * S(136.0, 149.0, h)
    v[long, 1] -= offset * 1.43 + 0.34 * G(h, 150.0, 4.1)
    influence = 0.52 * offset
    wa = np.zeros_like(ww)
    wa[:, idx["clavicle_l"]] = influence * (x[long] > 0.0)
    wa[:, idx["clavicle_r"]] = influence * (x[long] < 0.0)
    wa[:, idx["neck_01"]] = 0.35 * G(h, 155.0, 3.75) * (1.0 - influence)
    wa[:, idx["spine_04"]] = (1.0 - wa.sum(1)) * S(158.0, 143.0, h)
    wa[:, idx["spine_05"]] = 1.0 - wa.sum(1)
    a = atbase * (0.59 + 0.41 * side)
    w[long] = ww * (1.0 - a[:, None]) + wa * a[:, None]
    v[bang, 1] += 1.20 * S(162.0, 151.0, z[bang]) + 0.18 * G(z[bang], 153.0, 2.4)
    remap_throat(v, w, r, neck, True)
    return v


def gasket():
    v, w = section(COLZ)
    pivot = [0.0, -1.32, COLZ]
    d = v - pivot
    a = np.arctan2(d[:, 0], d[:, 1])
    N = 96
    ts = np.arange(N) * (2.0 * np.pi / N)
    blend = lambda r: np.interp(ts, a, r, period=2 * np.pi)
    p = np.array([blend(k) for k in w.T]).T
    p = smooth_ring(p, 1.0, axis=0, mode="wrap")
    radii = smooth_ring(blend(np.linalg.norm(d, axis=1)), 1.1, mode="wrap")
    # Recessed lip closes the cross-section at the mask line. No change to the body.
    curve = [
        (-0.17, -0.66, 0.044),
        (0.17, -0.35, 0.071),
        (0.28, -0.13, 0.081),
        (0.27, 0.055, 0.151),
        (0.204, 0.14, 0.31),
        (0.096, 0.20, 0.226),
        (-0.15, 0.23, 0.071),
        (-0.48, 0.20, 0.042),
        (-0.77, 0.16, 0.036),
        (-1.24, 0.064, 0.029),
        (-1.7, -0.18, 0.020),
        (-1.74, -0.53, 0.022),
    ]
    verts = []
    faces = []
    colors = []
    uv = []
    for i, (dr, h, col) in enumerate(curve):
        rad = radii + dr
        verts.extend(np.column_stack((np.sin(ts) * rad, np.cos(ts) * rad, np.full(N, h))) + pivot)
        colors.extend([[col * 0.88, col * 0.975, col * 1.08]] * N)
        for j in range(N):
            k = (j + 1) % N
            n = (i + 1) % len(curve)
            faces.append([i * N + j, i * N + k, n * N + k, n * N + j])
            uv.append(
                [
                    [j / N, i / len(curve)],
                    [(j + 1) / N, i / len(curve)],
                    [(j + 1) / N, (i + 1) / len(curve)],
                    [j / N, (i + 1) / len(curve)],
                ]
            )
    return (
        np.asarray(verts),
        np.asarray(faces),
        np.tile(p, (len(curve), 1)),
        np.asarray(colors),
        np.ones(len(faces), int),
        np.array(uv),
    )


def emit(name, v, f, w, color, finish, uv=None):
    assert f.shape[1] in [3, 4]
    assert np.allclose(w.sum(1), 1.0)
    assert np.isfinite(v).all()
    if uv is None:
        # Default model uses procedural colors. Provide conservative planar charts.
        n = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 1]])
        rect = np.argmax(abs(n), axis=1)
        uv = np.zeros((len(f), f.shape[1], 2))
        for rectid, (a, b) in enumerate([(1, 2), (0, 2), (0, 1)]):
            pick = rect == rectid
            U = v[f[pick]][:, :, [a, b]]
            uv[pick] = (U - [0.0, 160.0] if b == 2 else U) / 90.0 + 0.5
    wp = cap(w, 0.00075)
    print(
        name,
        len(v),
        "points",
        len(f) * (f.shape[1] - 2),
        "tris",
        np.count_nonzero(wp.sum(0)),
        "influences",
        v.min(0).round(2),
        v.max(0).round(2),
        flush=True,
    )
    return dict(p=v, f=f, w=wp.astype("f"), color=color, finish=finish, uv=uv)


def aspen(ref):

    p = ref["p"]
    part = ref["tag"]
    fin = ref["fin"]
    # Head, neck, mane, and the two strands running down the front.
    pick = np.isin(part, [5, 6, 14, 15]) & ((part != 6) | (p[:, 2] > 188.0))
    fs = ref["f"]
    fs = fs[pick[fs].all(1)]
    keep, inv = np.unique(fs, return_inverse=True)
    fs = inv.reshape(fs.shape)
    ct = ref["col"][keep, :3].astype(float)
    p = p[keep].astype(float)
    material = fin[keep]
    tag = part[keep]
    # Native hero is authored +X forward, in the older game scale.
    v = (p[:, [1, 0, 2]] - [0.0, 9.10, 201.83]) * 0.676 + Q[idx["head"], :3, 3]
    # Match the mannequin's neck base without stretching the face.
    a, y, h = v.T.copy()
    neck = tag == 6
    t = S(159.0, 152.0, h) * neck
    v[:, 0] *= 1.0 + 0.065 * t
    v[:, 1] += 0.68 * t
    # Keep the two front locks in front of the armoured sternum.
    v[:, 1] += S(165.0, 147.0, h) * (tag == 15) * 1.55
    # Groom follows the collar below the chin.
    w = np.zeros((len(v), len(names)))
    n = tag == 6
    long = tag == 14
    bang = tag == 15
    w[:, idx["neck_01"]] = n * S(158.0, 152.8, h)
    w[:, idx["neck_02"]] = n * S(161.0, 157.4, h) * (1.0 - w[:, idx["neck_01"]])
    w[:, idx["spine_05"]] = long * 0.86 * S(162.0, 137.0, h) + bang * 0.80 * S(162.0, 148.0, h)
    w[:, idx["spine_04"]] = long * 0.12 * S(140.0, 122.0, h)
    w[:, idx["head"]] = 1.0 - w.sum(1)
    # Only the long locks go under a cap. Aspen's lashes and brows
    # are authored as HAIR, separate from the LOCK patches.
    fin = np.select([material == 9, material == 10, material == 8, material == 2], [2, 1, 3, 4], default=0)
    v = fitmain(v, w, tag)
    return emit("Main", v, fs, w, ct, fin[fs[:, 0]])


def necktrim():
    p, wt = section(157.15, 0.4)
    a = np.arctan2(p[:, 0], p[:, 1])
    t = np.linspace(0, 2.0 * np.pi, 128, endpoint=False)
    smooth = lambda r: smooth_ring(np.interp(t, a, r, period=2 * np.pi), 1.3, mode="wrap")
    rad = smooth(np.linalg.norm(p[:, :2], axis=1))
    wt = np.column_stack([smooth(wi) for wi in wt.T])
    # A rolled graphite edge lies across the angled armor opening.
    rows = [
        (-0.22, -0.48, 0.061),
        (0.11, -0.32, 0.062),
        (0.21, -0.14, 0.14),
        (0.22, 0.04, 0.235),
        (0.15, 0.15, 0.39),
        (0.04, 0.2, 0.21),
        (-0.12, 0.19, 0.076),
        (-0.26, 0.13, 0.048),
        (-0.38, 0.1, 0.05),
        (-0.70, 0.072, 0.072),
        (-1.1, 0.008, 0.048),
        (-1.52, -0.02, 0.021),
        (-1.8, -0.16, 0.024),
        (-1.8, -0.51, 0.033),
    ]
    verts = []
    colors = []
    weights = []
    faces = []
    uv = []
    n = len(t)
    for j, (off, h, col) in enumerate(rows):
        r = rad + off if j < 8 else rad + off - (rad - 5.94) * min(1.0, (j - 7) / 4.0)
        x = r * np.sin(t)
        y = r * np.cos(t)
        verts.extend(np.c_[x, y, 157.15 - 0.4 * y + h])
        colors.extend([[col * 0.89, col * 0.97, col * 1.04]] * n)
        weights.extend(wt)
        for i in range(n):
            k = (i + 1) % n
            m = (j + 1) % len(rows)
            faces.append([j * n + i, j * n + k, m * n + k, m * n + i])
            uv.append([[i / n, j / 14], [(i + 1) / n, j / 14], [(i + 1) / n, (j + 1) / 14], [i / n, (j + 1) / 14]])
    return emit(
        "Rim",
        np.array(verts),
        np.array(faces),
        np.array(weights),
        np.array(colors),
        np.ones(len(faces), int),
        np.array(uv),
    )


def rowan(a):
    tag = a["tag"]
    p = a["p"]
    f = a["f"]
    pick = (tag == 5) | ((tag == 6) & (p[:, 2] >= 194.0))
    faces = f[pick[f].all(1)]
    keep, inv = np.unique(faces, return_inverse=True)
    faces = inv.reshape(faces.shape)
    p = p[keep].astype(float)
    tag = tag[keep]
    v = (p[:, [1, 0, 2]] - [0.0, 9.2, 210.0]) * 0.747
    vr = rotate(v, 9.6) + [0.0, -0.10, 161.67]
    n = tag == 6
    h = p[:, 2]
    t = S(214.0, 207.0, h) * n
    ang = np.arctan2(
        p[:, 1],
        p[:, 0] - np.interp(h, [194.0, 198.0, 202.0, 206.0, 209.0, 217.0], [5.5, 5.4, 6.1, 7.3, 7.9, 10.0]),
    )
    base = np.c_[5.58 * np.sin(ang), 5.43 * np.cos(ang), v[:, 2] + 161.82]
    vr = vr * (1.0 - t[:, None]) + base * t[:, None]
    w = np.zeros((len(keep), len(names)))
    w[:, idx["neck_01"]] = n * S(161.0, 153.0, vr[:, 2]) * 0.68
    w[:, idx["neck_02"]] = n * S(165.0, 158.0, vr[:, 2]) * (1.0 - w.sum(1))
    w[:, idx["head"]] = 1.0 - w.sum(1)
    fin = a["fin"][keep]
    # Rowan's cropped hair and beard share dyes and patch IDs. Only
    # region 2 is scalp hair. Leave the beard (1) and brows/lashes (0).
    hair = np.isin(fin, [10, 2])
    mi = np.select([hair & (a["hair"][keep] == 2), hair, fin == 8], [1, 4, 3], default=0)
    return emit("Rowan", vr, faces, w, a["col"][keep, :3], mi[faces[:, 0]])


def toblend(m):
    return flip @ m @ flip


def focus(o):
    bpy.ops.object.select_all(action="DESELECT")
    o.hide_set(False)
    o.hide_select = False
    bpy.context.view_layer.objects.active = o
    o.select_set(True)


def label(k):
    if k in ("root", "interaction", "center_of_mass") or k.startswith("ik_"):
        return "IK and roots"
    if "twist" in k:
        return "Twist"
    if k.startswith(("clavicle", "upperarm", "lowerarm", "hand")):
        return "Upper body"
    if k.startswith(("thigh", "calf", "foot", "ball")):
        return "Legs"
    if k.startswith(("neck", "head", "pelvis", "spine")):
        return "Spine and head"
    return "Left fingers" if k.endswith("_l") else "Right fingers"


def bindpose(sc, coll=None):
    rig = bpy.data.objects.new("Armature", bpy.data.armatures.new("SK_Mannequin"))
    (coll or sc.collection).objects.link(rig)
    focus(rig)
    bpy.ops.object.mode_set(mode="EDIT")
    dest = rig.data.edit_bones
    for i, k in enumerate(names):
        edit = dest.new(k)
        group = label(k)
        scale = {"IK and roots": 3.0, "Twist": 2.0, "Legs": 3.6, "Upper body": 3.1, "Spine and head": 2.85}.get(
            group, 0.77
        )
        edit.head = (0.0, 0.0, 0.0)
        edit.tail = (0.0, scale, 0.0)
        edit.matrix = Matrix(toblend(B[i]).tolist())
        if parents[i] >= 0:
            edit.parent = dest[names[parents[i]]]
        if group == "IK and roots":
            edit.use_deform = False
    bpy.ops.object.mode_set(mode="OBJECT")
    assert list(rig.data.bones.keys()) == names
    err = max(np.max(abs(np.asarray(rig.data.bones[k].matrix_local) - toblend(B[i]))) for i, k in enumerate(names))
    print("89-bone placement error", err, flush=True)
    assert err < 0.0004

    return rig


def weights(rig, ob, w):
    for i, name in enumerate(names):
        group = ob.vertex_groups.new(name=name)
        ids = np.flatnonzero(w[:, i] > 0)
        if not len(ids):
            continue
        full = w[ids, i] == 1.0
        if full.any():
            group.add(ids[full].tolist(), 1.0, "REPLACE")
        for j in ids[~full]:
            group.add([int(j)], float(w[j, i]), "REPLACE")
    ob.parent = rig
    ob.modifiers.new("Mannequin", "ARMATURE").object = rig


def mesh(name, data, rig, sc, slots):
    p = data["p"] * [1.0, -1.0, 1.0]
    f = data["f"].astype("i")
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(p))
    me.vertices.foreach_set("co", np.ascontiguousarray(p, "f").ravel())
    me.loops.add(f.size)
    me.loops.foreach_set("vertex_index", f.ravel())
    me.polygons.add(len(f))
    me.polygons.foreach_set("loop_start", np.arange(len(f), dtype="i") * f.shape[1])
    me.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
    me.update()
    ob = bpy.data.objects.new(name, me)
    sc.collection.objects.link(ob)
    assert not me.validate(verbose=True)
    uv = me.uv_layers.new(name="Atlas")
    uv.uv.foreach_set("vector", np.ascontiguousarray(data["uv"], "f").ravel())
    me.update()

    rgb = np.ones((len(p), 4), "f")
    rgb[:, :3] = data["color"]
    col = me.color_attributes.new(name="Dye", type="FLOAT_COLOR", domain="POINT")
    col.data.foreach_set("color", rgb.ravel())
    me.color_attributes.active_color = col
    for slot in slots:
        me.materials.append(slot)
    me.polygons.foreach_set("material_index", np.ascontiguousarray(data["finish"], "i"))
    me.update()
    weights(rig, ob, data["w"])
    return ob


def deliver(dest, rig, obs=(), move=False):
    dest = Path(dest)
    focus(rig)
    for ob in obs:
        ob.select_set(True)
    bpy.ops.export_scene.fbx(
        filepath=str(dest),
        check_existing=False,
        use_selection=True,
        object_types={"MESH", "ARMATURE"},
        axis_forward="Y",
        axis_up="Z",
        use_mesh_modifiers=False,
        bake_space_transform=False,
        apply_unit_scale=True,
        use_tspace=True,
        colors_type="LINEAR",
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        primary_bone_axis="Y",
        secondary_bone_axis="X",
        armature_nodetype="NULL",
        use_armature_deform_only=False,
        bake_anim=move,
        bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False,
        bake_anim_simplify_factor=0.0,
        bake_anim_step=1.0,
        bake_anim_force_startend_keying=True,
        bake_anim_use_all_bones=True,
        use_custom_props=False,
    )
    print("exported", dest, dest.stat().st_size, "bytes", flush=True)


def reduce(head, trim, tier):
    focus(head)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="MATERIAL")
    bpy.ops.object.mode_set(mode="OBJECT")
    bits = list(bpy.context.selected_objects)
    assert head in bits
    target = (
        {"Portrait": 11500, "Locks": 33100, "Iris": 5200, "Pins": 512, "Rim": 1260, "Seal": 960}
        if tier == 1
        else {"Portrait": 4230, "Locks": 10900, "Iris": 2130, "Pins": 180, "Rim": 660, "Seal": 520}
    )
    # Keep the existing combined hair budget at each distance.
    def slot(ob):
        return ob.data.materials[ob.data.polygons[0].material_index].name

    hair = sum(len(ob.data.loop_triangles) for ob in bits if slot(ob) in ("Features", "Locks"))
    parts = bits + [trim]
    for ob in parts:
        focus(ob)
        mesh = ob.data
        name = ob.name if ob == trim else slot(ob)
        n = len(mesh.loop_triangles)
        modifier = ob.modifiers.new("Preserve " + name, "DECIMATE")
        bpy.ops.object.modifier_move_to_index(modifier=modifier.name, index=0)
        ratio = target["Locks"] / hair if name in ("Features", "Locks") else target[name] / n
        modifier.ratio = min(1.0, ratio)
        modifier.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=modifier.name)

    focus(head)
    for ob in bits:
        ob.select_set(True)
    bpy.ops.object.join()
    for ob in (head, trim):
        g = ob.data
        assert g.color_attributes.active_color
        assert not g.validate(verbose=True)
        focus(ob)
        bpy.ops.object.vertex_group_normalize_all(lock_active=False)
        assert min(sum(b.weight for b in v.groups) for v in g.vertices) > 0.999


flip = np.diag([1.0, -1.0, 1.0, 1.0])
for hero, mannequin, key, trim_name in [
    ("Aspen", "Quinn", "AspenMain", "Seal"),
    ("Rowan", "Manny", "Rowan", "Rim"),
]:
    body = bodies[mannequin]
    names = list(body["joints"])
    idx = {k: i for i, k in enumerate(names)}
    parents = []
    B = []
    for parent, quat, pos in body["joints"].values():
        mat = Quaternion(quat).to_matrix().to_4x4()
        mat.translation = pos
        B.append(np.array(mat))
        parents.append(idx.get(parent, -1))
    Q = B = np.array(B)
    source = sculpt(hero)
    face, ring = (aspen(source), emit("Seal", *gasket())) if hero == "Aspen" else (rowan(source), necktrim())
    for tier in range(3):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        sc = bpy.context.scene
        sc.unit_settings.system = "METRIC"
        sc.unit_settings.scale_length = 0.01
        rig = bindpose(sc)
        slots = [bpy.data.materials.new(name) for name in ("Portrait", "Locks", "Pins", "Iris", "Features")]
        head = mesh(hero, face, rig, sc, slots)
        trim = mesh(trim_name, ring, rig, sc, slots)
        if tier:
            reduce(head, trim, tier)
        suffix = f"_LOD{tier}" if tier else ""
        deliver(folder / f"SK_{key}Head{suffix}.fbx", rig, [head, trim])
