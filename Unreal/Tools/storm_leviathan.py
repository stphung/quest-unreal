"""Author the Storm Reef legend in a clean background Blender process.

Run blender -b --factory-startup --python-exit-code 1 --python Unreal/Tools/storm_leviathan.py
The head faces -X. Artwork is in centimeters at the shoal rig's bind scale.

The body, the skull, the jaws and the mouth are one surface, cut out of a
distance field, so nothing is stuck on. Teeth, horns, fins, whiskers and lids
grow out of folds that the field makes for them.
"""
from math import cos, sin, pi, tau
from pathlib import Path
from random import Random
import sys

import bpy
import numpy as np
from mathutils.kdtree import KDTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from bestiary.skin import ACROSS, SIDES, UP, Skin, V, blend, pigment


# Wet slate over deep green, with a belly like old bone.
INK = 0x0c151c
SLATE = 0x16282f
MOSS = 0x24474a
TIDE = 0x3f6863
BELLY = 0xa3a58f
SCAR = 0x8f8f86
MEMBRANE = 0x2d5a5c
LIP = 0x2c2f35
GUM = 0x7c4543
PALATE = 0xa06a62
TONGUE = 0x9a5a57
THROAT = 0x33090d
IVORY = 0xd8c9a0
STAIN = 0x6d5232
KERATIN = 0x5c5346
SHELL = 0xb3ab98
# The light channel also tells the hide material what a part is made of.
EYE, HORN = -1., -2.


def rig(m):
    # Same articulation and unit/axis references as tide.shoal('leviathan').
    m.bone('Body', (17,0,98), (-29,0,99), 'Root')
    m.bone('Keel', (-12,0,99), (-67,0,98))
    m.bone('Head', (-67,0,98), (-127,0,98), 'Keel')
    spine = [(20,0,98), (64,0,94), (108,0,91), (145,3,101), (175,8,118)]
    parent = 'Body'
    for i,(a,b) in enumerate(zip(spine,spine[1:])):
        parent = m.bone('Fluke'+str(i), a, b, parent)
    m.bone('Chin', (-63,0,90), (-120,0,71), 'Head')
    m.pivot('Impact', (-141,0,92), 'Head')
    m.pivot('Hook', (-145,0,95), 'Head')
    m.pivot('Crown', (-61,0,130), 'Head')
    for s,side in SIDES:
        m.bone('Fin'+side, (-28,s*31,89), (14,s*66,67), 'Keel')
        m.bone('Fan'+side, (14,s*66,67), (68,s*91,45), 'Fin'+side)
        m.pivot('Eye'+side, (-98,s*41,114), 'Head')
        m.pivot('Lid'+side, (-98,s*41,114), 'Head')
        m.pivot('Gills'+side, (-55,s*37,102), 'Keel')
        m.bone('Barb'+side, (-131,s*26,98), (-137,s*57,49), 'Head')
        m.bone('BarbTip'+side, (-137,s*57,49), (-70,s*74,32), 'Barb'+side)
        m.bone('BarbEnd'+side, (-98,s*69,33), (-45,s*77,38), 'BarbTip'+side)


# X, sweep center Y/Z, width, dorsal & ventral depths. Heavier in the
# shoulders and a compressed tail stock support a powerful sideways beat.
SECTIONS = np.array([
    (-83,0,98,31,31,28), (-54,0,101,46,41,48), (-24,0,101,53,47,54),
    (5,0,99,55,51,54), (37,0,96,51,48,48), (68,0,93,41,41,39),
    (98,0,92,29,32,29), (124,1,95,19,21,19), (146,3,102,13,14,12),
    (169,7,114,9,12,9), (182,8,120,3,5,4)], float)


def section(x):
    x = np.clip(np.asarray(x, float), SECTIONS[0,0], SECTIONS[-1,0])
    i = np.clip(np.searchsorted(SECTIONS[:,0], x)-1, 0, len(SECTIONS)-2)
    a,b = SECTIONS[i],SECTIONS[i+1]
    p,n = SECTIONS[np.maximum(0,i-1)],SECTIONS[np.minimum(i+2,len(SECTIONS)-1)]
    t = ((x-a[...,0])/(b[...,0]-a[...,0]))[...,None]
    r = a+t*(b-a)+.5*t*(1-t)*((2*a-b-p)*(1-t)+(2*b-a-n)*t)
    return [r[...,k] for k in range(1,6)]


def ramp(a, b, x):
    t = np.clip((x-a)/(b-a), 0., 1.)
    return t*t*(3-2*t)


def lerp(a, b, t):
    return a+(b-a)*t


class Noise:
    """Smooth value noise in space, the same on every run."""
    def __init__(self, seed):
        self.table = np.random.default_rng(seed).random((32,32,32))

    def __call__(self, p, size):
        q = np.asarray(p)/size
        i = np.floor(q).astype(int)
        f = q-i
        f = f*f*(3-2*f)
        total = 0.
        for c in range(8):
            o = [(c>>k)&1 for k in range(3)]
            w = 1.
            for k in range(3):
                w = w*(f[...,k] if o[k] else 1-f[...,k])
            total = total+w*self.table[tuple((i[...,k]+o[k])&31 for k in range(3))]
        return total

    def rich(self, p, size):
        return (self(p,size)+.5*self(np.asarray(p)+7.7,size*.47)+.25*self(np.asarray(p)-3.1,size*.23))/1.75


noise = Noise(8)


# ---- The distance field. Every shape is mirrored, so Y is taken as positive.
def ellipsoid(p, center, size, turn=0.):
    d = p-np.array(center, float)
    c,s = cos(turn),sin(turn)
    q = np.stack((d[...,0]*c+d[...,2]*s, d[...,1], d[...,2]*c-d[...,0]*s),-1)
    size = np.array(size, float)
    k = np.maximum(np.linalg.norm(q/size,axis=-1),1e-4)
    return k*(k-1)/np.maximum(np.linalg.norm(q/size**2,axis=-1),1e-6)


def chain(p, points, radii):
    """A tube through points, with a half width across and a half height."""
    a = np.array(points, float)
    r = np.array([v if isinstance(v,tuple) else (v,v) for v in radii], float)
    # Catmull-Rom, so that a cheek has no corners.
    path,wide = [],[]
    for i in range(len(a)-1):
        for t in (0.,.25,.5,.75):
            for source,out in ((a,path),(r,wide)):
                w,x,y,z = source[max(0,i-1)],source[i],source[i+1],source[min(i+2,len(a)-1)]
                out.append(x+.5*t*((y-w)+t*((2*w-5*x+4*y-z)+t*(-w+3*x-3*y+z))))
    path.append(a[-1])
    wide.append(r[-1])
    best = None
    for i in range(len(path)-1):
        d = path[i+1]-path[i]
        size = np.linalg.norm(d)
        d = d/size
        t = np.clip((p-path[i])@d/size,0,1)
        off = p-path[i]-t[...,None]*(d*size)
        side = np.array((0.,1.,0.))
        if abs(d[1])>.9:
            side = np.array((0.,0.,1.))
        side = side-d*(side@d)
        side /= np.linalg.norm(side)
        up = np.cross(d,side)
        w = lerp(wide[i][0],wide[i+1][0],t)
        h = lerp(wide[i][1],wide[i+1][1],t)
        e = np.minimum(w,h)
        q = np.stack(((off@side)/w,(off@up)/h,(off@d)/e),-1)
        k = np.maximum(np.linalg.norm(q,axis=-1),1e-4)
        g = np.sqrt((q[...,0]/w)**2+(q[...,1]/h)**2+(q[...,2]/e)**2)
        v = k*(k-1)/np.maximum(g,1e-6)
        best = v if best is None else np.minimum(best,v)
    return best


