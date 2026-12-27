"""Sculpted tufts, ridged chitin, iris and enamel for the Act I cast.

Shapes are authored on the same bone or skin weights as their base.
The tinted facets are local value planes, lit again by the stage lights.
"""
from .skin import Coat, V, UP, FRONT, ACROSS, INK, IVORY, pi, cos, sin, tau
from .bloom import quilt, satin, tint


def hue(col):
    return col[0] if isinstance(col,tuple) else col


def stroke(m,bone,a,b,c,width,base,edge,normal,*,bend=.45,leaf=False,n=8):
    """A tapered, undercut lock with a curved ridge and a turned lip."""
    a,b,c=map(V,(a,b,c))
    normal=V(normal).normalized()
    role = m.material(base)
    base,edge=hue(base),hue(edge)
    # Closed perimeter. An outward-facing ridge and a soft shadow return.
    profile=((-1,.0),(-.86,.24),(-.36,.62),(-.08,.94),(.13,.79),
             (.77,.38),(1.,.06),(.81,-.24),(.14,-.54),(-.58,-.31))
    first=len(m.coords)
    for i in range(n+1):
        t=i/n
        r=width*(.013+sin(pi*(.087+.913*t))**(.73 if leaf else .86))*(1.13-.46*t)
        p=a*(1-t)**2+2*b*(1-t)*t+c*t*t
        tangent=(b-a).lerp(c-b,t).normalized()
        side=tangent.cross(normal).normalized()
        out=side.cross(tangent).normalized()
        for j,(x,y) in enumerate(profile):
            pt=p+side*(x*r)+out*(y*r*bend)
            lip=(.72 if leaf else .34) if j in (0,1) else 0.
            dye=tint(base,edge,min(1.,.12+.36*t*t+.24*(j==3)+lip))
            light=(.62+.49*t)*(.86+.31*y+.072*cos(j*3.7+t*4))
            m.vertex(pt,Coat(role, satin(dye,.73 if leaf else .87)),bone,light)
        if i:
            m.band(first+(i-1)*len(profile),len(profile))
    m.faces.append(tuple(reversed(range(first,first+len(profile)))))
    last=first+n*len(profile)
    m.faces.append(tuple(range(last,last+len(profile))))


def scale(m,bone,root,tip,normal,width,base,lip,*,ridge=3.8,rows=6,arc=.34,rough=.63):
    """Broad bevel, slim inset, soft point. A shell shingle or brow plate."""
    role = m.material(base)
    a,b=V(root),V(tip)
    normal=V(normal).normalized()
    across=(b-a).normalized().cross(normal).normalized()
    normal=across.cross((b-a).normalized()).normalized()
    def surface(t,v):
        w=width*(.018+sin(pi*(.04+.96*t))**.61)*(1.31-.73*t)
        x=v*2.-1.
        y=(.52+.48*cos(x*pi*.88))**.67
        pt=a.lerp(b,t)+across*x*w+normal*(ridge*(.28+.72*y)*sin(t*pi)**.71-arc*x*x*w)
        fleck=.29*max(0,1.-abs(x)*5)+.22*t+.55*(v in (0,1) or t>.91)
        mat=tint(hue(base),hue(lip),fleck)
        return pt,Coat(role, satin(mat,rough)),bone,.6+.52*t+.23*(1.-abs(x))
    quilt(m,rows,8,surface)


def fluted(m,bone,points,radii,base,tip,*,n=15,steps=4,rings=4,rough=.61):
    """Tapered relief in horn, teeth and branching antler tips."""
    first=len(m.coords)
    m.sweep(bone,points,radii,base,n=n,steps=steps)
    count=(len(points)-1)*steps
    for i in range(count+1):
        t=i/count
        start=first+i*n
        center=sum(m.coords[start:start+n],V())/n
        for j in range(n):
            k=start+j
            angle=j*tau/n
            flute=.54*sin(5*angle-t)+.21*sin(3*angle+t)+.14*sin(8*angle+4*t)
            line=max(0.,cos(t*tau*rings+.4*sin(angle)))**5 * (1-t)**.78
            v=m.coords[k]-center
            m.coords[k]=center+v*(1+.063*flute+.048*line)
            rgb=tint(hue(base),hue(tip),min(1,.05+.86*t**1.32+.073*flute))
            factor=(.83+.21*t+.19*flute-.35*line+.22*v.normalized().z)
            m.colors[k*4:k*4+3]=[factor*(((rgb>>shift)&255)/255.)**2.2 for shift in (16,8,0)]
            m.finish[k]=(rough+.038*line,.01,.004,.21)


def glass_eye(m,bone,origin,s,iris,size=1.,*,angle=.22,slit=True):
    """Slanted socket, dark limbus, graduated iris, pupil and pinpoint glint."""
    p=V(origin)
    def spot(dx,dy,dz,wx,wy,wz,col,n=16,tilt=angle):
        m.oval(bone,p+size*V((dx,dy*s,dz)),size*V((wx,wy,wz)),col,tilt,n)
    col=hue(iris)
    spot(0,0,0,13.9,5.8,9.5,satin(0x181626,.81),22)
    first = len(m.coords)
    spot(-1,3.1,.14,11.8,4.2,6.6,satin(tint(col,0x30132b,.52),.47),20)
    spot(-1.7,4.36,0,9.8,4.5,5.8,(col,.43,.01,.31),22)
    spot(-3.1,6.92,-.36,6.8,2.15,4.53,(tint(col,0xfff6cc,.38),.32,.01,.48),20)
    spot(-3.78,8.62,.2,1.46 if slit else 3.49,1.1,4.44 if slit else 3.53,
         (0x1a1523,.31,0.,.01),n=16,tilt=.11)
    spot(-6.06,9.18,2.09,1.63,.62,1.42,(0xfff3de,.29,.02,.91),n=12)
    spot(-1.87,9.19,-2.1,.62,.43,.53,(0xffd89e,.3,0.,.6),n=9)
    m.coat_since(first, 'Crystal')
    # One ridge and one short lower lash, shaped to cover the orbit.
    def at(x,y,z):
        return p+V((x,y*s,z))*size
    m.sweep(bone,[at(-13,2,-1),at(-6,6,4.7),at(5,6,7.3),at(14,2,7.8)],
            [.51*size,1.9*size,2.63*size,.23],0x211823,n=10,steps=3)
    m.sweep(bone,[at(-11,3,-4),at(-4,5,-6.1),at(6,4,-4.2)],
            [.28,1.06*size,.2],0x6f4439,n=9,steps=3)
