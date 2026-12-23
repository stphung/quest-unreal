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


# Three related hunters. The same chitin runs from the cheek, over the
# shoulder and down the shin. Rim, socket, shell, old dentine and bone.
CARAPACE={
    'render': (0xbc4941,0x241426,0x683544,0x925443,IVORY),
    'maw': (0xd85b47,0x321326,0x863344,0x96523c,IVORY),
    'scar': (0xff7934,0x2b1829,0x843134,0xad4020,0xffb349),
}


def scute(m,bone,seat,s,outline,depth,dye,edge):
    """Bevel a closed shield of chitin, with a dark lip beneath the next scale."""
    axis=ACROSS*s
    corners=[V((x,0,z)) for x,z in outline]
    # Round the cut without blurring the silhouette when viewed in profile.
    rim=[]
    for i,v in enumerate(corners):
        rim.extend((v.lerp(corners[i-1],.13),v.lerp(corners[(i+1)%len(corners)],.13)))
    if sum(a.cross(b).dot(axis) for a,b in zip(rim,rim[1:]+rim[:1]))<0:
        rim.reverse()
    back=m.vertex(seat-axis*depth,dye,bone,.31)
    for k,(width,height,paint,value) in enumerate((
            (.76,-.8,dye,.36),(1,-.07,dye,.44),(.97,.08,edge,.46),
            (.87,.34,edge,1.03),(.77,.42,dye,.82),(.43,.84,dye,1.21))):
        start=len(m.coords)
        for offset in rim:
            light=.89+.64*offset.normalized().z-.18*offset.normalized().x
            m.vertex(seat+offset*width+axis*(height*depth),paint,bone,value*light)
        if k:
            m.band(start-len(rim),len(rim))
        else:
            for i in range(len(rim)):
                m.faces.append((back,start+(i+1)%len(rim),start+i))
    apex=m.vertex(seat+axis*depth+UP*depth*.24,dye,bone,1.25)
    for i in range(len(rim)):
        m.faces.append((apex,start+i,start+(i+1)%len(rim)))


def ivory_tine(m,bone,root,bow,tip,width,palette,shade=1.,n=12):
    """Warm root in the socket, worn through to pale ivory at the point."""
    first=len(m.coords)
    m.horn(bone,root,bow,tip,width,palette[-1],n)
    stain_horn(m,first,root,tip,palette,shade)


def stain_horn(m,first,root,tip,palette,shade=1.):
    stain=pigment(palette[-2])[0]
    direction=tip-root
    for i in range(first,len(m.coords)):
        t=max(0.,min(1.,(m.coords[i]-root).dot(direction)/direction.length_squared))
        wear=min(1.,1.44*t)
        dye=V(m.colors[4*i:4*i+3])
        m.colors[4*i:4*i+3]=stain.lerp(dye,wear)*shade*(.85+.15*wear)
        # A burnished tip catches a broad highlight. Leave sockets matte.
        rough,metal,glow,spec=m.finish[i]
        m.finish[i]=(rough-.15*wear,metal,glow,spec)


