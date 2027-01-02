"""Turned brass, folded silk and cut stones for the late Loom families.

Cross sections are deliberately broad in the XZ plane, where the player
can see the articulated reed, mask and selvedges against one another.
"""
from math import cos, sin, pi, tau

from fabrics import Fabric

from .skin import Coat, Textile, V, UP, FRONT, ACROSS, SIDES, INK, blend
from .bloom import curve, tint
from .gouache import hue


def metal(color):
    return Coat('Bronze', (hue(color),.53,.48,.036))


def edge(color):
    return Coat('Gold', (tint(hue(color),0xfff1d1,.46),.44,.57,.08))


def enamel(color):
    return Coat('Crystal', (hue(color),.68,.19,.015))


def shade(color, ink, t):
    return tint(hue(color),hue(ink),t)


def lamp(color, strength=.38):
    return Coat('Rune', (hue(color),.43,.05,strength))


def close(m, start, count):
    m.faces.append(tuple(reversed(range(start,start+count))))
    m.faces.append(tuple(range(len(m.coords)-count,len(m.coords))))


def wheel(m, key, anchor, axis, rows, sides=20):
    """Lathe sections of (height, radius, material, wash) in cm."""
    axis=axis.normalized()
    x=FRONT if abs(axis.x)<.91 else UP
    y=axis.cross(x).normalized()
    x=y.cross(axis)
    start=len(m.coords)
    for i,(z,r,mat,light) in enumerate(rows):
        for j in range(sides):
            t=tau*j/sides
            spoke=x*cos(t)+y*sin(t)
            gleam=.93+.24*spoke.z+.068*sin(5*t+.2*i)+.041*cos(9*t)
            m.vertex(anchor+axis*z+spoke*r,mat,key,light*gleam)
        if i:m.band(start+(i-1)*sides,sides)
    close(m,start,sides)


