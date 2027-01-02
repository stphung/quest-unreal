"""Western heights, Cinder and Skyspire. Wing tips lag the arm so a stroke
can fold at the wrist or open individual feathers for a braking flare."""
from .skin import *
from .bloom import tint, satin, curve, quilt
from .gouache import stroke, scale, fluted
from .flight_plumage import torso, talons, vane, membrane, plumes
from .flight_heads import beak, maw


def wings(m,parent,h,web,coat,trim,edge,scale=1.,*,ember=False):
    # Keep the smaller auxiliary wings on the hybrid, knight and rift
    # families independent from the broad flight silhouettes.
    _pair(m,parent,h,web,coat,trim,edge,scale,'drake' if ember else None)


def _pair(m,parent,h,web,coat,trim,edge,scale,kind):
    h=V(h)
    for s,side in SIDES:
        def v(x,y,z):return h+V((x,y*s,z))*scale
        a,b,c,d=v(4,21,12),v(37,61,46),v(22,102,92),v(84,147,112)
        arm=m.bone('Flight'+side,a,b,parent)
        wrist=m.bone('Wrist'+side,b,c,arm)
        fan=m.bone('Fan'+side,c,d,wrist)
        if kind:
            # Only the flight feathers continue to the tip of Fan.
            # The drake's leading finger follows its curved spar instead.
            if web:
                m.sweep([arm,arm,wrist,wrist,fan],[a,a.lerp(b,.63),b,b.lerp(c,.61),c],
                        [15,12,13,9,8],satin(edge,.85),16,5)
            else:
                m.sweep([arm,arm,wrist,wrist,fan],[a,a.lerp(b,.63),b,c,d],
                        [15,12,13,9,2],satin(edge,.85),16,5)
            cover=membrane if web else plumes
            cover(m,v,(a,b,c,d),(arm,wrist,fan),s,kind,coat,trim,edge,scale)
            continue
        # Auxiliary wings share a tunic colour on several bipeds. Follow
        # the membrane or pinions onto the leading edge of the wing.
        cover = 'Skin' if web else 'Feather'
        m.sweep([arm,arm,wrist,wrist,fan],[a,a.lerp(b,.63),b,c,d],[15,12,13,9,3],Coat(cover, coat),16,5)
        m.sweep([arm,wrist,fan],[a,b,c],[6,8,5],trim,12,5)
        m.oval(wrist,b,(13,14,13),edge,n=17)
        if web:
            m.horn(fan,c,c+V((-11,s*6,13)),c+V((-18,s*8,29)),7,IVORY)
            # The membrane spans the elbow, wrist and four fingers.
            fanbase=[a,b,c,c,c,c]
            tips=[v(71,22,4),v(112,50,11),v(143,80,28),
                  v(159,111,58),v(149,146,89),v(121,178,136)]
            roots=[arm,wrist,fan,fan,fan,fan]
            for i,(p,q) in enumerate(zip(fanbase,tips)):
                center=p.lerp(q,.5)+UP*13
                m.sweep(roots[i],[p,center,q],[8,5.6,.65],edge,12,5)
                m.horn(roots[i],q.lerp(center,.24),q,q+(q-center).normalized()*10,3,trim)
                if i:
                    first = len(m.coords)
                    for j in range(9):
                        u=j/8
                        start=fanbase[i-1].lerp(p,u)
                        end=tips[i-1].lerp(q,u)+V((-14,0,16))*sin(pi*u)
                        bind=blend(roots[i-1],roots[i],u) if roots[i-1]!=roots[i] else roots[i]
                        for k in range(9):
                            t=k/8
                            pos=start.lerp(end,.08+.92*t)+UP*(13*sin(t*pi)-10*sin(u*pi)) + ACROSS*s*3*sin(u*pi)
                            ix=m.vertex(pos,trim if k==8 else coat,bind,.7+.44*t-.12*cos(2*pi*u))
                            if j and k:m.faces.append((ix-10,ix-9,ix,ix-1))
                    m.coat_since(first, 'Skin')
        else:
            first = len(m.coords)
            # Distinct primaries, secondaries and the brighter covert band.
            n=V((-.14,s*.78,-.63)).normalized()
            for i in range(12):
                u=i/11
                start=(a.lerp(b,u*2) if u<=.5 else b.lerp(c,2*u-1))
                bind=arm if i<5 else wrist if i<9 else fan
                tip=v(82+64*sin(2.15*u),34+145*u,-8+141*u*u)
                if i>=9:start=c.lerp(d,(i-9)*.16)
                mid=start.lerp(tip,.49)+V((6,3*s,16))
                m.blade(bind,start,mid,tip,15*scale,trim if i%4==0 else coat,edge,n)
                m.blade(bind,start+UP*5,mid*.67+start*.33+UP*13,
                        start.lerp(tip,.61)+UP*9,13*scale,edge,trim,n)
            for i in range(5):
                p=c.lerp(d,.17*i)
                m.blade(fan,p,p+V((18,21*s,28)),v(86+13*i,172+6*i,148-3*i*i),
                        11*scale,edge if i<3 else coat,trim,n)
            m.coat_since(first, 'Feather')

