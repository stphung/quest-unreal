"""The six sources of the Loom. A walking spinner throws a threaded
needle. An unmaker pulls a knot out of its own body before snapping it
back. The later architects build whole constellations around their hands."""
from .skin import *
from . import shuttlework as craft
from .spirits import PEARL, OPAL, AMBER, AZURE, LILAC, JADE

# Thread, backing, spool and the hot edge. The resource order matches the
# original nodes Ember, Reflection, Void, Memory, Silence and Resonance.
DYES=[
    (0xd94321,0x41132f,GOLD,(0xff792c,.75,0,1.34)),
    (0x4b91ba,0x1e2149,PEARL,AZURE),
    (0x4c326f,0x17112f,OPAL,LILAC),
    (0x9d325c,0x2c163b,GOLD,(0xff8591,.82,0,1.12)),
    (0x17626a,0x101e39,STEEL,JADE),
    (0x8156be,0x292151,GOLD,AMBER),
]

SPINDLES={
    'threader':(0,'needle'),
    'spinner':(1,'harvest'),
    'weaver':(5,'harvest'),
    'bobbin':(3,'drum'),
    'shuttle':(4,'barge'),
    'master':(1,'barge'),
    'phantom':(2,'barge'),
    'eternal':(0,'spire'),
    'canyon':(0,'harvest'),
    'pool':(4,'spire'),
    'tunnel':(2,'harvest'),
    'storm':(1,'needle'),
    'primal':(4,'drum'),
    'razor':(3,'shears'),
    'seeker':(2,'needle'),
    'fate':(5,'shears'),
    'final':(5,'barge'),
    'wake':(1,'shears'),
}


def loom_finishes(m):
    for thread, backing, spool_rim, light in DYES:
        m.materials.update({thread:m.substrate, backing:m.substrate, light:'Rune'})
        if spool_rim in (OPAL, PEARL):
            m.materials[spool_rim] = 'Crystal'


def spool(m,key,base,axis,r,h,palette):
    hue,shade,rim,light=palette
    u=lambda dist:base+axis*h*dist
    m.sweep(key,[u(-.97),u(.97)],[r,r],shade,24,1,FRONT)
    for i in range(11):
        a=-.84+i*.15
        m.sweep(key,[u(a),u(a+.18)],[r*1.03,r*1.04],hue if i%4 else light,22,1,FRONT)
    for s,_ in SIDES:
        m.sweep(key,[u(s*.87),u(s*.98),u(s*1.07)],[r*1.29,r*1.31,r*1.12],rim,20,2,FRONT)
        m.sweep(key,[u(s*1.07),u(s*1.12)],[r*.84,r*.81],shade,19,1,FRONT)
        m.oval(key,u(s*1.11),(r*.55,)*3,light,n=15)
    for j in range(3):
        path=[]
        for i in range(26):
            t=i/25
            a=tau*(2*t+j/3)
            path.append(u(t*1.7-.85)+(FRONT*cos(a)+axis.cross(FRONT)*sin(a))*r*1.055)
        m.sweep(key,path,[1.6]*len(path),rim if j==0 else light,7,1)


