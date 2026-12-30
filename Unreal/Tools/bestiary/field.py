"""Sculpt with distance fields. A shape is a function that is below zero inside.

Shapes flow into each other with join and bite into each other with cut. nets()
turns one into quads, and Cast puts those on a rig many at a time. Everything is
in centimeters and comes out the same on every run.
"""
from math import cos, sin, tau

import numpy as np

from .skin import Skin, V, pigment
from .varnish import coat_hide

# The light channel also tells the hide material what a part is made of.
HORN = -2.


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


class Cast(Skin):
    """A figure whose surface arrives in whole arrays."""
    def pour(self, p, color, finish, share, faces, alpha=None):
        """Add many vertices at once. Finish is rough, soft, light and thin."""
        first = len(self.coords)
        self.coords.extend(V(q) for q in p.tolist())
        alpha = np.ones(len(p)) if alpha is None else alpha
        self.colors.extend(np.concatenate((np.maximum(color,0),alpha[:,None]),1).ravel().tolist())
        self.finish.extend(map(tuple,finish.tolist()))
        self.roles.extend('Horn' if light==HORN else 'Skin' for light in finish[:,2].tolist())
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

    def coat(self, data, color):
        coat_hide(data, color, self.colors, self.finish, self.roles)


def finish_of(count, rough=.6, soft=0., light=0., thin=0.):
    return np.stack([np.broadcast_to(np.asarray(v,float),count) for v in (rough,soft,light,thin)],-1)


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