def join(a, b, k):
    h = np.maximum(k-np.abs(a-b),0)/k
    return np.minimum(a,b)-h*h*h*k/6


def cut(a, b, k):
    return -join(-a,b,k)


def trunk(p):
    y,z,w,h,d = section(p[...,0])
    v = p[...,2]-z
    q = np.stack(((np.abs(p[...,1]-y*np.sign(p[...,1]+.001)*0-0.))/w, v/np.where(v>0,h,d)),-1)
    e = np.minimum(w,np.where(v>0,h,d))
    past = np.maximum(p[...,0]-SECTIONS[-1,0],0)+np.maximum(SECTIONS[0,0]-p[...,0],0)
    k = np.maximum(np.sqrt((q**2).sum(-1)+(past/e)**2),1e-4)
    g = np.sqrt((q[...,0]/w)**2+(q[...,1]/np.where(v>0,h,d))**2+(past/e**2)**2)
    return k*(k-1)/np.maximum(g,1e-6)


def upper(x):
    """The edge of the upper lip."""
    return np.interp(x,[-152,-140,-122,-100,-84,-72],[95,91,89.5,93,91,88.5])


def lower(x):
    return np.interp(x,[-152,-140,-122,-100,-84,-72],[80,79,77.5,78,82,87.])


MOUTH = [(-143,0,87),(-120,0,88),(-94,0,88.5),(-69,0,88),(-45,0,87),(-18,0,89),(4,0,91)]
MOUTH_SIZE = [(9,4),(20,11),(29,15.5),(28,16),(18,15),(11,11),(7,7)]
EYE_AT = np.array((-98.,41.,114.))
EYE_SIZE = 10.5


def solid(p):
    """Everything before the mouth is cut out of it."""
    d = trunk(p)
    # Braincase and muzzle, flat on top and heavy at the end.
    d = join(d,chain(p,[(-34,0,106),(-62,0,108),(-88,0,109),(-113,0,106),(-134,0,102),(-143,0,99)],
                     [(44,40),(43,33),(37,24),(29,17),(22,13),(15,9)]),9)
    # Lower jaw, deep at the back.
    d = join(d,chain(p,[(-44,0,78),(-66,0,73),(-92,0,67),(-118,0,66),(-137,0,71)],
                     [(41,31),(41,26),(35,18),(26,13),(15,8.5)]),6)
    # Jaw muscle in the cheek and the one over the temple.
    d = join(d,ellipsoid(p,(-61,35,91),(21,13,25),-.25),7)
    d = join(d,ellipsoid(p,(-66,28,125),(24,13,14),.12),8)
    # Bone under the eye and the heavy brow over it.
    d = join(d,chain(p,[(-126,25,101),(-111,37,102),(-95,45,102),(-76,48,107),(-52,46,115)],[2.5,4.5,5.2,5.5,4]),6)
    d = join(d,chain(p,[(-126,19,117),(-112,35,121),(-97,43,127),(-78,44,132),(-52,39,137)],[2.5,5.4,6.2,7,5]),6)
    # Ridges that run down the muzzle, and the lips.
    d = join(d,chain(p,[(-70,0,139),(-96,0,131),(-121,0,120),(-140,0,109)],[6,5,4.5,4]),8)
    d = join(d,chain(p,[(-88,20,133),(-110,18,124),(-130,14,115)],[3,3.4,3]),6)
    d = join(d,chain(p,[(-146,5,97),(-138,18,96),(-121,27,94),(-100,37,96),(-82,42,95)],[3.4,3.8,3.6,3.6,3]),4)
    d = join(d,chain(p,[(-143,4,76),(-133,15,74.5),(-117,25,73),(-97,34,74),(-80,40,80)],[3,3.4,3.4,3.4,3]),4)
    # Fleshy root of the whisker, and of each horn.
    d = join(d,chain(p,[(-119,24,103),(-129,26,97.5),(-134,30,92.5)],[4.2,4.4,2.6]),5)
    for root,bow,tip,w in HORNS:
        a,b = np.array(root,float),np.array(bow,float)
        way = (b-a)/np.linalg.norm(b-a)
        d = join(d,chain(p,[tuple(a-way*w),tuple(a+way*w*1.1)],[w*1.55,w*1.16]),4.5)
    # The backs of the fins grow out of the muscle.
    d = join(d,chain(p,[(-98,0,132),(-70,0,136),(-36,0,143),(6,0,147),(44,0,143),(80,0,131),(106,0,121)],[2,4,3.2,4.6,4.4,3.4,2]),7)
    d = join(d,chain(p,[(-38,39,84),(-26,45,82),(-14,46,86)],[8,9.5,7]),9)
    return d


# Where each horn starts, bends and ends, and how thick it is.
HORNS = [((-74,38,136),(-42,54,163),(8,57,166),6.4), ((-62,45,124),(-34,63,137),(4,68,137),5.1),
         ((-50,46,109),(-27,63,111),(0,70,104),4.2), ((-91,41,132),(-78,50,146),(-60,54,152),3.),
         ((-76,37,56),(-60,47,47),(-41,50,46),4.), ((-98,29,55),(-87,36,46),(-73,39,43),2.9),
         ((-116,20,57),(-110,25,49),(-100,27,45),2.1), ((-118,0,121),(-115,0,137),(-100,0,150),4.4)]


def cavity(p):
    return chain(p,MOUTH,MOUTH_SIZE)


def gape(p):
    """The gap between the lips. It closes at the corner of the mouth."""
    x,z = p[...,0],p[...,2]
    return np.maximum(np.maximum(z-upper(x),lower(x)-z),x+73)


def smooth_noise(p):
    q = p.copy()
    q[...,1] = np.abs(q[...,1])
    return q


GILLS = [(-46,20),(-36,21),(-26.5,20),(-17.5,17)]