def carriage(m,thigh,shin,foot,a,b,c,s,colors,blade):
    """A double-hinged winding frame and two ground-bearing iron claws."""
    hue,dark,rim,fire=colors
    out=ACROSS*s
    plate=craft.enamel(hue)
    shadow=craft.enamel(dark)
    m.sweep(thigh,[a,a.lerp(b,.37),a.lerp(b,.64),b],[12,15,13,10],shadow,n=13,steps=2)
    m.sweep(thigh,[a+UP*9,a.lerp(b,.56)+UP*14,b+UP*7],[6.2,6.7,5.7],rim,n=9,steps=2)
    # The outer plane of the crank stays visible between turns of the beam.
    craft.dart(m,thigh,a+UP*3,a.lerp(b,.54)+V((-18,6*s,17)),b+UP*3,
               9.2,plate,craft.edge(rim),out+FRONT,5,.67)
    k=b.lerp(c,.51)
    m.sweep(shin,[b,b.lerp(c,.23)+FRONT*6,k+FRONT*12,b.lerp(c,.86)+FRONT*6,c],
            [12,(15,16),(13.41,15.7),(9,8.8),7],shadow,n=16,steps=2)
    plate_center=k+out*13+FRONT*11
    outline=[(-17,11),(-15,-7),(-3,-24),(13,-15),(19,2),(16,18),(5,25),(-8,22)]
    craft.bezel(m,shin,plate_center,s,outline,plate,rim,10.4,5.2)
    # Shield channel, copper return at the front and a set stone.
    seed=plate_center+V((4,s*5,11))
    craft.stone(m,shin,seed,s,4.7,6.3,fire,rim)
    craft.dart(m,shin,b+V((-8,6*s,-5)),k+V((-35,6*s,2)),
               c+V((-16,3*s,1)),10.2,plate,craft.edge(rim),out+FRONT,7,.72)
    craft.dart(m,shin,b+V((-9,8*s,-9)),k+V((-42,9*s,-6)),
               c+V((-10,4*s,-1)),4.8,shadow,rim,out+FRONT,6,.51)
    craft.dart(m,shin,plate_center+V((0,s*4,11)),plate_center+V((-12,s*8,-5)),
               plate_center+V((-2,s*3,-23)),6,shadow,craft.edge(rim),out)
    craft.dart(m,shin,plate_center+V((0,s*6,11)),plate_center+V((-7,s*9,-6)),
               plate_center+V((0,s*3,-19)),2.7,rim,craft.lamp(fire),out)
    craft.jewel_bearing(m,shin,b+out*9,s,16.6,colors)
    craft.dart(m,shin,b+out*8,b+V((13,s*17,15)),
               b+V((30,s*17,42 if blade else 33)),10,plate,craft.edge(rim),out,7,.93)
    # The boot plate covers the moving joint above paired talons.
    craft.dart(m,foot,c+V((5,s*5,4)),c+V((-13,s*14,7)),
               c+V((-24,s*9,-6)),6.7,plate,rim,out,5)
    craft.wheel(m,foot,c,UP,[(-6.2,9,shadow,.61),(-5,11.5,rim,.93),(-1,10.3,plate,1.14),
                             (4.7,9.7,plate,.84),(5.74,8.,rim,.77)],12)
    m.sweep(foot,[c+V((5,0,-3)),c+V((-9,0,-4)),c+V((-18,0,-7))],
            [(6,6),(12,7),(9,3)],shadow,12,2)
    for j in (-1,1):
        craft.dart(m,foot,c+ACROSS*j*5,c+V((-14,j*8,3)),
                   c+V((-31,j*7,-8.8)),6.21,rim,craft.edge(rim),out,6,.77)


def shuttle(m,root,center,colors):
    """A carved keel, low enough at the prow to see the eye over the rail."""
    hue,dark,rim,fire=colors
    shell=craft.enamel(hue)
    m.sweep(root,[center+V((-95,0,-13)),center+V((-42,0,-14)),center-UP*12,
                  center+V((67,0,-9)),center+V((131,0,1))],
            [(6,4),(42,13),(54,16),(39,14),1.3],craft.enamel(dark),22,4)
    for s,tag in SIDES:
        out=ACROSS*s
        a=center+out*36
        path=[center+V((-95,0,-13)),a+V((-56,0,-14)),a+V((1,19*s,-8)),
              a+V((64,0,-3)),center+V((130,0,3))]
        craft.streamer(m,root,path,[2,10,17,12,.47],s,shell,rim,fire,twist=.12)
        craft.bezel(m,root,a+out*22-UP*10,s,[(-22,3),(-2,-15),(24,6),(5,17)],craft.enamel(hue),rim,12,3)
        craft.stone(m,root,a+out*25-UP*8,s,7.2,11,fire,rim)
        for j in range(4):
            b=a+V((j*23,s*8,0))
            end=b+V((84-j*10,53*s,63-j*29))
            fin=m.bone('Sail'+str(j)+tag,b,end)
            bow=b+V((51,s*21,24))
            craft.dart(m,fin,b,bow,end,19-j*1.31,shell if j%2 else craft.enamel(dark),
                       craft.edge(rim),out,9,.57)
            craft.dart(m,fin,b+out*4,bow+out*18,end,6,rim,craft.lamp(fire,.22),out,8,.58)


