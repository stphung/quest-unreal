"""Loom vestments. Raised seams, articulated sun-brass and inset enamel.
The crown includes the same six lights as the arms of the Loom.
"""
from .skin import Textile, ACROSS, UP, FRONT, V, pi, sin, cos, tau
from .astral import bezel, meridian, metal, gleam
from .gouache import hue, stroke, fluted, scale
from .bloom import tint, satin, quilt, quill


def mantle(m,bone,q,b,c,d,radial,dye,dark,rim,light,accent):
    """Silk folds across the flare. Paint the turn of the hem on the cloth
    so that the gold tapers at the same point as the streaming tail."""
    path=(q,b,c,d)
    tangent=UP.cross(radial)
    lip=tint(hue(rim),0xffe6bd,.35)
    def strip(u,v):
        lateral=v*2-1
        mid=(q*(1-u)**3+b*3*u*(1-u)**2+c*3*u*u*(1-u)+d*u**3)
        radius=(1.08-u**2.7)*14.6
        fold=cos(lateral*pi*1.44)
        pt=mid+tangent*(lateral*radius)+radial*((10.+4.*fold)*(1.-u**2.7))
        h=abs(lateral)
        if h>.86 or (.8<u<.91 and abs(h-.03)<.67):
            paint=metal(lip if h>.98 else rim)
        elif abs(h-.375)<.05:
            paint=gleam(light,.22) if accent else metal(rim,.72)
        else:
            paint=Textile('Satin', satin(tint(dark,dye,.45+.43*fold+.1*sin(26*u+h*9))))
        return pt,paint,bone,(.65+.42*u+.16*fold)*(1.-.25*abs(lateral))
    quilt(m,17,16,strip)
    m.sweep(bone,path,[(9,14),(10,14),(7,9),.6],dark,14,4,radial)


def face(m,head,h,s,dye,dark,rim,light,source,unmaker):
    def at(x,y,z):return h+V((x,s*y,z))
    side=ACROSS*s
    edge=tint(hue(rim),0xffedb7,.6)
    bronze=tint(hue(rim),0x431631,.56)
    if source:
        m.materials.update({edge:'Gold', bronze:'Bronze'})
    glow=gleam(light,.9)
    # A dark orbital socket separates a white-hot eye from the visor.
    m.oval(head,at(-26,20,21),(14,8,11),satin(0x110f25,.72),.37,20)
    m.oval(head,at(-28,25,20.5),(11.1,5.,4.9),glow,.34,20)
    m.oval(head,at(-30,29,20.8),(7.2,2.,2.6),gleam(0xfffbde,1.68),.38,16)
    for j in range(3):
        z=j*9
        # Folded, third-piece guard inside the temple, not a solid horn.
        a=at(-12+6*j,23,25+z)
        b=at(25+8*j,40,41+z)
        c=at(59-j*4,26,55+j*13)
        stroke(m,head,a,b,c,13-j*2,dye if j!=1 else bronze,
               rim,side,bend=.83,leaf=True)
    for upper in (True,False):
        path=([at(-43,13,22),at(-21,30,30),at(2,34,41),at(46,39,71)]
              if upper else [at(-34,19,11),at(-11,27,12),at(16,32,21),at(52,45,43)])
        base=rim if upper or source else dye
        width=9.6 if upper else 8.3
        m.sweep(head,path,[2.5,width,10.,.38],metal(base,.73),16,6)
        p,q,t=path[0],path[1].lerp(path[2],.54),path[-1]
        stroke(m,head,p,q+side*14,t,width*1.31,base,edge,side,bend=.8,leaf=True)
        m.sweep(head,[p,q+side*12,t],[.54,1.9,.39],metal(edge),10,7)
        bead=path[1]+side*10.+UP*1.5
        m.oval(head,bead,(1.8,1.4,1.8),metal(edge),n=10)
    fluted(m,head,[at(-10,26,14),at(-8,28,1),at(-13,25,-16),at(-26,19,-34)],
           [7.,9.,5.,.21],dark,rim if unmaker else dye,n=16,steps=5,rings=3)
    bezel(m,head,at(0,38,32),7.3,7.1,rim,dark,light,s,n=10,aspect=1.32)
    if source or unmaker:
        # Carved channels of the central crown.
        for i in range(2):
            atx=-28+i*18
            path=[at(atx,14,49),at(atx+16,20,71),at(atx+33,11,89-7*i)]
            fluted(m,head,path,[7.3,6.8,.3],bronze,edge,n=14,steps=5,rings=2)
            m.sweep(head,[path[0]+side*6,path[1]+side*7,path[2]],
                    [1.16,1.44,.18],metal(rim),9,5)
    for i in range(2):
        a=at(-17+i*6,15,45)
        b=at(9+i*10,40,70)
        c=at(45+i*7,18,63)
        m.sweep(head,[a,b,c],[3.4,2.3,.16],metal(rim,.83),12,6)


