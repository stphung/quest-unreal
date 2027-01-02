"""Flower Serpent. Remeshed around the existing collision and strike marks.

Every plate of the skin is sampled on the same moving section as its
underlying vertebrae. In particular a plate can straddle a bend without
being rigidly pegged to just one side. Centimetres, forward along -X.
"""
from math import pi, tau, sin, cos
from mathutils import Vector as V
from .skin import ACROSS, UP, FRONT, SIDES, blend, INK


def curve(points,t):
    """Centrally differenced Hermite spans, clamped at the ends."""
    t=max(0,min(len(points)-1,t))
    i=min(int(t),len(points)-2)
    d=t-i
    x,y,z,w=points[max(i-1,0)],points[i],points[i+1],points[min(i+2,len(points)-1)]
    return y+.5*d*(z-x+d*(2*x-5*y+4*z-w+d*(-x+3*y-3*z+w)))


def tint(a,b,t):
    t=max(0,min(1,t))
    return sum(round((1-t)*(a>>n&255)+t*(b>>n&255)) << n for n in (0,8,16))


def satin(code,rough=.68):
    return (code,rough,0.,.004)


def quilt(m,rows,cols,evaluate,reverse=False):
    """A shaped panel. evaluate returns position, dye, weights and local shade."""
    for i in range(rows+1):
        for j in range(cols+1):
            v=m.vertex(*evaluate(i/rows,j/cols))
            if i and j:
                ids=(v-cols-2,v-cols-1,v,v-1)
                m.faces.append(tuple(reversed(ids)) if reverse else ids)


def quill(m,anchor,start,bend,tip,width,base,edge,axis=ACROSS):
    """Fluted crescent. A central vein and bright turned edges catch the sun."""
    p,q,r=map(V,(start,bend,tip))
    def cut(t,s):
        a=s*2-1
        breadth=width*(.01+sin(pi*(.04+.96*t))**.81)*(1.28-.63*t)
        side=((q-p).lerp(r-q,t)).normalized().cross(axis).normalized()
        centre=p*(1-t)**2+q*(2*t*(1-t))+r*t*t
        lift=breadth*(.06+.28*(1-abs(a))+.105*cos(a*5)+.16*abs(a)**8)
        point=centre+side*(a*breadth)+axis*lift
        fold=1. if abs(a)>.905 else .4 if abs(a)>.75 else .09
        dye=tint(base,edge,max(fold,.7*t*t))
        return point,satin(dye,.75),anchor,(.62+.53*t)*(1.2-.23*abs(a)+.16*cos(a*8+t))
    quilt(m,16,10,cut)
    m.sweep(anchor,[p,(p+2*q+r)*.25+axis*width*.416,r],
            [width*.17,width*.095,.23],satin(edge),n=9,steps=7)