def fangs(m,top,jaw,p,radius,kind,s):
    palette=CARAPACE[kind]
    edge,dark,plate,root,bone=palette
    scale=min(1.,radius)
    def armor(part,x,y,z,outline,d,paint,lip):
        scute(m,part,p(x,y*s,z),s,[(a*radius,b*radius) for a,b in outline],
              d*radius,paint,lip)
    m.sweep(top,[p(-63,20*s,4),p(-51,32*s,5),p(-33,40*s,5),p(-14,41*s,1)],
            [2,4,5,1],plate,13,4)
    m.sweep(jaw,[p(-61,20*s,-22),p(-48,32*s,-21),p(-28,38*s,-21),p(-9,37*s,-15)],
            [2,3.5,5,1],plate,13,4)
    # The upper canines ride outside the lower cutters. Gaps expose the
    # interior in an open bite instead of reading as a single pale band.
    for x,y,length,width in [(-63,21,16,4.1),(-54,30,34,6.6),(-42,36,14,4.5),
                             (-33,39,12,3.8),(-24,40,22,5.4)]:
        y*=s
        ivory_tine(m,top,p(x,y,4),p(x-2,y*1.13,-5-length*.28),
                   p(x+4,y*1.13,-length),width*scale,palette,1. if s<0 else .44)
    for x,y,height in [(-59,23,-4),(-46,30,-8),(-37,34,-7),(-29,36,-6),(-19,39,1)]:
        y*=s
        ivory_tine(m,jaw,p(x,y,-23),p(x-3,y*1.12,-15),
                   p(x-2,y*1.13,height),4.3*scale,palette,.87 if s<0 else .38)
    # A broken lower ridge follows the hinge independently of the skull.
    armor(jaw,-28,34,-28,[(-31,2),(-10,6),(7,11),(22,18),(25,-1),
                          (11,-12),(-13,-15)],9,plate,root)
    ivory_tine(m,jaw,p(-33,s*40,-31),p(-5,s*49,-38),
               p(14,s*46,-23),5*scale,palette,.81)
    armor(top,-8,37,18,[(-25,-6),(-14,17),(15,29),(35,18),(22,4),
                        (31,0),(6,-11),(-8,-20)],12,plate,edge)
    armor(top,-39,35,19,[(-21,1),(-9,10),(7,13),(20,7),(20,-11),
                         (4,-12),(-11,-6)],10,dark,root)
    if kind=='render':
        # The attack cue is the amber eye and its reflecting edge above.
        m.eye(top,p(-43,41*s,16),s,SUN,1.14*radius,False)
        m.oval(top,p(-48,50*s,15),V((2.1,1.5,4.7))*radius,INK,.1,16)
    elif kind=='scar':
        # A narrow vent, echoing the hot seams on the furnace boss.
        m.sweep(top,[p(-56,43*s,14),p(-43,46*s,17),p(-28,45*s,25)],
                [.4,3.1,.3],FIRE,11,4)
    else:
        # Bone Maw hunts without eyes. A bony ridge guards the snout.
        ivory_tine(m,top,p(-27,43*s,19),p(-44,48*s,13),p(-58,43*s,10),
                   5,palette,.73)
    # Raised brow and cheek guard flow into a swept horn.
    armor(top,-20,43,33,[(-42,-15),(-16,6),(7,18),(38,29),(23,5),
                         (10,-3),(-23,-13)],8,plate,edge)
    m.sweep(top,[p(-63,20*s,8),p(-55,42*s,18),p(-29,48*s,32),p(-3,46*s,51)],
            [4,4,7,.4],plate,15,4)
    m.sweep(top,[p(-65,22*s,8),p(-56,47*s,20),p(-30,55*s,34),p(-3,47*s,52)],
            [.3,1.7,2.9,.3],edge,11,4)
    if kind=='maw':
        i=len(m.coords)
        m.sweep(top,[p(-9,31*s,26),p(11,s*51,43),p(27,49*s,67),p(13,41*s,84)],
                [13,10,6,.2],bone,13,4)
        stain_horn(m,i,p(-9,31*s,26),p(13,41*s,84),palette)
    elif kind=='scar':
        crystal(m,top,p(-11,31*s,29),p(38,59*s,83),14,edge,bone)
        m.sweep(top,[p(-4,43*s,38),p(8,47*s,51),p(26,56*s,67)],
                [1,2.1,.22],FIRE,10,3)
    else:
        ivory_tine(m,top,p(-4,44*s,35),p(18,48*s,54),
                   p(38,59*s,83),11,palette)
        m.sweep(top,[p(-4,42*s,32),p(6,46*s,43),p(26,53*s,69)],
                [(14,14),(15,11),.4],edge,15,4)