# Body, primaries, trim, ventral scales, iris.
LIVERY={
    'eagle':(0x6f4131,0x382234,0xe79c37,0xffebaf,SUN),
    'bat':(0x44305a,0x7c3360,0xdb6550,0x30243c,FIRE),
    'condor':(0x252539,0x393346,0xc84226,0xe5c994,SUN),
    'roc':(0x253953,0x314868,0xe4b259,0xffedbe,ICE),
    'stormhawk':(0x194e65,0x20314e,0x5cdbdf,0xd9fbf3,ICE),
    'phoenix':(0xb5252c,0xe14613,0xffd33c,0xff8f12,FIRE),
    'drake':(0x733240,0xa53b28,0xf48234,0xfbba4c,FIRE),
    'frost':(0x395683,0x2e80ba,0x72efff,0x92c5e7,ICE),
    'storm':(0x19304e,0x175970,0x84edff,0xc2be89,ICE),
    'wyrm':(0x5d192a,0x872b22,0xf67914,0xf2a542,FIRE),
    'wyvern':(0x235657,0x2c766c,0xddbb56,0xb4cf84,SUN),
    'gargoyle':(0x585371,0x3c354b,0xc47a54,0x827987,FIRE)
}


def rudder(m,origin,body,coat,trim):
    path=[origin+V(w) for w in [(0,0,0),(38,0,-10),(75,0,-6),(104,0,7),(132,0,4),(154,0,-20)]]
    keys=[]
    radius=[23,19,15,11,9,5]
    for i,(a,b) in enumerate(zip(path,path[1:])):
        key=m.bone(f'Rudder{i}',a,b,keys[-1] if keys else body)
        keys.append(key)
        top=a+UP*(radius[i]*.67)
        fluted(m,key,[top,top+V((9,0,12)),top+V((22,0,19))],[8,6,.26],
               coat,trim,n=11,steps=4,rings=2)
        for s,_ in SIDES:
            for j in range(2):
                offset=V((0,s*(radius[i]-.61),radius[i]*(.28-.61*j)))
                start=a+offset
                end=b+offset*.78+UP*(-5+6*j)
                scale(m,key,start,end,ACROSS*s,radius[i]*.56,coat,
                      tint(coat,trim,.56 if not j else .31),ridge=3.6,rows=5)
    m.sweep(keys+[keys[-1]],path,radius,coat,18,5)
    # A recurved arrowhead is part of the last control's silhouette.
    for s,_ in SIDES:
        scale(m,keys[-1],path[-2],path[-1]+V((38,0,-14)),s*ACROSS,16,
              coat,trim,ridge=5.1,arc=.0,rows=12)
    for i in (-1,1):
        p=path[-2].lerp(path[-1],.62)
        stroke(m,keys[-1],p,p+V((21,0,i*24-9)),p+V((33,0,i*23-13)),
               8,coat,trim,ACROSS,bend=.61,leaf=True)