def bezel(m,key,o,s,shape,base,trim,depth,raise_by=2.1):
    """Emboss a bezel around a shield, brow or jewel with a blackened return."""
    ring=list(shape)
    area=sum(x*b-z*a for (x,z),(a,b) in zip(ring,ring[1:]+ring[:1]))
    if area*s>0:ring.reverse()
    first=len(m.coords)
    n=len(ring)
    hi=max(abs(z) for _,z in ring)
    for i,(r,y,mat,value) in enumerate((
            (.88,-depth,base,.43),(1.,-.73,trim,.62),(.96,.41,edge(trim),1.12),
            (.82,.84,trim,.91),(.77,.64,base,.63))):
        for x,z in ring:
            m.vertex(o+V((x*r,y*s,z*r)),mat,key,value*(.94+.31*z/hi))
        if i:m.band(first+n*(i-1),n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    center=m.vertex(o+ACROSS*s*raise_by,base,key,1.18)
    for i in range(n):
        a=first+4*n
        m.faces.append((a+i,a+(i+1)%n,center))


def stone(m,key,o,s,w,h,fire,rim):
    """A separate table and alternating cut facets inside the brass seat."""
    outline=[(-w,0),(-.36*w,-.74*h),(0,-h),(.36*w,-.74*h),(w,0),(.28*w,.81*h),
             (0,h),(-.28*w,.81*h)]
    bezel(m,key,o,s,outline,enamel(INK),rim,w*.44,1.1)
    prism=[(-.75*w,0),(0,-.77*h),(.75*w,0),(0,.77*h)]
    if s>0:prism.reverse()
    peak=o+V((-.15*w,s*(1.8+w*.53),h*.19))
    for j,((x,z),(a,b)) in enumerate(zip(prism,prism[1:]+prism[:1])):
        start=len(m.coords)
        value=(1.26 if z+b>0 else .47)*(.69 if x+a>0 else 1.04)
        shade_cut=shade(INK,fire,min(1.,value))
        if value>1.:shade_cut=shade(shade_cut,0xfff1dc,.47)
        dye=lamp(shade_cut,.37 if value<.81 else .85)
        m.vertex(o+V((x,s*.93,z)),dye,key,.72)
        m.vertex(o+V((a,s*.93,b)),dye,key,.89)
        m.vertex(peak,lamp(shade(dye,fire,.36),.66),key,1.61)
        m.faces.append((start,start+1,start+2))


def jewel_bearing(m,key,o,s,r,colors,major=False):
    hue,dark,trim,fire=colors
    out=ACROSS*s
    wheel(m,key,o,out,[(-.37*r,.93*r,enamel(dark),.6),
                        (-.18*r,1.04*r,trim,.64),(0,r,edge(trim),1.12),
                        (.08*r,.82*r,trim,.9),(.1*r,.77*r,enamel(dark),.59),
                        (.17*r,.74*r,enamel(hue),1.03),(.27*r,.45*r,enamel(dark),.51)],20 if major else 12)
    if major:
        for j in range(6):
            a=(j+.5)*tau/6
            radial=UP*cos(a)+FRONT*sin(a)
            side=radial.cross(out)
            A=o+out*(.14*r)+radial*(.38*r)
            B=o+out*(.17*r)+radial*(.91*r)
            dart(m,key,A,A.lerp(B,.61)+out*(.11*r)+side*(.07*r),B,.117*r,trim,edge(trim),out,3)
    stone(m,key,o+out*r*.29,s,r*.51,r*.66,fire,trim)


def dart(m,key,a,b,c,width,body,lip,normal,steps=7,base=.52):
    """A vaulted, tapered cut. Turn the outer edge under a narrow bright bevel."""
    profile=((-1,0,lip,.74),(-.79,.34,lip,1.2),(-.69,.37,body,.59),
             (-.12,.97,body,1.15),(.04,1.07,lip,1.1),(.22,.81,body,.72),
             (.84,.18,body,.88),(1,0,lip,.64),(.49,-.36,body,.52),(-.43,-.51,body,.49))
    start=len(m.coords)
    n=len(profile)
    for i in range(steps+1):
        t=i/steps
        p=a*(1-t)**2+b*2*t*(1-t)+c*t*t
        d=(b-a).lerp(c-b,t).normalized()
        u=d.cross(normal).normalized()
        v=u.cross(d)
        radius=width*(.016+base*(1-t)+(1.-base)*sin(t*pi)**.94)
        for x,z,mat,light in profile:
            m.vertex(p+u*x*radius+v*z*radius*.57,mat,key,light*(.67+.56*t))
        if i:m.band(start+(i-1)*n,n)
    close(m,start,n)


def tie(keys,t):
    if isinstance(keys,str):return keys
    j=min(int(t),len(keys)-2)
    return keys[j] if keys[j]==keys[j+1] else blend(keys[j],keys[j+1],t-j)


def streamer(m,keys,guide,widths,s,dye,trim,fire,*,steps=5,twist=.31,frayed=False,weave='Satin'):
    """Buckram with two raised selvages and a dark turned underside. The
    travelling ridge and stripe share the weights of each cloth course."""
    out=ACROSS*s
    end=len(guide)-1
    count=end*steps
    side=out
    low=shade(dye,INK,.49)
    bright=shade(dye,fire,.32)
    # The shuttle's enamel rails borrow the same shape. The inlays, hot
    # edge and transverse metal strips retain their own material in both.
    if isinstance(dye, Coat):
        # shade() returns a bare colour. Carry the rail's finish through
        # both tints or the turned edges inherit the spinner's linen.
        low,bright=(Coat(dye.role,(color,*dye[1:])) for color in (low,bright))
        selvage=low
    else:
        kind='WashedLinen' if frayed else weave
        # Run the long floats and both edges along the guide's longest dimension.
        run=[sum(abs(b[i]-a[i]) for a,b in zip(guide,guide[1:])) for i in range(3)]
        axis='xyz'[run.index(max(run))]
        cloth=Fabric(kind, wear=.35 if frayed else 0., axis=axis)
        selvage=Textile(Fabric('Braid', axis=axis),low)
        low,bright,dye=(Textile(cloth,color) for color in (low,bright,dye))
    profile=((-1,0,low,.58),(-.96,.105,trim,.83),(-.82,.15,edge(trim),1.09),
             (-.75,.09,selvage,.59),(-.59,.065,dye,.93),(-.16,.17,dye,1.26),
             (.11,.13,dye,.86),(.67,.05,bright,.73),(.73,.14,selvage,.61),
             (.84,.15,trim,.95),(.95,.07,lamp(fire,.18),.96),(1,0,trim,.73),
             (.65,-.18,low,.78),(-.51,-.12,low,.71))
    n=len(profile)
    first=len(m.coords)
    for i in range(count+1):
        t=i/count
        x=t*end
        p=curve(guide,x)
        d=(curve(guide,x+.01)-curve(guide,x-.01)).normalized()
        u=d.cross(side).normalized()
        side=u.cross(d)
        a=twist*sin(2*pi*t+s*.48)
        u=u*cos(a)+side*sin(a)
        v=u.cross(d)
        r=max(.36,curve(widths,x))
        fold=.19*sin(6.7*t+s*.71)
        binding=tie(keys,x)
        for h,k,mat,value in profile:
            q=p+u*h*r+v*(k*1.22+fold*h*h)*r
            if frayed:
                q-=d*(max(0.,1.-abs(h)*1.3)*13*t**7)
            # A pair of woven cross stripes near the free end.
            if abs(h)<.71 and k>0 and i in (count-5,count-3):
                mat=trim if i==count-5 else bright
            m.vertex(q,mat,binding,value*(.82+.21*sin(x*3.4)+.2*t))
        if i:m.band(first+n*(i-1),n)
    close(m,first,n)


def visor(m,key,head,s,colors):
    """One continuous strike of the brow from nasal bridge to a wing
    above the temple. Vary the height while holding the eye socket open."""
    dye,dark,rim,light=colors
    lower=enamel(shade(dark,dye,.59))
    dark=enamel(dark)
    rail=[(-41,0,2),(-39,16,6),(-35,28,11.8),(-29,35.5,14.7),
          (-16,37,18.9),(-2,36,24),(9,33,33),(21,29,46)]
    guide=[head+V((x,s*y,z)) for x,y,z in rail]
    heights=[4.,5.4,4.9,5.1,7.2,8.7,6.6,.31]
    emboss=[(-.8,-.94,lower,.53),(-1,.12,lower,.63),(-.93,.35,rim,1.27),
            (-.61,.57,edge(rim),1.15),(.46,.81,rim,.85),(.63,.76,dark,.76),
            (.87,.56,rim,.91),(1,.41,edge(rim),1.2),(.9,-.86,dark,.58)]
    if s<0:emboss.reverse()
    first=len(m.coords)
    n=len(emboss)
    for i in range(22):
        x=i/3
        p=curve(guide,x)
        normal=FRONT if not i else UP.cross(curve(guide,x+.01)-curve(guide,x-.01)).normalized()*s
        h=curve(heights,x)
        for z,depth,paint,lit in emboss:
            m.vertex(p+UP*h*z+normal*depth*h,paint,key,lit*(.82+.28*sin(x*.83)))
        if i:m.band(first+(i-1)*n,n)
    m.faces.append(tuple(range(len(m.coords)-n,len(m.coords))))


def crown(m,key,head,colors):
    """Joint cover above the brow. The raised midline ends in a hollow nib."""
    dye,dark,rim,light=colors
    guide=[head+V((x,0,z)) for x,z in [(-44,1),(-43,10),(-36,23),
                                      (-23,34),(-4,42),(10,44),(20,43)]]
    widths=[2.,8.,11.,12.,9.,5.,.22]
    low=enamel(dark)

    dye=enamel(dye)
    rail=[(-1,0,rim,.68),(-.84,.2,edge(rim),1.26),(-.72,.22,low,.57),
          (-.39,.46,dye,.69),(-.19,.59,rim,1.17),(.0,.71,edge(rim),1.24),
          (.19,.59,rim,1.17),(.39,.46,dye,.69),(.72,.22,low,.57),
          (.84,.2,edge(rim),1.26),(1,0,rim,.68),(.53,-.67,low,.51),(-.53,-.67,low,.51)]
    start=len(m.coords)
    n=len(rail)
    for i in range(19):
        x=i/3
        p=curve(guide,x)
        v=(curve(guide,x+.01)-curve(guide,x-.01)).normalized().cross(ACROSS)
        r=curve(widths,x)
        for f,d,mat,value in rail:
            m.vertex(p-ACROSS*f*r+v*d*r,mat,key,value)
        if i:m.band(start+(i-1)*n,n)
    close(m,start,n)


def mask(m,bone,head,colors,*,avian=True,tall=False):
    """An enamel mask, lens sunk behind the brow and two sweeping cheek plates."""
    dye,dark,rim,light=colors
    base=enamel(dark)
    shell=enamel(dye)
    low=enamel(shade(dark,dye,.36))
    def p(x,y,z):return head+V((x,y,z))
    # Expose a dark strip at the lower edge of the jaw. Leave room for
    # the moving needle to drop at full extension.
    m.sweep(bone,[p(24,0,5),p(8,0,5),p(-11,0,1),p(-26,0,-3),p(-43,0,-7)],
            [(14,17),(33,32),(34,30),(27,21),(11,8)],base,n=20,steps=3)
    m.sweep(bone,[p(19,0,23),p(2,0,27),p(-21,0,22),p(-33,0,14),p(-42,0,4)],
            [(13,8),(27,15),(23,12),(12,7),(4,4)],shell if avian else rim,n=16,steps=3)
    crown(m,bone,head,colors)
    for s,_ in SIDES:
        out=ACROSS*s
        def q(x,y,z):return p(x,s*y,z)
        bezel(m,bone,q(-6,30,-8),s,[(-26,1),(-8,-19),(13,-26),(24,-8),(19,22),(3,14)],
              low,rim,9,5.4)
        dart(m,bone,q(-33,19,-7),q(-17,42,-17),q(15,34,-23),7.41,
             shell,rim,out,7,.21)
        dart(m,bone,q(-31,21,-8),q(-14,45,-6),q(13,36,-12),5.1,
             low,edge(rim),out,6,.26)
        m.sweep(bone,[q(-38,2,5),q(-34,16,7),q(-28,26,11),q(-19,31,17)],
                [(7,6),(9,7),(8,7),(8,6)],low,n=11,steps=3,axis=UP)
        # Narrow lozenge lens, with a dark limbal ring under the visor.
        l=q(-23,32,8)
        bezel(m,bone,l,s,[(-13,-2),(-8,-8),(2,-7),(16,4),(16,10),(-4,8)],
              enamel(INK),low,10,3.2)
        m.sweep(bone,[q(-36,31,5),q(-29,35,6),q(-23,36,7),q(-17,35,9),q(-9,31,13)],
                [.34,(3.2,4.1),(3.9,5.2),(3.1,4.7),.24],lamp(light,.73),n=11,steps=2)
        m.oval(bone,q(-25,39,7.17),(1.61,1.17,4.63),base,.18,n=12)
        m.oval(bone,q(-26.15,40.15,8.14),(1.25,.51,1.24),lamp(0xfff0ce,.97),.18,n=9)
        visor(m,bone,head,s,colors)
        # The hollow pivot under the horn splits the horn's root from its tip.
        jewel_bearing(m,bone,q(3,35,14),s,8.7,colors)
        dart(m,bone,q(5,27,17),q(32,39,41),
             q(-8 if avian else 31,39,63 if tall else 52),10.49,rim,edge(rim),out)
        if tall:
            dart(m,bone,q(0,25,15),q(24,29,32),q(38,28,45),6.3,shell,rim,out)


def reed(m,bone,a,b,c,colors,filigree=False):
    """Kite-section sliding needle. The four bevels converge on the pivot."""
    dye,dark,rim,fire=colors
    if filigree:
        # Inner edge of the hooked blade returns into the tip of the needle.
        dart(m,bone,a,b,c,11.62,rim,edge(rim),ACROSS,10,.86)
        dart(m,bone,a+UP*.18,b+UP*1.16,c,8,enamel(dark),lamp(fire),-ACROSS,10,.81)
        return
    wheel(m,bone,a,FRONT,[(-13,9,enamel(dark),.6),(12,11,rim,.94),(14,11.5,edge(rim),1.14),
                           (16,10,enamel(dye),.72),(19,11.2,rim,1.2),(24,9,enamel(dark),.65)],14)
    for s,_ in SIDES:
        out=ACROSS*s
        dart(m,bone,a+out*2,b+out*2,c,12.91,rim,edge(rim),out,9,1.1)
        dart(m,bone,a+out*7,b+out*9,c+out*.12,5.84,enamel(dark),rim,out,9,.83)
        dart(m,bone,a+out*8,b+out*14,c+out*.13,1.71,lamp(fire),edge(rim),out,9,.97)


def coil(m,key,center,axis,r,h,colors,*,small=False,wheel_face=False):
    """Visible thread wound around the moving axle with a rolled outer lip."""
    dye,dark,rim,fire=colors
    low=enamel(dark)
    ink=Textile('Cord',shade(dark,dye,.54))
    thread=Textile('Cord',shade(dye,fire,.32))
    lip=edge(rim)
    rows=[(-h,.84*r,low,.53)]
    wraps=6 if small else 9
    for i in range(wraps):
        x=-.86+1.72*i/wraps
        dx=1.72/wraps
        rows.extend([(x*h,r*.97,ink,.51),
                     ((x+.24*dx)*h,r*1.01,Textile('Cord',dye),.86),
                     ((x+.75*dx)*h,r*1.02,thread,1.09)])
    rows.append((.91*h,.91*r,ink,.58))
    wheel(m,key,center,axis,rows,16 if small else 24)
    n=12 if small else 18
    # A pair of crossed guide threads provides a clear rotation cue.
    for i in range(2):
        path=[]
        for j in range(n+1):
            t=j/n
            a=tau*((1 if i else -1)*t*1.13+.21+i*.51)
            radial=FRONT*cos(a)+axis.cross(FRONT)*sin(a)
            path.append(center+axis*(-.89+1.78*t)*h+radial*r*(1.021+.024*i))
        m.sweep(key,path,[r*.047]*len(path),rim if i else lamp(fire,.31),6,1)
    for s,_ in SIDES:
        out=axis*s
        courses=[(.81,1.,low,.58),(.84,1.22,rim,.67),(.89,1.26,lip,1.17),
                 (.92,1.27,low,.81),(.99,1.27,low,1.06),(1.,1.27,rim,1.11),
                 (1.07,1.15,rim,.86),(1.11,.97,low,.48),(1.15,.74,rim,.88)]
        wheel(m,key,center,out,[(h*u,r*v,mat,lit) for u,v,mat,lit in courses],14 if small else 22)
        seat=center+out*h*1.14
        if wheel_face:
            jewel_bearing(m,key,seat,s,r*.79,colors,True)
        else:
            wheel(m,key,seat,out,[(0,r*.71,low,.75),(h*.09,r*.55,enamel(dye),1.1),
                                 (h*.11,r*.43,rim,.93),(h*.17,r*.39,lip,1.27),
                                 (h*.18,r*.36,low,.63),(h*.22,r*.28,lamp(fire,.51),.96),
                                 (h*.34,r*.05,lamp(fire,.68),1.27)],8)


def fang(m,key,a,b,c,s,colors):
    """Sector of a pair of shears. Keep the cutting edge bright on recoil."""
    hue,dark,rim,fire=colors
    out=ACROSS*s
    dart(m,key,a,b,c,16.06,edge(rim),metal(0xc9dae9),out,9,.63)
    dart(m,key,a+out*3.3,b+out*14,c+out*.21,10,enamel(dark),rim,out,9,.78)
    dart(m,key,a+out*8,b+out*17.4,c+out*.28,4,enamel(hue),lamp(fire),out,9,.77)
    jewel_bearing(m,key,a+out*9,s,8.6,colors)