def field(p):
    """The whole animal. Below zero is inside."""
    p = smooth_noise(p)
    d = solid(p)
    hollow = join(cavity(p),gape(p),3.)
    d = cut(d,hollow,3.2)
    # A tongue on the floor, with a furrow down the middle.
    tongue = chain(p,[(-58,0,75),(-84,0,76.5),(-108,0,78),(-125,0,82)],[(15,7),(17,7),(14,5.5),(6,3)])
    tongue = tongue+1.8*np.exp(-(p[...,1]/2.6)**2)*ramp(-132,-118,p[...,0])
    d = join(d,tongue,3.)
    for x,y,z,w in SOCKETS:
        d = join(d,ellipsoid(p,(x,y,z),(w*1.4,w*1.4,w*.75+1.)),2.4)
    # Sockets, nostrils and gills go into it.
    d = cut(d,ellipsoid(p,EYE_AT+np.array((0,1.5,0)),(11.7,11.5,11.),.3),3.5)
    d = cut(d,ellipsoid(p,(-135.5,13.5,110.5),(5.6,2.5,4.),.45),2.6)
    for x,tall in GILLS:
        y,z,w,h,e = section(np.array(float(x)))
        arc = []
        for a in np.linspace(-.62,.55,6):
            bow = 5.*cos(a*2.1)
            arc.append((x+bow-3, float(w)*1.*cos(a), float(z)+(float(h) if a>0 else float(e))*sin(a)))
        d = cut(d,chain(p,arc,[(1.,1.),(1.6,3.),(1.9,4.),(1.9,4.),(1.6,3.),(1.,1.)]),2.6)
    return d


def edge(height, angle, inset):
    """A place in a tooth row, found by walking out to the lip."""
    c = np.array((-92.,0.,height))
    way = np.array((-cos(angle),sin(angle),0.))
    r = np.arange(4.,80.,.25)
    d = solid(c+r[:,None]*way)
    return c+way*(r[np.argmax(d>0)]-inset)


def teeth():
    pick = Random(31)
    rows = []
    for top,row in ((True,[(6,10),(17,21),(28,9),(38,16),(48,8),(57,13),(67,7),(77,11),(88,7),(99,9),(110,6),(120,5)]),
                    (False,[(4,7),(12,13),(23,8),(33,18),(44,8),(53,12),(63,7),(73,10),(84,6),(95,8),(106,5)])):
        for degrees,size in row:
            for inner in (False,True):
                if inner and pick.random()<.35:
                    continue
                a = (degrees+pick.uniform(-1.5,1.5)+(4 if inner else 0))*pi/180
                long = size*pick.uniform(.9,1.12)*(.5 if inner else 1.)
                # The height of the lip where the tooth stands.
                x = -92-50*cos(a)*.9
                z = float(upper(x))+1.5 if top else float(lower(x))-1.5
                at = edge(z,a,10.5 if inner else 6.8)
                at[2] = (float(upper(at[0]))+1.2 if top else float(lower(at[0]))-1.2)
                rows.append((top,at,a,long,1.1+.155*long,pick.random()))
    return rows


TEETH = teeth()
SOCKETS = [(at[0],at[1],at[2]+(1. if top else -1.)*(.4+.35*w),w) for top,at,a,long,w,_ in TEETH]


def nets(d, xs, ys, zs):
    """Surface nets on an uneven grid. Quads that face out."""
    inside = d<0
    n = [s-1 for s in d.shape]
    count = np.zeros(n,np.int8)
    for c in range(8):
        i,j,k = (c&1),(c>>1&1),(c>>2&1)
        count += inside[i:n[0]+i,j:n[1]+j,k:n[2]+k]
    cells = np.argwhere((count>0)&(count<8))
    index = np.full(n,-1,np.int64)
    index[tuple(cells.T)] = np.arange(len(cells))
    axes = (xs,ys,zs)
    total,hits = np.zeros((len(cells),3)),np.zeros(len(cells))
    for axis in range(3):
        others = [k for k in range(3) if k!=axis]
        for c in range(4):
            a = cells.copy()
            a[:,others[0]] += c&1
            a[:,others[1]] += c>>1
            b = a.copy()
            b[:,axis] += 1
            u,v = d[tuple(a.T)],d[tuple(b.T)]
            on = (u<0)!=(v<0)
            t = np.where(on,u/np.where(on,u-v,1),0)
            point = np.stack([axes[k][a[:,k]] for k in range(3)],-1).astype(float)
            point[:,axis] = lerp(axes[axis][a[:,axis]],axes[axis][b[:,axis]],t)
            total += point*on[:,None]
            hits += on
    coords = total/hits[:,None]
    faces = []
    for axis in range(3):
        j,k = [q for q in range(3) if q!=axis]
        low = [slice(None)]*3
        high = [slice(None)]*3
        low[axis],high[axis] = slice(0,-1),slice(1,None)
        a,b = inside[tuple(low)],inside[tuple(high)]
        edges = np.argwhere(a!=b)
        edges = edges[(edges[:,j]>0)&(edges[:,k]>0)&(edges[:,j]<n[j])&(edges[:,k]<n[k])]
        ring = []
        for dj,dk in ((1,1),(0,1),(0,0),(1,0)):
            q = edges.copy()
            q[:,j] -= dj
            q[:,k] -= dk
            ring.append(index[tuple(q.T)])
        quad = np.stack(ring,-1)
        flip = a[tuple(edges.T)]^(axis==1)
        faces.append(np.where(flip[:,None],quad,quad[:,::-1]))
    return coords,np.concatenate(faces)


def normals(p, faces):
    n = np.cross(p[faces[:,2]]-p[faces[:,0]],p[faces[:,3]]-p[faces[:,1]])
    out = np.zeros_like(p)
    for k in range(4):
        np.add.at(out,faces[:,k],n)
    return out/np.maximum(np.linalg.norm(out,axis=1),1e-9)[:,None]


def neighbors(faces, count):
    a = np.concatenate([faces[:,k] for k in range(4)]+[faces[:,(k+1)%4] for k in range(4)])
    b = np.concatenate([faces[:,(k+1)%4] for k in range(4)]+[faces[:,k] for k in range(4)])
    degree = np.maximum(1,np.bincount(a,minlength=count))

    def mean(v):
        if v.ndim==1:
            return np.bincount(a,weights=v[b],minlength=count)/degree
        return np.stack([np.bincount(a,weights=v[b,k],minlength=count)/degree for k in range(v.shape[1])],-1)
    return mean


def smooth(p, mean, times):
    for _ in range(times):
        p = p+.55*(mean(p)-p)
        p = p-.57*(mean(p)-p)
    return p


def dye(code):
    return np.array(pigment(code)[0])


def toward(color, code, amount):
    return color+(dye(code)-color)*np.asarray(amount)[...,None]


def near_line(p, points):
    """Distance to a line through points, and how far along it is."""
    points = [np.array(q,float) for q in points]
    best,along = np.full(len(p),1e9),np.zeros(len(p))
    for i,(a,b) in enumerate(zip(points,points[1:])):
        t = np.clip((p-a)@(b-a)/((b-a)@(b-a)),0,1)
        d = np.linalg.norm(p-a-t[:,None]*(b-a),axis=1)
        along = np.where(d<best,(i+t)/(len(points)-1),along)
        best = np.minimum(best,d)
    return best,along