def train(m,kind,origin,body,coat,trim,belly):
    phoenix=kind=='phoenix'
    fan=m.bone('Train',origin,origin+V((70,0,-11)),body)
    for i in range(9):
        j=i-4
        tail=origin+V((123-abs(j)*13,11*j,-23+11*j))
        bend=origin.lerp(tail,.43)+UP*(13 if j<=0 else 22)
        normal=V((-.12,-.82,.76)).normalized()
        vane(m,fan,origin,bend,tail,16,coat,trim if i%3 else belly,normal,
             bar=.31,curl=.24,flame=phoenix)
        vane(m,fan,origin,bend+normal*12,origin.lerp(tail,.64)+normal*6,
             15,coat,trim,normal,curl=.27,rows=9)
        if phoenix and i%2:
            flare=m.pivot(f'Flare{i}',tail,fan)
            # Root the fire in the last flight feather. The taper
            # continues through the joint as each wisp changes pitch.
            path=[tail.lerp(origin,.31)+UP*7,tail,tail+V((28,0,-17)),
                  tail+V((63,0,2+2*j)),tail+V((86,0,6-j)),tail+V((108,0,j*3))]
            def ribbon(t,u):
                f=5*t
                x=2*u-1
                p=curve(path,f)
                axis=(curve(path,f+.003)-curve(path,f-.003)).normalized()
                perp=axis.cross(-ACROSS).normalized()
                flare_width=(.016+sin(pi*(.03+t*.97))**.81)*(14+4.1*cos(16*t+j))
                p+=flare_width*(perp*x-ACROSS*(.23+.21*cos(3.7*x+t*7)))
                heat=.21+.59*(1-abs(x))**1.7+.24*t+.11*sin(12*t+j+5*x)
                color=tint(0xb21b31,0xff9421,heat*1.2)
                color=tint(color,0xffdf44,(heat-.56)*1.91)
                bind=blend(fan,flare,min(1.,f))
                return p,(color,.74,0.,.034+.39*heat),bind,.83+.19*cos(x*6-t*2)
            quilt(m,24,10,ribbon)
            for off in (-1,1):
                a=path[1]-ACROSS*2
                mid=path[2]+UP*(off*21-3)-ACROSS*6
                tip=path[3]+UP*(off*17)+FRONT*(7+off*9)
                vane(m,flare,a,mid,tip,7.8,0xc62622,0xffbd21,-ACROSS,
                     curl=off*.21,flame=True,rows=13)
            vane(m,flare,path[2],path[3]+UP*24,path[4]+V((3,0,19)),
                 7.9,0xe54416,0xffc524,-ACROSS,curl=.21,flame=True,rows=11)


def raptor(m,kind):
    p,flight,t,belly,eye=LIVERY[kind]
    bat=kind=='bat'
    wyrm=kind in ('drake','frost','storm','wyrm','wyvern','gargoyle')
    m.substrate = 'Rock' if kind == 'gargoyle' else 'Scales' if wyrm else 'Skin' if bat else 'Feather'
    m.materials[eye] = 'Rune'
    origin=V((42,0,73))
    chest=V((-19,0,101))
    neck=V((-36,0,116))
    h=V((-79,0,124) if wyrm else (-51,0,125))
    body=m.bone('Body',origin,chest,'Root')
    shoulder=m.bone('Breast',chest,neck)
    n=m.bone('Neck',neck,h,shoulder)
    torso(m,kind,wyrm,origin,chest,neck,h,body,shoulder,n,p,belly,t)
    _pair(m,shoulder,chest,wyrm or bat,flight,t,p,.82 if bat else 1.05 if wyrm else .94,kind)
    if wyrm or bat:
        maw(m,kind,n,shoulder,h,neck,p,t,belly,eye)
        if wyrm:
            rudder(m,origin,body,p,t)
    else:
        beak(m,kind,n,h,p,t,belly,eye)
        train(m,kind,origin,body,flight,t,belly)
    talons(m,kind,wyrm,p,t)