def bracer(m,shoulder,fore,hand,a,b,c,s,dye,dark,rim,light):
    side=ACROSS*s
    edge=tint(hue(rim),0xffedbe,.49)
    p=a+side*22
    m.oval(shoulder,p,(22,8,22),dark,n=20)
    bezel(m,shoulder,a+side*27,20.,11.,rim,dark,light,s,n=16,aspect=1.04)
    for j in range(3):
        start=a+V((-19,14*s,19-j*12))
        bow=a+V((9,35*s,38-j*9))
        end=a+V((49,26*s,50-j*14))
        stroke(m,shoulder,start,bow,end,12.,dye if j!=1 else dark,rim,side,
               leaf=True,bend=.61)
        m.sweep(shoulder,[start,(start+bow*2+end)*.25+side*7,end],
                [.55,2.3,.23],metal(rim),10,5)
    d=(c-b).normalized()
    out=side.cross(d).normalized()
    for j in range(3):
        u=.13+.28*j
        root=b.lerp(c,u)-d*8
        m.sweep(fore,[root,root+d*5,root+d*17,root+d*22],[14+j,17+j,20+j,18+j],dye,20,3)
        m.sweep(fore,[root+d*12,root+d*15,root+d*17,root+d*18],
                [19+j,21+j,21+j,19+j],metal(rim),20,2)
        m.sweep(fore,[root+d*13,root+d*15],[21.3+j,21.3+j],metal(edge),20,1)
    # A split ridge on the outside of the vambrace.
    for j in (-1,1):
        path=[b+side*16,b.lerp(c,.55)+side*23+out*8*j,c+side*21+out*5*j]
        m.sweep(fore,path,[1.3,2.2,.52],metal(edge),10,4)
    bezel(m,fore,b.lerp(c,.59)+side*21,7.,4.,rim,dark,light,s,n=10,aspect=1.23)
    m.sweep(hand,[c,c+FRONT*8,c+FRONT*21,c+FRONT*26],
            [(14,10),(17,13),(18,12),(14,7)],metal(rim),20,4)
    for j in (-1,1):
        root=c+V((-12,s*11,-3+j*4))
        end=c+V((-30,14*s,4+j*5))
        m.sweep(hand,[root,root.lerp(end,.5)+side*7,end],
                [1.,1.8,.42],metal(edge),8,4)


def pinion(m,bone,b,c,d,s,dye,dark,rim,light):
    normal=ACROSS*s
    # Small plates divide the quills, with an individual colour for each
    # branch of the source ring. The fine tip follows the animated nib.
    stroke(m,bone,b,c,d,17.,dye,rim,normal,bend=.72,leaf=True)
    quill(m,bone,b+normal*9,c+normal*10,d,10.,dark,hue(light),normal)
    for i in (-1,1):
        a=b+normal*6+UP*6*i
        tip=d.lerp(c,.17)+UP*10*i
        stroke(m,bone,a,c+UP*12*i,tip,5.,dark,rim,normal,bend=.77)
    bezel(m,bone,b+normal*7,9.,5.,rim,dark,light,s,n=9)



def point(m,bone,root,axis,length,width,dye,dark,rim,light):
    """One double-edged point of the compass rose. Hammered brass surrounds
    a vein of opaque enamel. The centre line terminates in a cut stone."""
    o=root
    d=axis.normalized()
    n=ACROSS
    across=d.cross(n).normalized()
    n=across.cross(d).normalized()
    brass=metal(rim)
    pale=metal(tint(hue(rim),0xffefd5,.56))
    stain=metal(tint(dark,hue(rim),.51))
    profile=((-1.,0.,pale),(-.66,.2,brass),(-.37,.27,stain),(-.22,.37,pale),
             (0.,.45,gleam(light,.34)),(.22,.37,brass),(.37,.27,stain),
             (.66,.2,brass),(1.,0.,pale),(.73,-.17,brass),(.43,-.23,stain),
             (.29,-.29,pale),(.23,-.31,stain),(.12,-.34,satin(dye,.48)),
             (0.,-.4,gleam(light,.66)),(-.12,-.34,satin(dye,.48)),
             (-.23,-.31,stain),(-.29,-.29,pale),(-.43,-.23,stain),(-.73,-.17,brass))
    first=len(m.coords)
    rows=[(-.06,.23),(.14,.55),(.28,.92),(.31,1.16),(.39,.89),(.66,.43),(.91,.115),(1.,.011)]
    for i,(t,r) in enumerate(rows):
        for u,v,c in profile:
            p=o+d*t*length+(u*across+v*n)*r*width
            m.vertex(p,c,bone,.83+.24*t+.17*v-.22*u)
        if i:m.band(first+(i-1)*len(profile),len(profile))
    m.faces.append(tuple(reversed(range(first,first+len(profile)))))
    last=first+(len(rows)-1)*len(profile)
    m.faces.append(tuple(range(last,last+len(profile))))
    if length>34:
        bezel(m,bone,o+d*.31*length-n*width*.34,width*.42,width*.32,
              rim,dark,light,n=10)


def clockface(m,key,p,dye,dark,rim,light):
    for i in range(12):
        phase=i*tau/12
        n=UP*cos(phase)+ACROSS*sin(phase)
        a=p+FRONT*35+n*24
        b=p+FRONT*33+n*51
        c=p-FRONT*10+n*45
        scale(m,key,a,c,n,13.,dark,dye,ridge=15.6,rows=8,arc=.26)
        m.sweep(key,[a,b,c],[.24,2.04,.62],metal(rim),9,6)
    for s in (-1,1):
        o=p+s*ACROSS*51
        for i in range(8):
            phase=i*tau/8.
            n=FRONT*cos(phase)+UP*sin(phase)
            point(m,key,o+n*9,n,37. if i%2==0 else 27.,7.,
                  dye,dark,rim,light)
        bezel(m,key,o,16.,12.,rim,dark,light,s,n=14)