def viper(m,kind='grass'):
    m.substrate = 'Scales'
    magma=kind=='magma'
    # The scales hold the dark silhouette. The pale underside opens toward Rowan.
    night,body,mid,tip,belly,lip,petal,vein,iris=(
        (0x291734,0x682335,0x9b3333,0xe45c34,0xcb7641,0xfbbf65,0x922044,0xffac3c,0xff6130)
        if magma else
        (0x0b2637,0x145255,0x19766a,0x51ac7c,0xb88949,0xffdb86,0x9f3453,0xffab54,0xffab17))
    ivory=satin(0xffe1a2,.46)
    root=m.bone('Body',(47,0,29),(10,0,30),'Root')
    neck=[(10,0,26),(-18,5,31),(-21,12,51),(1,9,77),(14,4,101),(4,0,124),(-18,0,133),(-37,0,130)]
    tail=[neck[0],(48,0,26),(83,-12,26),(107,-33,24),(89,-56,20),(43,-60,15),
          (16,-45,11),(-19,-55,11),(-36,-60,23)]
    coils=[]
    for i,(a,b) in enumerate(zip(neck,neck[1:])):
        coils.append(m.bone('Coil'+str(i),a,b,coils[-1] if coils else root))
    curls=[root]
    for i,(a,b) in enumerate(zip(tail[1:],tail[2:])):
        curls.append(m.bone('Curl'+str(i),a,b,curls[-1]))
    # A wider turn at the back avoids the join of two separate tubes. The
    # breast narrows under the spread hood so the head reads during a bite.
    path=list(map(V,[(-49,-63,36),(-28,-60,14),(5,-55,10.5),(42,-62,14),(85,-66,19),
                     (108,-37,22),(87,-6,24),(48,0,25),(9,1,25),(-16,5,33),
                     (-19,10,54),(1,9,77),(14,4,101),(4,0,123),(-18,0,133),(-38,0,130)]))
    spans=list(map(V,[(.82,.82),(6,6),(11,10.5),(15,14),(21,18.5),(24,21),(26,24),(27,25),
                      (26,25),(23,20),(20,16),(21,17),(24,18),(27,16),(23,16),(19,15)]))
    weights=curls[::-1]+coils+[coils[-1]]
    def frame(t):
        t=min(max(t,0.),15.)
        i=min(int(t),14)
        a,b=weights[i:i+2]
        weight=a if a==b else blend(a,b,t-i)
        d=(curve(path,t+.02)-curve(path,t-.02)).normalized()
        across=d.cross(UP) if t<7.6 else ACROSS.copy()
        ventral=d.cross(across).normalized()
        across=ventral.cross(d)
        size=curve(spans,t)
        return curve(path,t),across*size.x,ventral*size.y,weight
    def point(section,a,lift=0):
        centre,side,bottom,weight=section
        offset=side*sin(a)+bottom*cos(a)
        norm=offset.normalized()
        return centre+offset+lift*norm, norm, weight
    # A band of varnished diamonds runs down the spine between tulip scales.
    rings=44
    flanks={coils[3]:'Flank3',coils[4]:'Flank4'}
    for i in range(15*7+1):
        sec=frame(i/7)
        start=len(m.coords)
        for j in range(rings):
            a=j*tau/rings
            p,n,w=point(sec,a)
            colour=tint(night,body,.28+.56*cos(a))
            if cos(a)>.65: colour=tint(0x674132,belly,.39)
            m.vertex(p,satin(colour),w,.79+.17*n.z)
        # At each joint the ring belongs entirely to that coil. Mark its
        # near side on the skin itself, at three quarters of a turn.
        if i%7==0 and weights[i//7] in flanks:
            coil=weights[i//7]
            m.pivot(flanks[coil],m.coords[start+3*rings//4],coil)
        if i:
            for j in range(rings):
                v=start+j
                k=start+(j+1)%rings
                m.faces.append((v-rings,v,k,k-rings))
    m.faces.append(tuple(range(rings)))
    m.faces.append(tuple(reversed(range(start,start+rings))))
    # Dark recesses between the scales are the largely hidden base mesh.
    # Use shorter overlapping scales on high compression bends.
    intervals=[1,3,3,4,4,4,4,4,3,3,3,3,3,3,2]
    for i,count in enumerate(intervals):
        for j in range(count):
            k=sum(intervals[:i])+j
            t=i+(j+.5)/count
            spread=min(1,t*.78)
            def belly_ring(u,v):
                side=2*v-1
                h=(t+(u-.5+.14*side*side)/count)
                p,n,w=point(frame(h),side*.84,(.35+.93*sin(pi*u))*spread)
                dye=tint(belly,lip,.21+.7*(1-abs(side))+.08*sin(k*.6))
                return p,satin(dye),w,.51+.43*u+.28*sin(pi*u)+.14*n.z
            quilt(m,3,8,belly_ring,True)
            for col in range(11):
                centre=pi+(col-5)*.432
                axis=abs(col-5)
                marked=(k+axis)%6
                tone=tint(body,mid,.1 if marked in (0,1) else .74)
                tone=tint(tone,tip,.39 if axis>2 and marked in (2,3) else .15)
                if axis==0: tone=tint(night,body,.48)
                if axis==3 and marked==1 or axis==1 and marked==0:
                    tone=belly
                if axis==5:
                    tone=tint(mid,belly,.91 if marked>=5 else .19)
                def scale(u,v):
                    a=2*v-1
                    off=(u-.5)*1.22+.28*(col%2)+abs(a)*.43*(1-u)**2-.043*axis
                    section=frame(t+off/count)
                    angle=centre+a*.26*(.83+.32*sin(pi*u))
                    rise=(.32+1.28*sin(pi*u)**.6+1.03*(1-u))*(1-.74*abs(a)**2)
                    p,n,w=point(section,angle,rise*spread)
                    code=tint(tone,lip if tone==belly else tip,.50*(1-u)**3)
                    light=.54+.41*(1-u)+.27*(1-abs(a))+.12*n.z+.07*cos(k*2.36+axis)
                    return p,satin(code,.61),w,light
                quilt(m,4,4,scale,True)
    # The same hinge, strike point and reach as the old rig, with an inset
    # mouth. Fangs emerge from the forward gum, never from the tongue.
    h=V(neck[-1])
    def p(x,z,y=0):return h+V((x,y,z))
    head=m.bone('Head',h,p(-45,8),coils[-1])
    lower=m.bone('Chin',p(-7,-7),p(-55,-18),head)
    m.pivot('Impact',p(-59,-9,-16),head)
    tongue=m.bone('Tongue',p(-48,-10),p(-77,-11),lower)
    # Loft from the neck to the nose. Top and bottom have independently
    # curved profiles, with a flat mouth floor rather than an ellipsoid.
    def jaw(bone,section,top,bottom,edge):
        data=list(map(V,section))
        n=48
        origin=len(m.coords)
        for i in range((len(data)-1)*4+1):
            x,width,lo,hi=curve(data,i*.25)
            start=len(m.coords)
            for j in range(n):
                a=j*tau/n
                signed=sin(a)
                r=(1-signed)*.5
                z=lo+(hi-lo)*r**1.14
                y=width*cos(a)*(1+.075*signed-.33*min(0,signed)**2)
                dye=tint(bottom,top,min(1,r*2))
                if .075<r<.19:dye=edge
                m.vertex(p(x,z,y),satin(dye),bone,.71+.42*r+.1*cos(4*a+x*.13))
            if i:m.band(start-n,n)
        m.faces.append(tuple(reversed(range(origin,origin+n))))
        m.faces.append(tuple(range(start,start+n)))
    jaw(head,[(19,9,-6,12),(7,23,-10,21),(-8,34,-10,26),(-27,30,-7,24),
              (-44,24,-5,16),(-57,17,-6,12),(-64,11,-6,9),(-66,3,-4,4)],
        mid,night,belly)
    jaw(lower,[(0,11,-13,-3),(-12,24,-17,-4),(-33,23,-24,-10),(-53,16,-21,-12),(-61,6,-17,-12)],
        0x622339,belly,lip)
    m.oval(head,p(-34,-5),(29,22,3.3),0x351426,.034,24)
    m.oval(lower,p(-35,-11),(24,19,4.3),0x7f263f,-.088,24)
    m.sweep(tongue,[p(-39,-11),p(-55,-12),p(-74,-11),p(-80,-10.6)],
            [(3.9,1.5),(2.6,1.3),(1.8,.87),(1.25,.72)],satin(0xcf4352),12,5)
    for s,side in SIDES:
        m.horn(tongue,p(-77,-10.9),p(-87,-10,s*2),p(-95,-12,s*6),1.12,0xdf5350,10)
        m.sweep(head,[p(-57,-5,13*s),p(-50,-4,19*s),p(-38,-4,24*s),p(-18,-8,29*s),
                      p(-5,-7,31*s)],[1.2,2.5,2.1,2.3,.4],satin(lip),13,4)
        m.sweep(lower,[p(-60,-15,6*s),p(-47,-16,18*s),p(-32,-15,23*s),
                       p(-18,-12,24*s),p(-8,-9,21*s)],[1,2,2.2,2,.3],satin(lip),12,4)
        for i in range(4):
            x=-46+6.3*i
            y=s*(18+i*1.7)
            m.horn(head,p(x,-4,y),p(x,-9,y),p(x+2,-13+.5*i,y),2.06,ivory,10)
            m.horn(lower,p(x+1,-16,y*.85),p(x,-12,y*.85),p(x+3,-10,y*.86),1.65,ivory)
        m.oval(head,p(-52,-4,15*s),(6,5,4.6),satin(0xdcb677),.1,18)
        m.sweep(head,[p(-52,-4,s*15),p(-55,-10,s*17),p(-55,-18,s*18),p(-50,-28,s*16)],
                [4.7,4,2.6,.22],ivory,18,5)
        # Nostril rim, heat pits, angular brow and recessed amber iris.
        m.oval(head,p(-58,6,14*s),(4.4,2.2,3.0),satin(tip),.46,16)
        m.oval(head,p(-59,6,15.9*s),(3.27,1.35,1.7),night,.48,16)
        for i in range(3):
            m.oval(head,p(-51+5*i,1,20*s+s*1.65*i),(1.3,1.13,1.73),night,.22,12)
        m.sweep(head,[p(-49,6,20*s),p(-32,3,27*s),p(-14,3,33*s),p(5,13,30*s),p(14,19,24*s)],
                [1.4,(3.2,3.8),(3.6,5.5),3,1.3],satin(night),16,4)
        first = len(m.coords)
        m.oval(head,p(-29,10,s*28),(12.7,4.5,8.6),night,.26,28)
        m.oval(head,p(-30,10,s*31),(7.9,3,6.52),(iris,.32,.03,.48),.25,26)
        m.oval(head,p(-32,10,s*33.6),(1.7,1,6.15),0x130f20,.08,18)
        m.oval(head,p(-34,11.6,s*34.2),(1.3,.66,1.15),(0xfff5bd,.26,0.,1.55),.07,14)
        m.coat_since(first, 'Crystal')
        m.sweep(head,[p(-47,8,21*s),p(-36,14,29*s),p(-24,17,32*s),p(-7,24,30*s),p(14,40,26*s)],
                [1.7,(5,4.8),(6,5),(7,7),.26],satin(body),17,5)
        m.sweep(head,[p(-42,13,29*s),p(-31,16,35.1*s),p(-16,20,37.7*s),p(-2,26,35*s),p(13.8,39.7,26.1*s)],
                [.38,1.55,1.84,1.57,.25],satin(lip),11,5)
        # Gold lacing follows the orbital fold. A second, finer ray of light
        # underneath the eye separates the jaw hinge from its dark orbit.
        m.sweep(head,[p(-34,3.5,30*s),p(-26,1,32*s),p(-13,1,35.9*s),p(1,6,34*s)],
                [.37,.93,1.36,.18],satin(tip),9,5)
        m.sweep(head,[p(-48,5,21*s),p(-42,9.6,26*s),p(-32,15.3,30*s),
                      p(-22,20.3,28*s),p(-4,30,25*s)],
                [.42,1.38,1.6,1.93,.25],satin(tip),9,5)
        for i in range(4):
            m.oval(head,p(-11+3*i,12-2*i,s*(32.7+i*.28)),
                   (2.+i*.24,1.17,1.2),satin(lip),.5,10)
        # Flaring petals are part of the living hood, not a row of beads.
        for j,(x,z,w) in enumerate([(26,58,11),(46,43,14),(51,22,14),(51,4,11)]):
            root=p(-10+3*j,23-j*6,(17+4*j)*s)
            quill(m,head,root,p(13+5*j,46-7*j,(38+4*j)*s),
                  p(x,z,(36+j*7)*s),w,petal if j<3 else body,vein,ACROSS*s)
        for j in range(3):
            m.horn(head,p(-11,11-j*6,(29-j)*s),p(1,17-j*6,(35-j)*s),
                   p(16+6*j,25-j*9,(32+j)*s),5.3-j*.44,satin(tip),14)
    # Matte pine-green shields run in a single broken row up the nose.
    for i,(x,z,w) in enumerate([(-52,13.2,5.2),(-44,15.8,7.2),(-35,20.8,8.),(-25,24,10.),(-13,26.,11.5),(-1,25.,10.)]):
        m.oval(head,p(x,z),(6.5,w,1.8+.32*i),satin(mid if i%2 else tint(mid,tip,.34)),.46-.048*i,18)
        if i in (3,4,5):
            m.horn(head,p(x,z+1),p(x+3,z+6+i*.5),p(x+12+i*.54,z+8+i),3.1,satin(tip),13)
    for i in range(3):
        a=V(neck[5-i])
        quill(m,coils[5-i],a+V((11,0,3)),a+V((32,1,16)),a+V((52-7*i,1,2-4*i)),
              12-2*i,petal if i==0 else body,vein)
    # A closed bud continues the flower motif at the end of the rattle.
    for s,_ in SIDES:
        quill(m,curls[-1],path[1],V((-46,4*s-61,23)),V((-51,4*s-63,48)),6.9,petal,vein,ACROSS*s)
    m.horn(curls[-1],path[1],path[0],(-47,-63,45),4.2,satin(lip),12)
