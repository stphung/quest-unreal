"""The mouths beneath the road. Articulated mandibles, hook blades,
tendril whips and bent, weight-bearing legs built around a mobile sternum."""
from .skin import *
from .elders import crystal

ORCHID=(0xdd62ff,.86,0,1.67)
SEA=(0x73ffda,.79,0,1.32)
HUNGER=(0xff3685,.68,0,1.42)
RED=(0xff3622,.71,0,1.87)
RIFTS={
    'render': (0x4e3442,0x2a192f,0xb33937,IVORY,SUN,'hooks'),
    'maw': (0x69283b,0x311433,0xc03e43,IVORY,FIRE,'mouth'),
    'horror': (0x4d3163,0x211b41,0xaa4868,0xf2b58d,SEA,'whip'),
    'terror': (0x2a3453,0x15142e,0x64369c,0xa568ca,ORCHID,'wing'),
    'void': (0x312553,0x161124,0x59319d,0xce8bcb,ORCHID,'iris'),
    'rift': (0x512050,0x261034,0xb72d57,0xd1969e,HUNGER,'tear'),
    'amalgam': (0x7c4b68,0x20152f,0x95396a,0xd8c8a4,ORCHID,'brood'),
    'scar': (0x882b31,0x2e1d34,0xe76534,0xff9742,FIRE,'cinder'),
    'soot': (0x452130,0x251527,0xaf2333,IVORY,FIRE,'mouth'),
    'crystal': (0x334786,0x201c51,0x7361b9,0x91e5fb,ICE,'glass'),
    'rim': (0x763037,0x21142e,0xcf4433,0xffbb6d,FIRE,'hooks'),
    'grave': (0x342441,0x20132b,0x682b63,0xc49588,HUNGER,'wing'),
    'hunger':(0x391e39,0x19112d,0xd32947,0xf9dea7,RED,'mouth'),
    'horizon':(0x291739,0x101329,0x504688,0xafa4df,ORCHID,'wingjaw'),
    'father':(0x572c3d,0x201527,0x7a2159,0xa64757,RED,'brood'),
    'unending':(0x3b1c3c,0x1b1529,0x943257,0xe4cab6,HUNGER,'abyss'),
    'choir':(0x433057,0x20193c,0xc35863,0xd6a087,ORCHID,'masks'),
    'memory':(0x4c3141,0x291c38,0x874837,0xf0c386,SUN,'whip'),
    'bloom':(0x362355,0x211339,0xb94577,0xffbaca,SEA,'petals'),
    'nest':(0x5a344c,0x2e1e3c,0xa54f4d,0xdab3a1,FIRE,'brood'),
    'vein':(0x422436,0x2c1122,0xc42726,0xffb062,RED,'tear'),
    'dread':(0x4d244e,0x16102d,0xac3744,0xe88f8c,HUNGER,'wing'),
    'thread':(0x3e295b,0x151b4e,0x675fb2,0xdcafff,SEA,'filament'),
    'fringe':(0x192247,0x0c1431,0x2e7376,0xafeee7,SEA,'abyss'),
}


