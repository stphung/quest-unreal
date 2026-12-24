"""Paint contact shadows into a creature's rest mesh.

Use short rays, so a gorget casts onto the neck but a passing wing does
not leave a permanent silhouette. Keep a softer fill on luminous surfaces.
This is a Blender authoring step. It adds no per-frame work or UV channel.
"""
from math import sqrt, sin, cos, tau
from time import perf_counter

from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np


def recesses(mesh, count=22):
    """Cosine-weighted hemispheres with a narrow distance falloff, in cm."""
    tree = BVHTree.FromPolygons([v.co for v in mesh.vertices],
                                [p.vertices[:] for p in mesh.polygons])
    rays = []
    for j in range(count):
        r = sqrt((j+.5)/count)
        t = j * tau * .618033988749895
        rays.append(Vector((r*cos(t), r*sin(t), sqrt(1.-r*r))))
    up = Vector((0,0,1))
    result = np.zeros(len(mesh.vertices), np.float32)
    for i, vert in enumerate(mesh.vertices):
        normal = vert.normal
        if normal.length_squared < .5:
            continue
        origin = vert.co + normal*.135
        orient = up.rotation_difference(normal).to_matrix()
        total = 0.
        for ray in rays:
            dist = tree.ray_cast(origin, orient @ ray, 29.)[3]
            if dist is not None:
                total += (1.-dist/29.)**1.6
        result[i] = total/count
    return result


def vectors(data, field, d, dtype=np.float32):
    values = np.empty(len(data)*d, dtype)
    data.foreach_get(field, values)
    return values.reshape(-1,d)


def temper(mesh, paint, finish):
    """Cool the recesses, expose a warm rim and keep cast shadows dynamic."""
    start=perf_counter()
    if not mesh.vertices:
        return
    coords = vectors(mesh.vertices, 'co', 3)
    normals = vectors(mesh.vertices, 'normal', 3)
    edges = vectors(mesh.edges, 'vertices', 2, np.int32)
    a, b = np.concatenate((edges,edges[:,::-1])).T
    degree = np.maximum(1, np.bincount(a, minlength=len(coords)))

    def adjacent(values):
        return np.bincount(a, weights=values[b], minlength=len(coords))/degree

    # Sign of the mean curvature distinguishes a crisp crest from a seam.
    chord = coords[a]-coords[b]
    curvature = (chord*normals[a]).sum(axis=1)/np.maximum(.02,np.linalg.norm(chord,axis=1))
    edge = np.bincount(a, weights=curvature, minlength=len(coords))/degree
    edge = np.clip((edge-.052)*1.8, -.32, .52)
    shade = recesses(mesh)
    for _ in range(2):
        shade = shade*.62 + adjacent(shade)*.38
    # A shallow wash stays readable in cool moonlight. Use the saturated
    # side of the palette in hollows and a warmer hue along exposed edges.
    rgb = np.asarray(paint, dtype=np.float32).reshape(-1,4)
    surf = np.asarray(finish, dtype=np.float32)
    rough, metal, glow, _ = surf.T
    keep = 1.-.82*np.clip(glow,0.,1.)
    strength = (shade*(2.-shade))*keep
    rim = edge*(1.-strength)*(.47+metal*.72)
    x,y,z = coords.T
    strokes = (.049*np.sin(x*.26-y*.21+z*.33+1.43*np.sin(y*.25+z*.37))
               +.052*np.sin(x*.087+y*.071+z*.119+1.8*np.sin(z*.152+x*.052)))
    factor = 1.06 + (strokes+rim)*keep
    rgb[:,:3] *= (factor[:,None] * (1.-strength[:,None]*np.asarray((.715,.66,.535))))
    rgb[:,:3] = np.maximum(0.,rgb[:,:3])
    rough[:] = np.clip(rough + keep*(.11*shade - .093*edge - .22*strokes), .28,.98)
    print('Pigment',mesh.name, len(mesh.vertices), round(float(np.mean(shade)),3),
          round(float(np.quantile(shade,.82)),3),round(perf_counter()-start,3),flush=True)
    return rgb.ravel().tolist(), surf.tolist()