def tower_socket(m,root,p,rim,colors):
    """A fluted band on the fixed cage seats the spinning spindle."""
    hue,dark,_,fire=colors
    q=p-UP*53
    low=craft.enamel(dark)
    craft.wheel(m,root,q,UP,[(-25,9,low,.58),(-15,14,rim,1.08),
                             (-12,14,low,.71),(-8,11.6,craft.enamel(hue),1.12),
                             (7,8.1,craft.enamel(hue),.85),(10,12.1,rim,1.2),
                             (14,12.9,low,.57),(17,11,rim,1.12),(23,8,low,.57)],12)
    for s,_ in SIDES:
        craft.dart(m,root,q+V((0,s*8,-11)),q+V((0,s*18,6)),
                   q+V((0,s*9,15)),5.2,low,craft.edge(rim),ACROSS*s,5)
        craft.stone(m,root,q+ACROSS*s*12,s,3.8,5.3,fire,rim)


def loom_gate(m,root,center,s,colors,wheel):
    """A fixed rack receives the moving cloth and clears the turning axle."""
    hue,dark,rim,light=colors
    out=ACROSS*s
    a=center+V((11,s*35,43))
    b=center+V((12,s*46,15))
    c=center+V((17,s*41,-10))
    if wheel:
        a+=V((20,8*s,0))
        b+=V((26,5*s,0))
        c+=V((16,0,0))
    path=[a,b,c]
    m.sweep(root,path,[4.9,6.9,5.9],craft.enamel(dark),10,3)
    craft.dart(m,root,a+out*2,b+out*15,c+out*2,8.3,craft.enamel(hue),rim,out,7,.65)
    craft.dart(m,root,a+out*2,b+out*24,c+out*3,3.4,rim,craft.edge(rim),out,6,.65)


def flagship(m,root,reel,center,kind,colors):
    """An axle crown and a pair of sails make the two old shuttles
    legible in silhouette while the moving vanes are fully furled.
    """
    hue,dark,rim,light=colors
    final=kind=='final'
    mast=center+UP*76
    craft.wheel(m,reel,mast,UP,[(-6,6,craft.enamel(dark),.61),(-3,11,rim,.91),
                                (-1,11.3,craft.edge(rim),1.16),(2,8,craft.enamel(hue),.68),
                                (6,6,craft.lamp(light),.97),(11,3,craft.lamp(light,.67),1.19)],10)
    # A faceted beacon rises from the turning crown.
    craft.wheel(m,reel,mast,UP,[(7,5,rim,.72),(15,11,craft.enamel(hue),1.04),
                               (18,9,craft.lamp(light,.47),1.23),
                               (40 if final else 31,.44,craft.lamp(light,.69),.9)],6)
    for s,_ in SIDES:
        out=ACROSS*s
        a=mast+FRONT*(5*s)
        b=mast+FRONT*(24*s)+out*12+UP*15
        c=mast+FRONT*((18 if final else 7)*s)+out*7+UP*(35 if final else 24)
        craft.dart(m,reel,a,b,c,7,craft.enamel(hue),craft.edge(rim),out,8,.86)
        # Gild the underside, where it remains visible through a bank.
        o=center+out*26-UP*24
        r=o+V((112,-4*s,-8 if final else 14))
        craft.dart(m,root,o+FRONT*36+UP*11,o+V((34,s*15,-34)),r,
                   11,craft.enamel(dark),craft.edge(rim),out,9,.17)
        craft.dart(m,root,o+FRONT*31+out*3+UP*10,o+V((27,s*24,-38)),r+out*.18,
                   5.6,craft.enamel(hue),rim,out,8,.28)
        if final:
            # A single split banner climbs above the low rear vanes.
            foot=center+V((22,s*26,31))
            shoulder=center+V((49,s*38,96))
            tip=center+V((103,s*14,141))
            craft.streamer(m,root,[foot,shoulder,tip],[5.7,19.,.46],s,dark,
                           rim,light,steps=8,twist=.22)
            craft.dart(m,root,foot+out*8,shoulder+V((-5,s*15,20)),
                       tip+V((-6,s*7,-1)),10,craft.enamel(hue),craft.edge(rim),out,8)
            craft.stone(m,root,shoulder+out*6,s,6.7,10.5,light,rim)


