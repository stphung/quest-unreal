"""Inlaid measuring instruments for the spectres and the last Loom.
The moving hands, hinges and crystals keep independent skin weights.
Local -Y faces the camera, and a dial begins at -X.
"""
from .skin import Coat, FRONT, UP, ACROSS, V, sin, cos, tau, pi
from .bloom import tint, satin
from .gouache import hue


def metal(col, value=1., *, role='Gold'):
    return Coat(role, (tint(0x140d2a,hue(col),value),.57,.43,.006))


def gleam(col, emission=.42):
    return Coat('Rune', (hue(col),.41,.05,emission))


def bezel(m,key,o,r,d,metal_color,ink,stone,side=-1,*,n=12,aspect=1.,hollow=False):
    """A two-step cast bezel, then a table-cut jewel with clear lower facets.
    The rim is warmest where it faces the light and dark below the girdle."""
    eye,edge,base=hue(stone),hue(metal_color),hue(ink)
    n = max(n, 24 if r >= 10 else 14)
    gold=tint(edge,0xffe3b4,.57)
    dark=tint(base,0x120f2a,.48)
    normal=ACROSS*side
    rings=[
        (.84,-.46,metal(edge,.5)),(1.04,-.07,metal(edge,.83)),
        (.99,.23,metal(gold)),(.91,.31,metal(edge)),(.8,.26,metal(edge,.57)),
        (.78,.19,satin(dark)),(.67,.26,satin(base)),(.65,.41,gleam(tint(base,eye,.56),.15)),
        (.54,.71,gleam(eye,.47)),(.34,.85,gleam(tint(eye,0xfff5cf,.39),.62))]
    rim = m.material(metal_color, 'Bronze')
    rings = [(w,z,Coat(rim if i<5 else 'Iron' if i<7 else 'Crystal', paint))
             for i,(w,z,paint) in enumerate(rings)]
    if hollow:
        rings=rings[:6]+[(.77,-.08,metal(base))]
    start=len(m.coords)
    for i,(w,z,dye) in enumerate(rings):
        for j in range(n):
            a=tau*j/n
            radial=FRONT*(cos(a)*side)+UP*(sin(a)*aspect)
            lit=1.+.28*sin(a)+.12*cos(3*a-.51*i)
            if i>6:
                lit=.99+.28*cos(7*a+.2*i)-.19*sin(a)
            m.vertex(o+radial*(w*r)+normal*(z*d),dye,key,lit)
        if i:m.band(start+(i-1)*n,n)
    if not hollow:
        end=start+(len(rings)-1)*n
        m.faces.append(tuple(range(end,end+n)))
        glint=o+FRONT*(.24*r)+UP*(.35*r*aspect)+normal*(.79*d)
        m.oval(key,glint,(.12*r,.16*d,.09*r),gleam(0xfffdeb,.86),.39,8)


def meridian(m,key,o,r,a,b,wide,narrow,band,ink,stone,steps):
    """An arched channel with a stepped shoulder, black enamel race and
    a glowing tracer. The shallow scores are part of the band itself."""
    base=hue(band)
    dark=hue(ink)
    lip=tint(base,0xffe9bd,.56)
    # Radius and distance toward camera. Keep the rear finished too.
    section=[(-1.,-.54,metal(base,.68)),(-.93,-.79,metal(lip)),(.78,-.79,metal(base)),
        (1.,-.56,metal(base,.71)),(1.,.56,metal(base,.73)),(.85,.88,metal(lip)),
        (.59,.91,metal(base)),(.5,.78,metal(base,.57)),(.4,.75,satin(dark,.55)),
        (.16,.78,gleam(stone,.24)),(-.06,.83,gleam(stone,.42)),
        (-.12,.76,satin(dark,.54)),(-.56,.77,satin(tint(dark,base,.37),.61)),
        (-.67,.9,metal(lip)),(-.91,.86,metal(base)),(-1.,.61,metal(base,.67))]
    start=len(m.coords)
    # A stepped metal shoulder surrounds black enamel and a luminous trace.
    rim = m.material(band, 'Bronze')
    section = [(h,z,Coat(rim if i < 8 or i >= 13 else 'Rune' if i in (9,10) else 'Iron', paint))
               for i,(h,z,paint) in enumerate(section)]
    count=len(section)
    for i in range(steps+1):
        u=i/steps
        angle=a+(b-a)*u
        radial=FRONT*cos(angle)+UP*sin(angle)
        w=wide+(narrow-wide)*u
        score=.18 if i in (1,steps-2) else .0
        for h,z,dye in section:
            p=o+radial*(r+w*h)-ACROSS*w*z*(1-score)
            light=(.97+.17*h*sin(angle)+.06*sin(3*angle)+.09*z)*(1.-score*1.9)
            m.vertex(p,dye,key,light)
        if i:m.band(start+(i-1)*count,count)
    m.faces.append(tuple(reversed(range(start,start+count))))
    last=start+count*steps
    m.faces.append(tuple(range(last,last+count)))


def iris(m,key,o,r,ink,stone):
    """Oblique optic. Radial striations are painted between the dark rim
    and the bright inner corona on a shallow cornea."""
    normal=V((-.67,-.74,.04)).normalized()
    side=UP.cross(normal).normalized()
    top=normal.cross(side).normalized()
    dark=tint(hue(ink),0x110823,.68)
    light=hue(stone)
    layers=[(1.,-.46,dark,.01),(.98,-.11,hue(ink),.01),(.91,.03,dark,.018),
        (.85,.08,tint(dark,light,.42),.13),(.77,.13,light,.34),(.56,.21,light,.59),
        (.41,.25,tint(light,0xfff9db,.53),.7),(.38,.26,dark,.04)]
    n=48
    start=len(m.coords)
    for i,(rad,h,c,power) in enumerate(layers):
        for j in range(n):
            theta=tau*j/n
            d=side*cos(theta)+top*sin(theta)
            if i>4:
                # Transition from the outer circle to a long pupil.
                d-=side*cos(theta)*.48*((i-4)/3)
                d+=top*sin(theta)*.49*((i-4)/3)
            lightness=.83+.19*sin(theta)
            if i in (4,5,6):
                lightness=1.-.23*sin(theta)+.22*cos(theta*15)+.19*cos(29*theta+i*.2)
            m.vertex(o+d*(rad*r)+normal*h*r,gleam(c,power),key,lightness)
        if i:m.band(start+(i-1)*n,n)
    m.faces.append(tuple(range(start+n*7,start+n*8)))
    for x,y,size in ((-.23,.43,.136),(-.47,.23,.057),(.21,-.4,.053)):
        m.oval(key,o+(normal*.267+side*x+top*y)*r,V((1,.91,1.03))*r*size,
               gleam(0xfffbe2,1.),n=10)