def mouth(m,center,chest,radius,colors,kind,wide):
    skin,under,veil,ivory,light,style=colors
    h=V(center)
    top=m.bone('Head',h,h+FRONT*54,chest)
    hinge=h+V((-3,0,-6))
    jaw=m.bone('Hinge',hinge,hinge+V((-52,0,-21)),top)
    def p(x,y,z):
        return h+V((x,y,z))*radius
    m.oval(top,p(2,0,12),(48*radius,42*radius,39*radius),skin,n=24)
    m.sweep(top,[p(-3,0,14),p(-27,0,16),p(-55,0,11),p(-66,0,2)],
            [(46*radius,26),(44*radius,29),(37*radius,22),(19*radius,15)],under,22,4)
    m.sweep(jaw,[p(0,0,-12),p(-21,0,-28),p(-46,0,-28),p(-61,0,-17)],
            [(36*radius,14),(41*radius,19),(36*radius,17),(21*radius,12)],skin,22,4)
    m.sweep(jaw,[p(-5,0,-4),p(-27,0,-16),p(-58,0,-14)],[(25,8),(39*radius,8),(21*radius,9)],GUM,20)
    m.sweep(top,[p(-9,0,-3),p(-32,0,-2),p(-59,0,-6)],[(34,9),(43*radius,6),(27*radius,9)],GUM,20)
    m.oval(top,p(-13,0,-6),(15,39*radius,24),INK,n=18)
    if wide:
        tip=p(-52,0,-23)
        tongue=m.bone('Tongue',p(-24,0,-22),tip,jaw)
        tongue2=m.bone('Lash',tip,p(-99,0,-24),tongue)
        m.sweep([tongue,tongue,tongue2,tongue2],[p(-17,0,-21),tip,p(-79,-4,-21),p(-95,-7,-27)],
                [11,10,7,2],veil,16,6)
        for s,_ in SIDES:
            m.horn(tongue2,p(-87,-4,-24),p(-97,7*s,-26),p(-107,11*s,-17),4,light)
    for s,side in SIDES:
        # Interlocking teeth follow the two separate hinge frames.
        for j in range(7):
            x=-65+j*7
            y=(18+16*sin(.34*j+.21))*s
            size=22 if j in (1,4) else (16 if wide else 13)
            m.horn(top,p(x,y,4),p(x-2,y*1.09,-6),p(x+2,y*1.11,-size),5.5,ivory,11)
            m.horn(jaw,p(x+4,y,-19),p(x,y*1.11,-11),p(x-1,y*1.13,size-24),5,IVORY,11)
        if not wide or style in ('abyss','wingjaw'):
            for i in range(3 if style in ('brood','wing','abyss') else 1):
                m.eye(top,p(-46+i*14,(39+4*i)*s,18+10*i),s,light,(1.17-i*.2)*radius,False)
        rim=[p(-62,33*s,21),p(-29,44*s,37),p(-3,39*s,51),p(58,50*s,59)]
        m.sweep(top,rim,[5,11,14,.6],skin,15,5)
        m.sweep(top,[v+V((0,5*s,7)) for v in rim],[1,4,6,.1],veil,11,5)
        if style in ('glass','cinder','hooks'):
            crystal(m,top,p(-11,31*s,29),p(38,59*s,83),14,veil,ivory)
        elif style in ('iris','tear','petals','filament','whip'):
            for j in range(4):
                a=p(-9,34*s,34-j*8)
                m.blade(top,a,a+V((27,24*s,49-21*j)),a+V((79,14*s,59-j*33)),18,veil,ivory,ACROSS*s)
        else:
            m.sweep(top,[p(-9,31*s,26),p(11,s*51,43),p(27,49*s,67),p(13,41*s,84)],
                    [13,10,6,.2],ivory,13,4)
            if wide:
                m.horn(jaw,p(-18,29*s,-31),p(12,42*s,-49),p(42,34*s,-32),9,ivory)
    if style in ('iris','tear','petals'):
        m.oval(top,p(-46,0,37),(25,31,31),under,n=21)
        m.oval(top,p(-56,-14,38),(22,22,22),light,n=21)
        m.oval(top,p(-73,-26,39),(8,4,18),INK,.17,18)
    return top,jaw,p(-68,-15,-9)