def shell_ribs(m,body,keel,s,kind):
    palette=CARAPACE[kind]
    edge,dark,plate=palette[:3]
    # Lay the rear scales first. The cinder family's upper ribs leave
    # space for the furnace's larger bellows around the same sternum.
    for i in range(3,-1,-1):
        part=keel if i==0 else 'Body'
        a=body+V((i*22-37,s*(51-3*max(i-1,0)),10+5*sin(i)))
        # Dark return underneath each overhanging rib. This is the
        # leading edge of the next abdominal plate when the body coils.
        scute(m,part,a-UP*14,s,[(-13,6),(-2,23),(19,15),(16,-1),(3,-19),
                                 (-21,-27),(-11,-10)],6,dark,plate)
        scute(m,part,a,s,[(-15,5),(-6,27),(11,32-i*3),(34,23-i*2),(23,7),
                           (30,4),(3,-14),(-12,-10)],9,plate,edge)
        q=a+V((-2,5*s,2))
        ivory_tine(m,part,q,q+V((-2,3*s,-26)),
                   q+V((-20,0,-48+5*i)),6.8,palette,.74-.075*i)
        if kind=='scar':
            m.sweep(part,[q+UP*3,q+V((7,s*4,14)),q+V((21,0,20))],[.3,1.6,.2],FIRE,8,3)
    # Raised marking on the main collar. Keep the hollow under the chin.
    scute(m,keel,body+V((-48,47*s,18)),s,
          [(-14,15),(-6,31),(10,41),(31,29),(16,5),(19,-11),(3,-20),(-12,-5)],
          12,dark,plate)


def greave(m,leg,shin,toe,a,b,c,s,kind):
    palette=CARAPACE[kind]
    edge,dark,plate=palette[:3]
    m.sweep(leg,[a,a.lerp(b,.39),a.lerp(b,.74),b],[15,19,15,10],plate,18)
    m.sweep(shin,[b,b.lerp(c,.36)+V((7,4*s,0)),b.lerp(c,.68),c],
            [12,14,9,7],dark,16)
    # A pointed spur rides the ankle as it folds back under the haunch.
    m.sweep(shin,[b,b.lerp(c,.35)+V((6,10*s,0)),b.lerp(c,.64)+V((5,8*s,0)),c+ACROSS*7*s],
            [10,12,9,.7],RIFTS[kind][2],16,4)
    m.sweep(shin,[b,b.lerp(c,.41)+V((3,20*s,0)),b.lerp(c,.94)+ACROSS*8*s],
            [4,2.4,.3],edge,11,4)
    scute(m,leg,b+ACROSS*11*s,s,[(-16,1),(-9,14),(5,15),(15,8),(11,-6),
                                  (2,-17),(-12,-9)],8,plate,edge)
    ivory_tine(m,leg,b-ACROSS*5*s,b+V((11,s*14,13)),b+V((26,26*s,21)),9,palette,.9,10)
    m.sweep(toe,[c+UP*8,c+FRONT*8,c+FRONT*23-UP*7],[8,11,3],dark,13)
    ivory_tine(m,toe,c+FRONT*11,c+V((-22,0,-2)),c+V((-33,0,-10)),6,palette)
    ivory_tine(m,toe,c+V((-6,7*s,-1)),c+V((-16,11*s,-2)),c+V((-24,14*s,-10)),5,palette,.75)


def sickle(m,arm,guard,knife,a,b,c,d,s):
    """Folding mantis arm. The cutting edge and the amber groove run on
    the same contour so the guard cannot pull them off the attack pivot."""
    palette=CARAPACE['render']
    edge,dark,plate=palette[:3]
    m.sweep(arm,[a,a.lerp(b,.45),b],[18,19,11],dark,20,5)
    m.sweep(arm,[a,a.lerp(b,.52)+ACROSS*s*14,b],[13,11,5],plate,18)
    scute(m,arm,a+ACROSS*s*18,s,[(-16,8),(-10,19),(6,23),(19,13),
                                  (21,0),(6,-16),(-13,-6)],9,plate,edge)
    m.sweep(guard,[b,b.lerp(c,.33),c],[14,19,12],dark,18)
    scute(m,guard,b+ACROSS*s*13,s,[(-21,7),(-8,17),(10,14),(20,2),
                                    (9,-17),(-9,-14)],9,plate,edge)
    scute(m,guard,b.lerp(c,.59)+ACROSS*s*15,s,
          [(-28,12),(-9,21),(15,17),(28,9),(20,-3),(23,-9),(-8,-15),(-31,-9)],
          8,plate,edge)
    for j,h in enumerate((49,38,28)):
        q=b.lerp(c,j*.31)
        ivory_tine(m,guard,q,q+V((0,9*s,21)),
                   q+V((14,13*s,h)),9-j,palette,.93,10)
    cutting_edge(m,knife,c,d,s)
    scute(m,knife,c+ACROSS*10*s,s,[(-15,6),(-6,15),(8,16),(16,3),
                                    (9,-9),(-5,-21)],7,dark,edge)


