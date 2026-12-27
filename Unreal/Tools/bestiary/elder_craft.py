"""Engraving, mineral inclusions and smoke for the elders and spirits.

All dimensions are centimetres in the existing skeleton's rest space.
Keep bright pigment down in the cuts and leave the raised planes matte.
"""
from math import pi, tau, cos, sin
from .skin import Coat, V, FRONT, UP, ACROSS, INK, IVORY, pigment
from .bloom import tint, satin
from .gouache import hue


def dye(a,b,t):
    """Blend both the paint and the finish. Emission is controlled separately."""
    f,g=pigment(a)[1],pigment(b)[1]
    u=round(min(1.,max(0.,t))*48)/48
    return (tint(hue(a),hue(b),u),)+tuple(v+(w-v)*u for v,w in zip(f[:3],g[:3]))


def glow(col,power=.44):
    return Coat('Rune', (hue(col),.74,.01,round(power*64)/64))


def plate(m,bone,center,profile,depth,body,edge,s,*,nick=.0,face=.88):
    """One closed relief with a carved face, rounded corners and a returned lip."""
    c=V(center)
    normal=ACROSS*s
    corners=[V((x,0,z)) for x,z in profile]
    if sum(x.cross(y).dot(normal) for x,y in zip(corners,corners[1:]+corners[:1]))<0:
        corners.reverse()
    border=[]
    for i,corner in enumerate(corners):
        prev,nxt=corners[i-1],corners[(i+1)%len(corners)]
        cut=.174+.093*sin(i*4.13)
        p=corner.lerp(prev,cut)
        q=corner.lerp(nxt,cut)
        border.extend((p,(p+2*corner+q)*.25,q))
    # Let the crest warm towards the light. The lower cut stays cool,
    # even for a gold or ivory rim against a bright sky.
    under=dye(body,INK,.36)
    rim=dye(body,edge,.68)
    width=len(border)
    rings=((.84,-.89,under,.59),(1.,-.41,under,.79),(.99,.03,body,.87),
           (.934,.26,rim,1.07),(.84,.42,edge,1.1),(.79,.49,body,.87),
           (.34,.81,dye(body,edge,.16),1.06))
    start=len(m.coords)
    for j,(radius,height,col,shade) in enumerate(rings):
        for i,d in enumerate(border):
            q=d.normalized()
            cut=nick*(.52*sin(i*1.41+q.x)+.38*cos(i*3.44+height))
            p=c+d*(radius*(1+cut))+normal*(depth*height)
            key=.92+.31*q.z-.11*q.x+.057*cos(2.3*i)+.061*sin(i+j*.7)
            m.vertex(p,col,bone,shade*key)
        if j:m.band(start+width*(j-1),width)
    pole=m.vertex(c+normal*(face*depth),dye(body,edge,.19),bone,1.21)
    back=m.vertex(c-normal*depth,under,bone,.59)
    last=start+(len(rings)-1)*width
    for i in range(width):
        j=(i+1)%width
        m.faces.append((pole,last+i,last+j))
        m.faces.append((back,start+j,start+i))