def horror(m,kind):
    colors=RIFTS[kind]
    skin,under,veil,ivory,light,style=colors
    wide=style in ('mouth','cinder','abyss','wingjaw')
    wing=style in ('wing','wingjaw')
    hook=style in ('hooks','glass')
    whip=style in ('iris','filament','tear','whip','masks','petals')
    body=V((29,0,70 if hook else 91))
    ribs=V((-12,0,123 if wing or whip else 96 if wide else 82))
    jowl=ribs+V((-39,0,8 if hook else 14))
    m.bone('Body',body,ribs,'Root')
    keel=m.bone('Gullet',ribs,jowl)
    m.sweep(['Body','Body',keel,keel,keel],[body+V((68,0,-8)),body+V((39,0,11)),body,ribs,jowl],
            [14,(44,46),(52,52),(53,49),(36,34)],skin,24,5)
    m.sweep(['Body','Body',keel,keel],[body+V((71,0,-6)),body, ribs-UP*28,jowl-UP*9],
            [6,(31,35),32,17],under,20,4)
    head,jaw,tip=mouth(m,jowl,keel,1.18 if wide else .76 if hook else .9,colors,kind,wide)
    if not (hook or whip):
        m.pivot('Impact',tip,head)
    if wing:
        from .flight import wings
        wings(m,keel,ribs+UP*23,True,veil,ivory,under,.87)
    if style=='brood':
        m.pivot('Brood',body+UP*26)
    if wide:
        for j in range(5):
            a=body+V((j*14-39,0,39))
            m.sweep(keel if j<2 else 'Body',[a,a+V((18,0,29)),a+V((37,0,65-j*6))],
                    [(18,16),(11,13),1],ivory if j%2 else under,14)
    for s,side in SIDES:
        for i in range(5):
            a=V((i*20-14,s*(43-1.4*i),body.z+16))
            part=keel if i<2 else 'Body'
            m.sweep(part,[a+V((-14,0,4)),a+UP*19,a+V((18,s*5,14)),a+V((38,s*4,32))],
                    [7,13,11,.3],veil if i%2 else under,13)
            m.horn(part,a,a+V((-7,s*12,-29)),a+V((-19,0,-44)),8,ivory)
            if style=='brood':
                m.oval(part,a+V((6,0,33)),(14,13,16),under,n=16)
                m.oval(part,a+V((3,8*s,37)),(10,9,12),light,n=16)
            elif style=='masks':
                q=a+V((10,s*4,26))
                mask=m.pivot('Mask'+str(i)+side,q,part)
                m.oval(mask,q,(15,11,21),ivory,n=15)
                m.oval(mask,q+V((0,10*s,-5)),(7,5,11),under,n=12)
                for r,_ in SIDES:
                    m.oval(mask,q+V((6*r,9*s,8)),(4,4,3),light,n=9)
        # Long, bent legs carry the weight. Wings and tendrils deliberately
        # don't use the bird and serpent chains shared by the other families.
        for j in range(3 if style in ('brood','mouth','glass') else 2):
            u=j if j==0 or style in ('brood','mouth','glass') else 2
            a=V((-13+32*u,s*31,body.z-5))
            b=a+V((-46+46*u,s*37,14 if style=='brood' else -24))
            c=V((-31+61*u+s*9,s*(64 if j==1 else 71),12))
            label='Talus'+str(j)+side
            leg=m.bone(label,a,b,keel if j==0 else 'Body')
            shin=m.bone(label+'Shin',b,c,leg)
            toe=m.bone(label+'Foot',c,c+FRONT*17,shin)
            m.sweep(leg,[a,a.lerp(b,.46),b],[15,21,13],skin,15)
            m.oval(leg,b,(17,18,16),under,n=16)
            m.horn(leg,b-ACROSS*5*s,b+V((11,s*14,13)),b+V((26,26*s,21)),9,ivory)
            m.sweep(shin,[b,b.lerp(c,.47)+V((9,s*6,0)),c],[13,14,6],veil,14)
            m.sweep(toe,[c+UP*8,c+FRONT*8,c+FRONT*23-UP*7],[8,11,3],under,13)
            m.horn(toe,c+FRONT*11,c+V((-22,0,-2)),c+V((-33,0,-10)),6,ivory)
        if hook:
            # A hooked blade at the end of a folding four-link forelimb.
            a=ribs+V((0,s*43,36))
            b=a+V((33,21*s,58))
            c=b+V((-65,12*s,-11))
            d=c+V((-31,-4*s,-80))
            arm=m.bone('Lever'+side,a,b,keel)
            guard=m.bone('Sickle'+side,b,c,arm)
            knife=m.bone('Edge'+side,c,d,guard)
            m.sweep(arm,[a,a.lerp(b,.53),b],[19,23,10],under,17)
            m.oval(guard,b,(18,18,18),veil,n=18)
            m.sweep(guard,[b,b.lerp(c,.33),c],[13,21,14],skin,15)
            for j in range(4):
                q=b.lerp(c,j/4)
                m.horn(guard,q,q+V((0,9*s,21)),q+V((14,13*s,49-j*4)),9,ivory)
            m.sweep(knife,[c,c+V((-29,0,-28)),d,d+V((-3,0,-25))],[(9,17),(8,19),(6,9),.3],ivory,14,5)
            m.sweep(knife,[c+V((0,7*s,2)),c+V((-28,8*s,-31)),d+V((-4,4*s,1))],[6,4,.3],light)
            if s<0:
                m.pivot('Impact',d,knife)
        if whip:
            for j in range(2):
                a=ribs+V((19*j,37*s,22))
                path=[a+V(c) for c in [(0,0,0),(32,s*11,45),(27,s*24,72+j*7),
                     (-16-j*17,s*42,87),(-67,s*49,64-j*11),(-96,s*45,19-j*21),(-89,s*31,-18-j*19)]]
                links=[]
                for i,(x,y) in enumerate(zip(path,path[1:])):
                    b=m.bone('Whip'+str(j)+side+str(i),x,y,links[-1] if links else keel)
                    links.append(b)
                    m.sweep(b,[x,x.lerp(y,.2)],[15-i,16-i],ivory if j else veil,12,1)
                m.sweep(links+[b],path,[17,14,12,13,12,10,7],under if j else skin,18,4)
                m.sweep(links+[b],[v+ACROSS*s*(14-i) for i,v in enumerate(path)],
                        [1,3,2,3,4,3,.2],veil if j else ivory,9,4)
                end=path[-1]
                m.oval(b,end,(11,9,13),light,n=15)
                for q in range(-1,2):
                    m.horn(b,end,end+V((q*13,4*q,-12)),end+V((q*18,0,-31+5*q)),6,ivory)
                if s<0 and j==0:
                    m.pivot('Impact',end,b)