def cutting_edge(m,knife,c,d,s):
    # Shape the groove and contrasting bevels in one section. The long
    # edge converges at the original tip, passing through the hit marker.
    a=c+V((-29,0,-28))
    curve=[(c,16),(c+V((-16,0,-12)),20),(a,19),(a+V((-7,0,-16)),17),
           (d+V((-5,0,20)),14),(d,9),(d+V((0,0,-12)),5),(d+V((-3,0,-25)),.3)]
    # Segment the curved edge densely enough for an overhead wind-up.
    stations=[V((*p,r)) for p,r in curve]
    points=[]
    for i,(u,v) in enumerate(zip(stations,stations[1:])):
        left=u+(v-stations[max(i-1,0)])/6
        right=v-(stations[min(i+2,len(stations)-1)]-u)/6
        for t in (0.,.25,.5,.75):
            a=1.-t
            points.append(u*(a*a*a)+left*(3*a*a*t)+right*(3*a*t*t)+v*(t*t*t))
    points.append(stations[-1])
    root,bone=CARAPACE['render'][-2:]
    warm=0xe4b277
    fine=SUN if s<0 else warm
    # Camera-side and back bevels share the same sharpened outline.
    profile=[(0,-1,root),(.41,-.91,warm),(.53,-.53,root),(.49,-.39,warm),
             (.48,-.3,fine),(.50,-.23,root),(.53,.07,warm),(.35,.49,bone),
             (.31,.5,root),(.24,.61,bone),(.08,.94,bone),(0,1,bone)]
    profile+=[(-y,x,paint) for y,x,paint in profile[-2:0:-1]]
    for i,p in enumerate(points):
        delta=points[min(i+1,len(points)-1)]-points[max(i-1,0)]
        side=delta.to_3d().normalized().cross(ACROSS)
        # Hold the trailing claw in shadow to separate the two in profile.
        gain=(1. if s<0 else .58)*(.58+.52*min(1.,i/8.))
        idx=len(m.coords)
        for y,x,dye in profile:
            m.vertex(p.to_3d()+(ACROSS*y+side*x)*p.w,dye,knife,gain)
        if i:
            m.band(idx-len(profile),len(profile))
        else:
            m.faces.append(tuple(reversed(range(idx,idx+len(profile)))))
    m.faces.append(tuple(range(idx,idx+len(profile))))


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
        if kind in CARAPACE:
            fangs(m,top,jaw,p,radius,kind,s)
            continue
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
            part=keel if j<2 else 'Body'
            if kind in CARAPACE:
                ivory_tine(m,part,a,a+V((17,0,35-j*4)),
                           a+V((37,0,65-j*6)),17-j,CARAPACE[kind],1. if j%2 else .46)
            else:
                m.sweep(part,[a,a+V((18,0,29)),a+V((37,0,65-j*6))],
                        [(18,16),(11,13),1],ivory if j%2 else under,14)
    for s,side in SIDES:
        if kind in CARAPACE:
            shell_ribs(m,body,keel,s,kind)
        else:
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
            if kind in CARAPACE:
                greave(m,leg,shin,toe,a,b,c,s,kind)
                continue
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
            if kind=='render':
                sickle(m,arm,guard,knife,a,b,c,d,s)
            else:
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