def bind(p):
    """Which bones carry each place, as shares."""
    x,y,z = p.T
    share = {}
    chain_ = ['Head','Keel','Body','Fluke0','Fluke1','Fluke2','Fluke3']
    joints = [(-66,17),(-12,19),(20,13),(64,16),(108,15),(145,15)]
    left = np.ones(len(p))
    for bone,(c,w) in zip(chain_,joints):
        t = ramp(c-w,c+w,x)
        share[bone] = left*(1-t)
        left = left*t
    share[chain_[-1]] = left
    # The jaw turns about its hinge. The cheek and the throat stretch.
    dx,dz = -61-x,z-88.
    r = np.sqrt(dx*dx+dz*dz)
    a = np.degrees(np.arctan2(dz,dx))
    w = 5+38*(1-ramp(8.,38.,r))
    chin = ramp(w,-w,a+3)*ramp(-150.,-88.,a)
    chin = np.where(a>95,0,chin)*ramp(1.,9.,r)
    for bone in ('Head','Keel'):
        share[bone] = share[bone]*(1-chin)
    share['Chin'] = chin
    gill = .55*np.exp(-((x+42)/17)**2)*ramp(26,40,np.abs(y))*(1-chin)
    for s,side in SIDES:
        g = gill*(np.sign(y)==s)
        share['Gills'+side] = g
        share['Keel'] = share['Keel']-np.minimum(g,share['Keel'])
    total = sum(share.values())
    return {k:v/total for k,v in share.items()}


class Beast(Skin):
    def pour(self, p, color, finish, share, faces, alpha=None):
        """Add many vertices at once. Finish is rough, soft, light and thin."""
        first = len(self.coords)
        self.coords.extend(V(q) for q in p.tolist())
        alpha = np.ones(len(p)) if alpha is None else alpha
        self.colors.extend(np.concatenate((np.maximum(color,0),alpha[:,None]),1).ravel().tolist())
        self.finish.extend(map(tuple,finish.tolist()))
        # Whole hundredths, which is as fine as the game keeps them.
        for bone,w in share.items():
            w = np.round(np.broadcast_to(w,len(p)),2)
            order = np.argsort(w,kind='stable')
            cuts = np.flatnonzero(np.diff(w[order]))+1
            for group in np.split(order,cuts):
                if len(group) and w[group[0]]>0:
                    self.influences[(bone,round(float(w[group[0]]),4))].extend((group+first).tolist())
        self.faces.extend(tuple(int(i)+first for i in f) for f in faces)
        return first


def finish_of(count, rough=.6, soft=0., light=0., thin=0.):
    return np.stack([np.broadcast_to(np.asarray(v,float),count) for v in (rough,soft,light,thin)],-1)