def collar(m,bone,a,b,r,metal,shadow,*,flare=.12,n=18):
    """Flared sleeve aligned with a moving elbow, wrist or socket."""
    a,b=V(a),V(b)
    d=(b-a).normalized()
    u=ACROSS if abs(d.dot(ACROSS))<.94 else UP
    v=d.cross(u).normalized()
    u=v.cross(d).normalized()
    copper=dye(metal,IVORY,.29)
    rings=((.0,.87,shadow),(.086,.994,metal),(.18,1.,copper),(.28,.958,metal),
           (.72,.958,metal),(.83,1.,copper),(.93,.995,metal),(1.,.89,shadow))
    first=len(m.coords)
    for j,(t,w,paint) in enumerate(rings):
        for i in range(n):
            angle=i*tau/n
            ray=u*cos(angle)+v*sin(angle)
            pt=a.lerp(b,t)+ray*(r*w*(1+flare*(t-.5)))
            m.vertex(pt,paint,bone,.92+.31*ray.z+.13*sin(angle*4+.37))
        if j:m.band(first+(j-1)*n,n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    last=first+n*(len(rings)-1)
    m.faces.append(tuple(range(last,last+n)))


def inset(m,bone,center,s,r,mount,jewel,*,sides=18):
    """Bezel, dark mortise and an enamel lens with an inset glint."""
    p=V(center)
    out=ACROSS*s
    inner=dye(mount,INK,.69)
    shoulder=dye(mount,IVORY,.24)
    first=len(m.coords)
    rings=((1.,-.38,inner),(.98,-.03,mount),(.88,.18,shoulder),(.71,.24,mount),
           (.64,.09,inner),(.54,.14,inner),(.49,.23,glow(jewel,.36)),
           (.37,.39,glow(jewel,.78)),(.17,.48,glow(dye(jewel,IVORY,.37),1.08)))
    for j,(radial,depth,colour) in enumerate(rings):
        for i in range(sides):
            a=tau*i/sides
            spoke=V((cos(a),0,-s*sin(a)))
            loc=p+(spoke*radial+out*depth)*r
            value=.91+.32*spoke.z-.161*spoke.x+.143*cos(6*a-.57)
            m.vertex(loc,colour,bone,value)
        if j:m.band(first+(j-1)*sides,sides)
    last=first+sides*(len(rings)-1)
    m.coat_since(first+6*sides, 'Crystal')
    m.faces.append(tuple(range(last,last+sides)))
    m.faces.append(tuple(reversed(range(first,first+sides))))


def jewel(m,bone,base,tip,width,base_color,tip_color):
    """Hewn crystal with long flutes, bevelled shoulders and a bright cap."""
    a,b=V(base),V(tip)
    axis=(b-a).normalized()
    u=FRONT if abs(axis.dot(FRONT))<.8 else UP
    v=axis.cross(u).normalized()
    u=v.cross(axis).normalized()
    phase=.081*a.x+.064*a.z
    steps=7
    limit=pigment(tip_color)[1][2]
    lo=dye(base_color,INK,.46)
    hi=dye(hue(tip_color),IVORY,.31)
    rings=((0.,.78,lo),(.18,1.,base_color),(.58,.81,dye(base_color,hue(tip_color),.21)),
           (.711,.74,dye(base_color,tip_color,.42)),(.732,.68,dye(base_color,tip_color,.63)),
           (.947,.133,tip_color),(1.,.016,hi))
    first=len(m.coords)
    for j,(t,r,col) in enumerate(rings):
        for i in range(steps):
            h=tau*i/steps+phase
            out=u*cos(h)+v*sin(h)
            side=u*(-sin(h))+v*cos(h)
            w=width*r*(1+.11*cos(3*h+.9))
            split=sin(3*h+1.93)*.082*sin(t*pi)
            for k in (-1,1):
                colour=dye(col,hi,.14 if k>0 and i%3==1 else .012)
                if limit>.29 and j>=4:
                    colour=glow(colour,.26+.19*(j-4))
                light=.88+.41*t+.17*out.z-.16*out.x+.19*sin(2*h)+.047*k
                m.vertex(a.lerp(b,t+split)+(out+side*k*.084)*w,colour,bone,light)
        if j:m.band(first+2*steps*(j-1),steps*2)
    last=first+2*steps*(len(rings)-1)
    m.coat_since(first, 'Ice' if m.substrate == 'Ice' else 'Crystal')
    m.faces.append(tuple(range(last,last+2*steps)))
    m.faces.append(tuple(reversed(range(first,first+2*steps))))


def lock(m,bone,points,radii,shadow,edge,*,axis=ACROSS,steps=4,n=12,bark=False,flame=False):
    """A swept lock of wood, braided metal or flame with a turning highlight."""
    start=len(m.coords)
    m.sweep(bone,points,radii,shadow,n,steps,axis)
    if bark or flame:
        m.coat_since(start, 'Rune' if flame else 'Bark')
    rows=(len(points)-1)*steps
    for i in range(rows+1):
        t=i/rows
        row=start+i*n
        center=sum(m.coords[row:row+n],V())/n
        for j in range(n):
            k=row+j
            a=tau*j/n
            off=m.coords[k]-center
            out=off.normalized()
            tangle=sin(3*a+t*3.71)+.48*cos(5*a-4*t)
            strand=cos((5 if bark else 3)*a+t*3.8+.71*cos(3*t+a))
            m.coords[k]=center+off*(1.+(.114 if bark else .06)*tangle+.046*strand)
            f=.17+.41*t+.16*strand+.16*out.z
            if flame:
                f=.14+.61*t+.27*strand+.16*tangle
            col=dye(shadow,edge,f)
            if flame:
                col=glow(col,.029+.34*t*t+.167*max(0.,strand))
            light=.87+.18*t+.22*out.z+.16*strand+.089*tangle
            rgb,finish=pigment(col)
            m.colors[4*k:4*k+3]=rgb*light
            m.finish[k]=finish


def gaze(m,head,center,s,glow_paint,scale=1.,lean=.28):
    """A lit almond-shaped recess, overhung by the brow on the head joint."""
    p=V(center)
    def at(x,y,z):return p+V((x,y*s,z+x*lean))*scale
    dark=satin(0x120e24,.79)
    light=dye(glow_paint,IVORY,.49)
    m.oval(head,p,(15*scale,6.8*scale,8*scale),dark,lean,19)
    m.oval(head,at(-2,4.7,.38),V((11.7,4.1,5.7))*scale,glow(glow_paint,.42),lean,18)
    m.oval(head,at(-4,7.1,.47),V((8.1,2.4,4.1))*scale,glow(glow_paint,.79),lean,16)
    m.oval(head,at(-5,9.16,.72),V((1.29,.86,3.86))*scale,glow(light,1.32),.09,12)
    m.sweep(head,[at(-13,2,.8),at(-5,7,5),at(7,6,7),at(16,1,6)],
            [1.8,2.3,3,.71],dark,10,3)
    m.sweep(head,[at(-14,1,-1),at(-7,6,-4.7),at(4,6,-6.1),at(12,3,-1)],
            [1.3,1.17,1.9,.37],dark,9,3)