def spinner(m,kind):
    m.substrate = 'Linen'
    loom_finishes(m)
    index,style=SPINDLES[kind]
    hue,dark,rim,light=colors=DYES[index]
    ship=style=='barge'
    wheel=style in ('drum','spire')
    blade=style=='shears'
    height=91 if ship else 76
    center=V((0,0,height))
    root=m.bone('Body',center,center+UP*41,'Root')
    head=center+V((-51,0,24 if not ship else 7))
    bow=m.bone('Head',head,head+FRONT*47,root)
    m.pivot('Heddle',center+UP*6,root)
    if wheel:
        m.pivot('Axle',center,root)
    reel=m.pivot('Spool',center+UP*12,root)
    craft.coil(m,reel,center+UP*12,ACROSS if wheel else UP,44 if wheel else 37,
               34 if wheel else 46,colors,wheel_face=wheel)
    if style=='spire':
        for i in range(3):
            p=center+V((i*31-31,0,103+21*(i%2)))
            tower=m.pivot('Tower'+str(i),p,root)
            table=DYES[(index+i)%6]
            craft.coil(m,tower,p,UP,12.96,29,table,small=True)
            craft.dart(m,tower,p+UP*34,p+UP*56,p+UP*79+FRONT*13,10,
                       craft.enamel(table[0]),table[2],ACROSS)
            tower_socket(m,root,p,rim,table)
    if ship:
        m.pivot('Skiff',center,root)
        shuttle(m,root,center,colors)
        if kind in ('master','final'):
            flagship(m,root,reel,center,kind,colors)
    else:
        for s,side in SIDES:
            for j in range(2):
                a=center+V((j*65-33,s*32,-2))
                b=center+V((j*113-53,s*68,1+9*j))
                c=V((j*92+s*13-40,73*s,11))
                name='Beam'+str(j)+side
                thigh=m.bone(name,a,b,root)
                shin=m.bone(name+'Shin',b,c,thigh)
                foot=m.bone(name+'Foot',c,c+FRONT*21,shin)
                carriage(m,thigh,shin,foot,a,b,c,s,colors,blade)
    # A bird-beaked helm, the eye of the needle, and its guide.
    craft.mask(m,bow,head,colors,tall=wheel or kind in ('master','final'))
    yarn=m.pivot('Reed',head+V((-12,0,-6)),bow)
    a=head+V((-15,0,-8))
    b=head+V((-56,0,-8))
    c=head+V((-94,0,-11))
    craft.reed(m,yarn,a,b,c,colors)
    m.pivot('Impact',c,yarn)
    for s,side in SIDES:
        if blade:
            claw=m.pivot('Shear'+side,b+V((22,s*14,7)),yarn)
            craft.fang(m,claw,a+ACROSS*s*16,b+V((0,s*48,3)),c+ACROSS*6*s,s,colors)
        if style=='harvest':
            scroll=m.pivot('Fork'+side,center+V((0,s*28,33)),root)
            crown=center+V((7,s*33,57))
            path=[crown+FRONT*51*cos(k)+UP*56*sin(k) for k in (.49,1.2,1.9,2.61,3.4,4.2,5.,5.8)]
            craft.streamer(m,scroll,path,[.52,10,11,8,6,5,5,1],s,
                           craft.enamel(dark),rim,light,steps=4,twist=.12)
            for j in range(3):
                spike=center+V((j*22-22,s*35,109-4*abs(j-1)))
                craft.dart(m,scroll,spike-UP*4,spike+UP*17,
                           spike+UP*(25+13*(j==1))+FRONT*7,7.2,rim,craft.edge(rim),ACROSS*s)
                craft.stone(m,scroll,spike+ACROSS*s*5,s,4.8,7.6,light,rim)
        loom_gate(m,root,center,s,colors,wheel)
        # Warp stripes flex against the weft during recoil.
        for j in range(4):
            a2=center+V((12,s*(28+4*j),35-12*j))
            b2=a2+V((56,19*s,48-j*12))
            c2=b2+V((55,s*4,14-j*9))
            d2=c2+V((34,s*3,-18-j*3))
            link=m.bone('Tail'+str(j)+side,a2,b2,root)
            tip=m.bone('Tassel'+str(j)+side,b2,c2,link)
            ribbon=craft.shade(hue,light,.21) if j%2==0 else craft.shade(hue,dark,.39)
            start=a2+V((10 if wheel else -3,-2*s,0))
            craft.streamer(m,[link,link,tip,tip],[start,b2,c2,d2],[.68,11.4-j*.71,7.1,.45],
                           s,ribbon,rim,light,steps=5,twist=.34 if j%2 else -.23)