def plates(p, n, bare):
    """Scales of many sizes. Each is a point on the hide with its own reach."""
    x,y,z = p.T
    pick = np.random.default_rng(12)
    back = ramp(-.35,.7,n[:,2])
    reach = lerp(4.2,lerp(6.,10.5,back),ramp(-92,-25,x))*lerp(1.,.55,ramp(70,160,x))
    # Small around the eye, the lips and the whiskers.
    d = np.linalg.norm(np.stack((x-EYE_AT[0],np.abs(y)-EYE_AT[1],z-EYE_AT[2]),-1),axis=1)
    reach = reach*lerp(.62,1.,ramp(13,34,d))
    reach = reach*(.72+.6*noise(p,17.))
    grid,chosen = {},[]
    for i in pick.permutation(np.flatnonzero(bare<.5)):
        c = tuple(int(v//9) for v in p[i])
        r = reach[i]
        if all(np.sum((p[i]-p[j])**2)>(.5*(r+reach[j]))**2
               for a in (-1,0,1) for b in (-1,0,1) for e in (-1,0,1)
               for j in grid.get((c[0]+a,c[1]+b,c[2]+e),())):
            grid.setdefault(c,[]).append(i)
            chosen.append(i)
    tree = KDTree(len(chosen))
    for k,i in enumerate(chosen):
        tree.insert(p[i],k)
    tree.balance()
    height,shade,rim = np.zeros(len(p)),np.zeros(len(p)),np.zeros(len(p))
    luck = pick.random(len(chosen))
    face = ramp(-84,-40,x)
    # The free edge points to the tail and a little down.
    way = np.stack((np.ones(len(p)),np.zeros(len(p)),-.25*np.ones(len(p))),-1)
    way -= n*(way*n).sum(1)[:,None]
    way /= np.maximum(np.linalg.norm(way,axis=1),1e-6)[:,None]
    for i in np.flatnonzero(bare<.98):
        found = []
        for q,k,dist in tree.find_n(p[i],5):
            r = reach[chosen[k]]
            off = p[i]-p[chosen[k]]
            t = off@way[i]
            # Longer than wide, and lying over the one behind it.
            found.append((((dist*dist-t*t)*1.25+(t-.18*r)**2*.8)**.5/r-.12*luck[k],k,t/r))
        found.sort()
        a,b = found[0],found[1]
        gap = b[0]-a[0]
        lip = ramp(0.,.2,gap)
        height[i] = reach[chosen[a[1]]]*lerp(.055,.1,face[i])*lip*(1+1.1*a[2])
        shade[i] = luck[a[1]]
        rim[i] = (1-ramp(.02,.3,gap))*ramp(.1,.6,a[2])
    print('Scales',len(chosen),flush=True)
    return height,shade,rim


SCARS = [[(-128,17,118),(-112,30,121),(-99,39,109+22),(-88,46,122)], [(-108,41,100),(-96,48,96),(-80,48,89),(-66,47,78)],
         [(-126,-22,110),(-114,-33,103),(-100,-40,95)], [(-118,-6,125),(-103,-22,129),(-90,-37,133)],
         [(-30,49,112),(-8,53,104),(16,52,93),(34,48,82)], [(-14,-40,133),(12,-50,118),(26,-53,102)],
         [(52,40,112),(70,41,100),(92,30,88)], [(-60,-44,72),(-40,-46,64),(-16,-44,60)],
         [(-84,42,118),(-72,45,112),(-58,48,104)], [(-120,-24,74),(-104,-32,66),(-92,-34,60)]]


def hide(m):
    """The animal itself."""
    # Close together in the face and wider apart toward the tail.
    xs = [-158.]
    while xs[-1]<188:
        xs.append(xs[-1]+lerp(.82,1.75,float(ramp(-55,60,xs[-1]))))
    xs = np.array(xs)
    ys,zs = np.arange(-66.,66.1,.88),np.arange(30.,164.,.88)
    d = np.empty((len(xs),len(ys),len(zs)),np.float32)
    mesh = np.stack(np.meshgrid(ys,zs,indexing='ij'),-1)
    for i in range(0,len(xs),24):
        part = xs[i:i+24]
        p = np.empty((len(part),*mesh.shape[:2],3))
        p[...,0] = part[:,None,None]
        p[...,1:] = mesh
        d[i:i+24] = field(p)
    p,faces = nets(d,xs,ys,zs)
    mean = neighbors(faces,len(p))
    # The tail sweeps to one side.
    p = smooth(p,mean,5)
    p[:,1] += section(p[:,0])[0]
    n = normals(p,faces)
    x,y,z = p.T
    w = np.abs(y)
    folded = np.stack((x,w,z),-1)

    # What is inside the mouth, and where the lips are.
    inner = cavity(folded)
    between = gape(folded)
    mouth = ramp(1.6,-1.,np.minimum(inner-1.4,np.maximum(between-.6,(solid(folded)+4.2)*-1)))*ramp(6.,-2.,x-2.)
    outside = solid(folded)
    mouth = np.maximum(ramp(-3.2,-6.,outside)*ramp(3.,1.4,np.minimum(inner,between)),0.)
    wet = np.minimum(1,mouth)
    for _ in range(2):
        wet = .5*wet+.5*mean(wet)
    top = z>86.
    socket = ellipsoid(folded,EYE_AT+np.array((0,1.5,0)),(11.7,11.5,11.),.3)
    pit = ramp(1.2,.2,socket)*ramp(20,10,np.abs(x+98))
    # The gums swell around each tooth.
    gum = np.zeros(len(p))
    for sx,sy,sz,sw in SOCKETS:
        gum = np.maximum(gum,ramp(sw*1.5+2.4,sw*1.5+.6,np.sqrt((x-sx)**2+(w-sy)**2+(z-sz)**2)))
    wet = np.maximum(wet,gum*ramp(-.6,-2.6,outside))
    # Everything between the two rows, up to a little outside the teeth.
    for top_,facing,level in ((True,-n[:,2],ramp(83,86,z)*ramp(108,104,z)),(False,n[:,2],ramp(66,70,z)*ramp(88,85,z))):
        row = np.array(sorted((at[0],at[1]) for t,at,a,long,w_,_ in TEETH if t==top_ and long>5))
        front = row[0,0]
        reach = np.interp(x,np.concatenate(([front-3.4,front-1.4],row[:,0])),np.concatenate(([0,row[0,1]*.8+2],row[:,1])))
        wet = np.maximum(wet,ramp(-.05,.35,facing)*level*ramp(3.2,1.,w-reach)*ramp(-66,-72,x)*ramp(front-3.6,front-1.6,x))
    for _ in range(2):
        wet = .5*wet+.5*mean(wet)
    nose = np.exp(-((x+137)**2+(w-13)**2+(z-110)**2)/75.)
    belly = ramp(-.45,-.88,n[:,2])*ramp(-138,-112,x)
    bare = np.clip(wet*1.6+pit+1.6*nose+belly*1.3+ramp(5.,2.,np.abs(between))*ramp(-70,-76,x)*ramp(-9,-3,outside),0,1)

    height,shade,rim = plates(p,n,bare)
    height,shade,rim = [v*(1-bare) for v in (height,shade,rim)]

    # Pleats under the throat, like those of a whale.
    y0,z0,w0,h0,d0 = section(x)
    around = np.degrees(np.arctan2(z-z0,w))
    girth = np.radians(around+90)*(w0+d0)*.5
    line = np.abs(((girth+1.6*np.sin(x*.05))/5.4)%1.-.5)*2
    pleat = ramp(-22,-34,around)*ramp(-134,-118,x)*ramp(64,24,x)*(1-wet)
    groove = ramp(.34,.0,line)*pleat
    lift = height-1.5*groove
    # Ridges on the palate and soft folds down the throat.
    ridge = np.sin((x+.012*w*w)*1.02)
    palate = wet*(n[:,2]<-.1)*ramp(-134,-124,x)*ramp(-56,-70,x)
    lift += 1.05*palate*ridge*(1-.8*np.exp(-(w/2.2)**2))
    lift -= 1.4*palate*np.exp(-(w/1.8)**2)
    gullet = wet*ramp(-72,-54,x)
    lift += 1.3*gullet*np.sin(x*.55+2.2*np.sin(np.arctan2(z-88,w)*3))
    tongue = wet*(n[:,2]>.2)*(w<17)*(z<86)
    lift += .35*tongue*(noise(p,1.9)-.5)
    # Creases that run out from the eye and the corner of the mouth.
    def creases(cx, cz, inner_r, outer_r, number):
        r = np.hypot(x-cx,z-cz)
        a = np.arctan2(z-cz,x-cx)
        return ramp(inner_r-2,inner_r+2,r)*ramp(outer_r,inner_r+3,r)*np.abs(np.sin(a*number*.5+1.3*np.sin(r*.18)+2*noise(p,9.)))**3
    fold = creases(-98,114,13,27,26)*(w>30)*ramp(-1.,.3,np.sign(y)*n[:,1])
    corner = creases(-70,87,5,20,17)*(w>30)*(1-wet)
    lift -= .8*fold+1.0*corner
    # Long wrinkles over the muzzle and the neck.
    wrinkle = np.abs(np.sin(.42*x+3.4*noise(p,15.)+.09*z))**5*(1-wet)*ramp(-30,-62,x)
    lift -= .55*wrinkle*(1-belly)
    lift += 1.1*(noise.rich(p,13.)-.5)*(1-wet)+.35*(noise(p,4.)-.5)*(1-wet)

    scar = np.zeros(len(p))
    for k,points in enumerate(SCARS):
        dist,along = near_line(p,points)
        wide = (1.5+.5*(k%3))*np.sin(pi*np.clip(along,.03,.97))**.6
        body = ramp(1.,.25,dist/np.maximum(wide,.05))
        scar = np.maximum(scar,body)
        lift -= 1.5*body-.8*ramp(2.1,1.2,dist/np.maximum(wide,.05))*(1-body)
    p = p+n*(lift*ramp(188,172,x))[:,None]
    n = normals(p,faces)

    # Paint. Dark above, pale below, blotched and worn.
    # Skin over the lips and inside the mouth is thin and full of blood.
    v = around/90.
    mott = noise.rich(p,21.)
    c = np.broadcast_to(dye(MOSS),p.shape).copy()
    c = toward(c,SLATE,ramp(-.1,.45,v+.7*(mott-.5)))
    c = toward(c,INK,ramp(.3,.85,v+.9*(mott-.5)))
    c = toward(c,TIDE,.75*ramp(-.12,-.42,v+.5*(mott-.5)))
    c = toward(c,BELLY,ramp(-.3,-.62,v+.42*(mott-.5)))
    c *= (.72+.62*shade*(1-bare)+.22*bare)[:,None]
    c = toward(c,TIDE,.42*rim*ramp(-.6,.4,v))
    spots = ramp(.64,.74,noise(p+40.,5.2))*(1-wet)
    c = toward(c,TIDE,.34*spots)
    c *= (1-.62*groove-.4*fold-.5*corner-.3*wrinkle)[:,None]
    lips = ramp(3.4,1.2,np.abs(between))*ramp(-9,-4,outside)*(1-wet)*(x<-70)
    c = toward(c,LIP,.75*lips)
    c = toward(c,SCAR,.62*scar)
    flesh = np.broadcast_to(dye(GUM),p.shape).copy()
    flesh = toward(flesh,PALATE,palate*(.55+.4*ridge))
    flesh = toward(flesh,TONGUE,tongue)
    flesh *= (.72+.6*noise.rich(p,6.))[:,None]
    flesh = toward(flesh,THROAT,ramp(-66,-22,x))
    c = c+(flesh-c)*wet[:,None]
    c = toward(c,INK,.8*pit)

    # Light under the skin: along the side, in the gills and behind the jaw.
    glow = np.zeros(len(p))
    for points,wide,power in LIGHTS:
        dist,along = near_line(folded-np.stack((x*0,section(x)[0]*0,x*0),-1),points)
        glow = np.maximum(glow,power*np.exp(-(dist/wide)**2)*np.sin(pi*np.clip(along,.02,.98))**.5)
    glow *= (1-wet)*(1-pit)*(.55+.9*noise(p,8.))*(1-scar)
    slit = np.zeros(len(p))
    for gx,_ in GILLS:
        slit = np.maximum(slit,np.exp(-((x-gx-2)/3.2)**2))
    deep = ramp(-.8,-3.,outside)*slit*(w>30)*(1-wet)*(x>-60)
    c = toward(c,THROAT,.9*deep)
    glow = np.maximum(glow*(1-.8*deep),.12*deep)

    rough = .56-.16*wet+.1*scar+.08*(mott-.5)
    share = bind(p)
    m.pour(p,c,finish_of(len(p),rough,np.clip(wet+.45*lips+.35*pit+.25*belly,0,1),glow,0.),share,faces.tolist())
    print('Hide',len(p),'vertices',flush=True)
    return p,n,share,bare


# Lines of light, how wide they spread under the skin, and how strong.
LIGHTS = [([(-12,54,108),(16,54,104),(46,48,101),(78,37,96),(110,24,94),(138,15,99)],3.6,.62),
          ([(6,53,96),(22,52,86),(42,46,82)],2.4,.4), ([(30,52,108),(52,43,117),(70,34,119)],2.2,.36),
          ([(-104,46,99),(-88,49,101),(-72,49,106)],2.,.34), ([(-122,24,69),(-104,32,66),(-84,39,71),(-68,41,80)],2.3,.34)]


def tube(m, rows, color, light, share_of, n=12, soft=0., ridges=0.):
    """A tapered tube through rows of (place, radius, along)."""
    points = [np.array(r[0],float) for r in rows]
    side = None
    p,c,f,along = [],[],[],[]
    for i,(at,radius,u) in enumerate(rows):
        d = points[min(i+1,len(points)-1)]-points[max(i-1,0)]
        d /= np.linalg.norm(d)
        if side is None:
            side = np.cross(d,(0.,0.,1.) if abs(d[2])<.9 else (0.,1.,0.))
        side = side-d*(side@d)
        side /= np.linalg.norm(side)
        up = np.cross(d,side)
        for k in range(n):
            a = tau*k/n
            r = radius*(1+ridges*.5*cos(a*5+.6))
            p.append(points[i]+side*(r*cos(a))+up*(r*sin(a)))
            c.append(color(u,a))
            along.append(u)
        if i:
            for k in range(n):
                q = (i-1)*n
                f.append((q+k,q+(k+1)%n,q+n+(k+1)%n,q+n+k))
    f.append(tuple(range((len(rows)-1)*n,len(rows)*n)))
    p,along = np.array(p),np.array(along)
    m.pour(p,np.array(c),finish_of(len(p),.42 if light==HORN else .5,soft,light),share_of(p,along),f)


def curve(root, bow, tip, u):
    a,b,c = [np.array(v,float) for v in (root,bow,tip)]
    return a*(1-u)**2+b*(2*u*(1-u))+c*u*u


def carried(share, tree, count):
    """Move with the hide at the root."""
    def of(p, along):
        i = tree.find(p[0])[1]
        return {k:np.full(len(p),v[i]) for k,v in share.items() if v[i]>.004}
    return of


def bones(m, share, tree):
    pick = Random(77)
    ivory,stain,keratin,ink = dye(IVORY),dye(STAIN),dye(KERATIN),dye(INK)
    for s,side in SIDES:
        for top,at,a,long,w,luck in TEETH:
            sign = -1. if top else 1.
            root = at*np.array((1,s,1))-np.array((0,0,sign*2.6))
            # They lean out a little and curve back into the mouth.
            out = np.array((-cos(a),s*sin(a),0.))
            size = long*pick.uniform(.88,1.1)
            bow = root+np.array((0,0,sign*size*.62))+out*(size*.17)
            tip = root+np.array((0,0,sign*(size+2.6)))-out*(size*.13)+np.array((size*.12,0,0))
            broken = pick.random()<.12 and long>8
            end = .8 if broken else 1.
            rows = []
            for i in range(10):
                u = i/9*end
                r = w*(1-u)**.72*(1-.1*sin(pi*u)) if not broken else w*(1-.72*u)*(.55 if i==9 else 1)
                rows.append((curve(root,bow,tip,u)+np.array((0,0,pick.uniform(-.2,.2) if broken and i==9 else 0)),max(r,.09),u))
            wear = pick.uniform(.75,1.05)
            def color(u, k, wear=wear, seed=pick.random()*9):
                t = min(1.,u*2.1)
                streak = .9+.1*sin(k*3+seed+4*u)
                return (stain*(1-t)+ivory*t)*wear*streak*(1-.12*max(0,u-.8)*5)
            bone = 'Head' if top else 'Chin'
            tube(m,rows,color,HORN,lambda p,_,bone=bone: {bone:np.ones(len(p))},n=10,ridges=.05)
        for root,bow,tip,w in HORNS:
            if s>0 and not root[1]:
                continue
            flip = np.array((1,s,1))
            rows = []
            worn = pick.uniform(.86,.97)
            for i in range(26):
                u = i/25*worn
                ring = .5+.5*sin(u*64+1.5*sin(u*17))
                rows.append((curve(np.array(root)*flip,np.array(bow)*flip,np.array(tip)*flip,u),
                             max(.25,w*(1-u)**.78*(1+.075*ring*(1-u))),u))
            def color(u, k, seed=pick.random()*9):
                ring = .5+.5*sin(u*64+1.5*sin(u*17))
                base = ink*(1-min(1,u*2.4))+keratin*min(1,u*2.4)
                base = base+(ivory*.62-base)*max(0,u-.55)*1.5
                return base*(.74+.34*ring+.1*sin(k*7+seed))
            tube(m,rows,color,HORN,carried(share,tree,len(rows)),n=14,ridges=.07)


def whiskers(m):
    for s,side in SIDES:
        path = [(-126,s*24,100),(-137,s*31,92),(-146,s*41,76),(-140,s*54,54),(-116,s*65,38),(-86,s*71,31),(-60,s*75,33),(-34,s*78,44),(-14,s*82,50)]
        a = np.array(path,float)
        rows = []
        for i in range(len(a)-1):
            for t in np.linspace(0,1,7,endpoint=False):
                w,x,y,z = a[max(0,i-1)],a[i],a[i+1],a[min(i+2,len(a)-1)]
                q = x+.5*t*((y-w)+t*((2*w-5*x+4*y-z)+t*(-w+3*x-3*y+z)))
                u = (i+t)/(len(a)-1)
                knot = 1+.05*sin(u*90)*(1-u)
                rows.append((q,max(.14,3.1*(1-u)**1.15*knot),u))
        slate,tide,belly = dye(SLATE),dye(TIDE),dye(BELLY)
        def color(u, k):
            under = .5-.5*sin(k)
            c = slate*(1-.5*under)+tide*(.5*under)
            return (c*(1-u*u)+belly*.7*u*u)*(.9+.12*sin(u*120))
        def share_of(p, u, side=side):
            head = 1-ramp(.04,.2,u)
            tip = ramp(.3,.52,u)
            end = ramp(.55,.8,u)
            return {'Head':head,'Barb'+side:(1-head)*(1-tip),'BarbTip'+side:(1-head)*tip*(1-end),'BarbEnd'+side:(1-head)*tip*end}
        tube(m,rows,color,0.,share_of,n=14,soft=.55)


def sail(m, bones_, rays, size=1., seed=1):
    """Fin rays with thin skin between them, torn at the edge."""
    pick = np.random.default_rng(seed)
    rays = [[np.array(q,float) for q in ray] for ray in rays]

    def along(ray, t):
        a,b,c = ray
        t = np.asarray(t)[...,None]
        return a*(1-t)**2+b*(2*t*(1-t))+c*t*t

    def share_of(t):
        if isinstance(bones_,tuple):
            k = ramp(.2,.75,t)
            return {bones_[0]:1-k,bones_[1]:k}
        return {bones_:np.ones(len(t))}

    skin,slate,pale,ink = dye(MEMBRANE),dye(SLATE),dye(BELLY),dye(INK)
    rows,columns = 34,20
    for gap,(a,b) in enumerate(zip(rays,rays[1:])):
        v = np.linspace(0,1,columns)
        # Drawn tight between the rays, frayed, and split in places.
        reach = .95-.2*np.sin(pi*v)**.8-.05*pick.random(columns)*np.sin(pi*v)**.3
        for _ in range(pick.integers(2,4)):
            c,wide,depth = pick.uniform(.12,.88),pick.uniform(.05,.12),pick.uniform(.12,.42)
            reach = np.minimum(reach,reach-depth*np.maximum(0,1-np.abs(v-c)/wide)**.7)
        t = np.linspace(0,1,rows)[:,None]*reach[None,:]
        p = along(a,t)*(1-v[None,:,None])+along(b,t)*v[None,:,None]
        normal = np.cross(along(a,np.array(.6))-along(a,np.array(.4)),along(b,np.array(.5))-along(a,np.array(.5)))
        normal /= np.linalg.norm(normal)
        billow = np.sin(pi*v)[None,:]*(1.6*t+.8*np.sin(9*t+gap))
        pleat = .5*np.sin(v*pi*7+1.5*t)[...]*np.sin(pi*v)[None,:]*t
        p = p+normal*(size*(billow+pleat))[...,None]
        edge_ = t/np.maximum(reach[None,:],.01)
        c = slate+(skin-slate)*ramp(0,.5,t)[...,None]
        c = c+(pale*.55-c)*(.5*ramp(.86,1.,edge_))[...,None]
        c = c*(.8+.4*noise(p,9.))[...,None]
        thin = .12+.88*ramp(.02,.55,t)
        f = []
        for i in range(rows-1):
            for j in range(columns-1):
                q = i*columns+j
                f.append((q,q+1,q+columns+1,q+columns))
        p = p.reshape(-1,3)
        m.pour(p,c.reshape(-1,3),finish_of(len(p),.5,.4,0.,thin.ravel()),share_of(t.ravel()),f,
               alpha=np.broadcast_to(v[None,:],t.shape).ravel())
    for i,ray in enumerate(rays):
        w = size*(3.7 if i==0 else 2.3)
        rows_ = []
        for t in np.linspace(-.04,1.,22):
            joint = 1+.06*sin(t*70)
            rows_.append((along(ray,np.array(t)),max(.12,w*(1-max(t,0))**.85*joint),max(0.,t)))
        def color(u, k):
            c = ink*(1-min(1,u*1.6))+slate*min(1,u*1.6)
            return c+(pale*.6-c)*max(0,u-.6)*1.6
        tube(m,rows_,color,0.,lambda p,u: share_of(u),n=10,soft=.3)


def fins(m):
    sail(m,'Crown',[
        [(-92,0,131),(-84,0,184),(-39,0,211)],
        [(-76,0,135),(-52,0,184),(-14,0,199)],
        [(-60,0,137),(-30,0,172),(8,0,180)],
        [(-44,0,139),(-12,0,158),(24,0,162)]
    ],1.1,2)
    sail(m,'Body',[
        [(-6,0,145),(20,0,190),(70,0,196)],
        [(10,0,146),(42,0,178),(82,0,180)],
        [(24,0,144),(60,0,165),(90,0,164)],
        [(38,0,142),(66,0,153),(94,0,149)]
    ],1.,3)
    sail(m,'Fluke1',[
        [(76,0,129),(100,0,157),(140,0,158)],
        [(85,0,126),(114,0,146),(143,0,144)],
        [(94,0,122),(122,0,134),(143,0,131)]
    ],.76,4)
    # Forked caudal fin. Two lobes make the breach read in silhouette.
    for s,h in ((1,1.),(-1,.86)):
        sail(m,'Fluke3',[
            [(151,4,105),(166,5,116+s*62*h),(228,4,116+s*96*h)],
            [(156,5,108),(178,6,116+s*52*h),(226,6,116+s*74*h)],
            [(161,6,112),(190,7,116+s*36*h),(222,7,116+s*51*h)],
            [(166,6,115),(195,8,116+s*21*h),(214,8,116+s*28*h)],
            [(170,7,117),(191,8,116+s*6*h),(203,8,117)]
        ],h,5+s)
    for s,side in SIDES:
        sail(m,('Fin'+side,'Fan'+side),[
            [(-36,s*40,84),(-10,s*86,34),(74,s*114,15)],
            [(-31,s*41,86),(4,s*82,45),(86,s*111,31)],
            [(-26,s*42,88),(16,s*76,55),(90,s*105,46)],
            [(-21,s*42,90),(24,s*70,63),(86,s*98,58)],
            [(-16,s*42,93),(28,s*63,72),(76,s*88,69)]
        ],1.15,9+s)


def eyes(m):
    """A ball with a lid above and below it, thick at the edge."""
    for s,side in SIDES:
        flip = np.array((1,s,1))
        along = np.array((cos(.3),0,sin(.3)))
        out = np.array((-.3,.94,.02))
        out -= along*(out@along)
        out /= np.linalg.norm(out)
        up = np.cross(along,out)
        up *= np.sign(up[2])
        rows,n = 36,56
        p,c,f = [],[],[]
        for i in range(rows+1):
            a = pi*.56*max(i/rows,.0005)
            for k in range(n):
                b = tau*k/n
                d = out*cos(a)+(along*cos(b)+up*sin(b))*sin(a)
                # The clear front stands out a little.
                r = EYE_SIZE*(1+.045*float(ramp(.62,.3,a)))
                p.append((EYE_AT+d*r)*flip)
                c.append(dye(0x2a7d86) if .16<a<.6 else dye(INK))
            if i:
                q = (i-1)*n
                for k in range(n):
                    e = (q+k,q+n+k,q+n+(k+1)%n,q+(k+1)%n)
                    f.append(e if s<0 else e[::-1])
        p = np.array(p)
        m.pour(p,np.array(c),finish_of(len(p),.3,0.,EYE),{'Eye'+side:np.ones(len(p))},f)
        for upper_ in (True,False):
            # From deep in the socket to the edge, round it and back in.
            start,end = (1.95,.50) if upper_ else (-1.95,-.62)
            profile = [(lerp(start,end,t),1.12+.05*sin(pi*t)+.05*float(ramp(.6,1.,t))) for t in np.linspace(0,1,22)]
            lip = .055 if upper_ else -.055
            profile += [(end-lip*.7,1.15),(end-lip*1.2,1.1),(end-lip*.9,1.05),(end+lip*1.5,1.035)]
            p,c,f = [],[],[]
            m_ = 44
            for i,(a,r) in enumerate(profile):
                for k in range(m_+1):
                    b = lerp(.03,pi-.03,k/m_)
                    # Softer at the corners.
                    lean = a if upper_ else a
                    d = along*cos(b)+(out*cos(lean)+up*sin(lean))*sin(b)
                    fold = .022*sin(a*17+.8*sin(b*3))*float(ramp(1.25,.75,abs(a)))
                    size = EYE_SIZE*(r+fold+.02*float(noise(np.array((a*30,b*14,s*9.)),2.)-.5))
                    q = EYE_AT+d*size
                    p.append(q*flip)
                    rim = i>=len(profile)-5
                    tone = dye(LIP)*(1.3 if rim else .5)+dye(MOSS)*((.2 if rim else 1.)*float(noise(q,3.)))
                    c.append(tone*(.75+.5*(fold>0)))
                if i:
                    for k in range(m_):
                        e0 = (i-1)*(m_+1)+k
                        e = (e0,e0+1,e0+m_+2,e0+m_+1)
                        f.append(e if (s>0)==upper_ else e[::-1])
            p = np.array(p)
            m.pour(p,np.array(c),finish_of(len(p),.4,.45),{('Lid' if upper_ else 'Eye')+side:np.ones(len(p))},f)


def barnacles(m, p, n, share, bare):
    """They settle where the water is slow: the muzzle, the brow, the jaw and the back."""
    pick = np.random.default_rng(5)
    shell,ink = dye(SHELL),dye(INK)
    homes = [((-126,8,122),9,9),((-104,31,128),7,8),((-80,40,70),10,12),((-112,-25,70),8,9),((-60,-36,133),11,12),
             ((-92,-38,131),6,6),((-20,30,143),13,13),((28,-34,133),13,12),((-44,-48,98),10,9),((-128,-16,112),5,5),((-8,48,70),12,9)]
    eye = np.linalg.norm(np.stack((p[:,0]-EYE_AT[0],np.abs(p[:,1])-EYE_AT[1],p[:,2]-EYE_AT[2]),-1),axis=1)
    for center,spread,count in homes:
        near = np.flatnonzero((np.linalg.norm(p-np.array(center,float),axis=1)<spread)&(bare<.4)&(eye>16))
        taken = []
        for i in pick.permutation(near):
            r = .75+1.35*pick.random()**2
            if any(np.linalg.norm(p[i]-q)<(r+e)*.9 for q,e in taken):
                continue
            taken.append((p[i],r))
            up = n[i]
            side = np.cross(up,(1.,0.,.2))
            side /= np.linalg.norm(side)
            over = np.cross(up,side)
            v,c,f = [],[],[]
            around,tall = 14,r*pick.uniform(.7,1.1)
            for j,(rr,h,tone) in enumerate(((1.25,-.5,.5),(1.05,.15,.72),(.78,.7,1.),(.55,1.,1.12),(.42,.92,.6),(.3,.35,.12))):
                for k in range(around):
                    a = tau*k/around
                    rib = 1+(.09 if k%2 else -.05)*(j<4)
                    v.append(p[i]+side*(r*rr*rib*cos(a))+over*(r*rr*rib*sin(a))+up*(tall*h))
                    c.append((shell if j<5 else ink)*tone*(1.05 if k%2 else .84))
                if j:
                    q = (j-1)*around
                    f += [(q+k,q+(k+1)%around,q+around+(k+1)%around,q+around+k) for k in range(around)]
            f.append(tuple(range(5*around,6*around)))
            v = np.array(v)
            m.pour(v,np.array(c),finish_of(len(v),.85,0.,HORN),{k:np.full(len(v),w[i]) for k,w in share.items() if w[i]>.004},f)
            if len(taken)>=count:
                break


def sculpt():
    m = Beast("StormLeviathan")
    rig(m)
    p,n,share,bare = hide(m)
    tree = KDTree(len(p))
    for i,q in enumerate(p):
        tree.insert(q,i)
    tree.balance()
    bones(m,share,tree)
    whiskers(m)
    fins(m)
    eyes(m)
    barnacles(m,p,n,share,bare)
    return m


def export():
    if not bpy.app.background:
        raise RuntimeError("Run Blender in a dedicated background process.")
    output = Path(__file__).resolve().parents[1] / 'Art' / 'Sculpt'
    output.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    scene.view_settings.view_transform = 'Standard'
    scene.render.engine = 'BLENDER_WORKBENCH'
    shade = scene.display.shading
    shade.color_type = 'VERTEX'
    shade.light = 'STUDIO'
    shade.studio_light = 'paint.sl'
    shade.show_specular_highlight = False
    shade.show_cavity = True
    shade.cavity_type = 'BOTH'
    shade.show_shadows = True
    model = sculpt()
    model.export(output,0)
    bpy.ops.wm.save_as_mainfile(filepath=str(output / (model.name+'.blend')),compress=True)


if __name__ == '__main__':
    export()
