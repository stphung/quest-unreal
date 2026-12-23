"""Western heights, Cinder and Skyspire. Wing tips lag the arm so a stroke
can fold at the wrist or open individual feathers for a braking flare."""
from .skin import *
from .wild import jaw

# Ember drakes grow the same layered keratin on their crown, lower jaw
# and wing thumbs. Shading follows the curve of each plate into its tip.
def _scute(m,bone,points,radii,base,tip,*,horn=False):
    n=16 if horn else 12
    steps=5
    first=len(m.coords)
    m.sweep(bone,points,radii,0xffffff,n,steps)
    root,light=pigment(base)[0],pigment(tip)[0]
    rows=(len(points)-1)*steps
    for i in range(rows+1):
        u=i/rows
        for j in range(n):
            a=tau*j/n+.37*u
            amount=min(1.,max(0.,(u-.15-.085*cos(3*a))*1.45))
            at=(first+i*n+j)*4
            grain=.91+.12*cos(4*a)+.068*sin(7*a-u)
            if horn:
                # Two interrupted growth lines curve around the horn.
                r=u+.07*sin(2*a)
                grain*=1-.43*max(0.,1.-min(abs(r-.28),abs(r-.45))*17)
            m.colors[at:at+3]=root.lerp(light,amount**1.65)*(grain*m.colors[at])


def _ember_elbow(m,wrist,b,s):
    # A broad outer elbow tapers onto the leading edge. Its trailing
    # scales overlap the upper arm even with the wrist fully folded.
    def p(x,y,z):return b+V((x,y*s,z))
    _scute(m,wrist,[p(-8,-9,-9),p(-1,2,0),p(9,10,9),p(19,13,19)],
           [(11,11),(14,14),(9,10),.25],0x762337,0xc75027)
    _scute(m,wrist,[p(-9,4,-8),p(-1,14,-2),p(9,19,2),p(17,17,7)],
           [5,6,4,.28],0x902036,0xff9c3b)


def _ember_thumb(m,fan,c,s):
    # The fan rolls almost edge-on as the wings tuck. Sweep the exposed
    # hook back over the web so it can't foreshorten to a circular pin.
    def p(x,y,z):return c+V((x,y*s,z))
    _scute(m,fan,[p(-2,0,-2),p(-6,4,8),p(-11,2,19),p(-6,1,30),p(5,0,36)],
           [(8,7),(10,11),(7,7),3,.23],0x722137,0xffca75,horn=True)
    _scute(m,fan,[p(-7,0,0),p(4,6,10),p(16,9,13),p(26,7,18)],
           [5,(7,8),5,.25],0x7f2a24,0xec7c36)
    _scute(m,fan,[p(-6,2,7),p(2,12,6),p(19,22,10)],
           [(6,5),5,.28],0x9a3323,0xe98432)


def _ember_crown(m,head,chin,shoulder,h,neck):
    # The chin, including its ventral keel, travels with the lower teeth.
    # Stay behind the original leading fang at every stage of the bite.
    def v(x,z):return h+V((x,0,z))
    _scute(m,chin,[v(-9,-10),v(-26,-18),v(-46,-20),v(-58,-18),v(-62,-14)],
           [(18,8),(24,9),(20,10),(13,8),(8,3)],0x762037,0xe57832)
    _scute(m,chin,[v(-56,-22),v(-52,-30),v(-43,-37),v(-32,-40)],
           [(11,6),(8,7),4,.24],0x923920,0xffc263)
    for s,_ in SIDES:
        def p(x,y,z):return h+V((x,s*y,z))
        # Offset the rear horn in elevation and reach, so the pair
        # stays distinct in profile when the breast rolls into a bank.
        far=s>0
        _scute(m,head,[p(-6,19,18),p(1,27,32),p(11,37,52) if far else p(18,37,43),
                       p(16,42,69) if far else p(48,37,48),
                       p(28,34,82) if far else p(65,29,61)],
               [(10,13),(13,15),(10,10),(5,6),.22],0x88332c,0xffe5a9,horn=True)
        _scute(m,head,[p(-7,23,3),p(7,34,16),p(29,41,26),p(48,40,34)],
               [(9,13),(10,14),(6,8),.24],0x732238,0xffa03c)
        _scute(m,head,[p(-11,19,-3),p(2,28,0),p(23,33,5),p(41,28,15)],
               [(7,10),(10,10),(6,6),.24],0x812a24,0xe6692c)
        _scute(m,head,[p(-11,28,4),p(0,40,11),p(25,46,19)],
               [(4,5),5,.24],0x9e382b,0xff9421)
        _scute(m,chin,[p(-56,11,-19),p(-42,19,-22),p(-23,23,-20),p(-11,19,-14)],
               [(2,3),(3,4),(3,5),.24],0xd95627,0xff9a41)
        # A rising run of dark roots ties the crest into the shoulders.
        for j,height in enumerate((42,38,29,19)):
            a=neck+V((j*16-15,s*9,18-4*j))
            _scute(m,shoulder,[a,a+V((10,7*s,16)),a+V((29,9*s,height))],
                   [(8,11),7,.24],0x722139,0xf48330)


def wings(m,parent,h,web,coat,trim,edge,scale=1.,*,ember=False):
    h=V(h)
    for s,side in SIDES:
        def v(x,y,z):return h+V((x,y*s,z))*scale
        a,b,c,d=v(4,21,12),v(37,61,46),v(22,102,92),v(84,147,112)
        arm=m.bone('Flight'+side,a,b,parent)
        wrist=m.bone('Wrist'+side,b,c,arm)
        fan=m.bone('Fan'+side,c,d,wrist)
        m.sweep([arm,arm,wrist,wrist,fan],[a,a.lerp(b,.63),b,c,d],[15,12,13,9,3],coat,16,5)
        m.sweep([arm,wrist,fan],[a,b,c],[6,8,5],trim,12,5)
        if ember:
            _ember_elbow(m,wrist,b,s)
        else:
            m.oval(wrist,b,(13,14,13),edge,n=17)
        if web:
            if ember:
                _ember_thumb(m,fan,c,s)
            else:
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
        else:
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

def raptor(m,kind):
    p,flight,t,belly,eye=LIVERY[kind]
    bat=kind=='bat'
    wyrm=kind in ('drake','frost','storm','wyrm','wyvern','gargoyle')
    crest=kind in ('phoenix','stormhawk','roc','wyrm','storm','frost')
    origin=V((42,0,73))
    chest=V((-19,0,101))
    neck=V((-36,0,116))
    h=V((-79,0,124) if wyrm else (-51,0,125))
    body=m.bone('Body',origin,chest,'Root')
    shoulder=m.bone('Breast',chest,neck)
    n=m.bone('Neck',neck,h,shoulder)
    m.sweep([body,body,shoulder,n,n],[origin+V((24,0,-9)),origin,chest,neck,h],
            [(11,15),(28,30),(46,47),(32,35),(17,21)],p,24,6)
    m.sweep([body,body,shoulder,n],[origin,origin+V((-19,0,-17)),chest+V((-22,0,-23)),h-UP*6],
            [(15,12),(24,15),(33,22),19],belly,20,4)
    ember=kind=='drake'
    wings(m,shoulder,chest,wyrm or bat,flight,t,p,.82 if bat else 1.05 if wyrm else .94,ember=ember)
    v=lambda x,y,z:h+V((x,y,z))
    if wyrm or bat:
        head,chin=jaw(m,n,h,p,t,eye,snout=.52 if bat else 1.11)
        if ember:
            _ember_crown(m,head,chin,shoulder,h,neck)
        for s,side in SIDES:
            if bat:
                base=v(0,15*s,14)
                b=m.pivot('Ear'+side,base,head)
                for off,color,width in [(0,p,21),(4,t,15)]:
                    m.blade(b,base+ACROSS*off*s,v(12,28*s,52),v(11,39*s,84),width,color,belly)
            elif not ember:
                for j in range(3):
                    a=v(-6,21*s,21-j*14)
                    m.horn(head,a,a+V((23,19*s,28-j*3)),a+V((72,j*7*s,61-j*14)),11,IVORY if j==0 else t)
                for i in range(5):
                    a=neck+V((i*14-17,s*7,18-4*i))
                    m.horn(shoulder,a,a+V((10,s*8,19)),a+V((32,s*8,37)),10,t)
        if wyrm:
            path=[origin+V(w) for w in [(0,0,0),(38,0,-10),(75,0,-6),(104,0,7),(132,0,4),(154,0,-20)]]
            keys=[]
            for i,(a,b) in enumerate(zip(path,path[1:])):
                key=m.bone(f'Rudder{i}',a,b,keys[-1] if keys else body)
                keys.append(key)
                m.horn(key,a,a+V((6,0,16)),a+V((21,0,30)),8,t)
            m.sweep(keys+[keys[-1]],path,[23,19,15,11,9,5],p,18,5)
            m.blade(keys[-1],path[-2],path[-1],path[-1]+V((38,0,-14)),17,t,eye)
    else:
        head=m.bone('Head',h,v(-45,0,8),n)
        mask=t if kind=='condor' else belly
        m.oval(head,v(0,0,9),(38,32,35),mask,.17,28)
        m.sweep(head,[v(-13,0,7),v(-39,0,7),v(-57,0,1),v(-63,0,-16)],
                [(17,15),(21,14),(10,11),.5],0xfb9f21,19,5)
        low=m.bone('Bill',v(-12,0,-8),v(-52,0,-12),head)
        m.sweep(low,[v(-11,0,-8),v(-36,0,-10),v(-59,0,-6)],[12,(16,7),1],0xdb6418,14,4)
        for s,side in SIDES:
            m.eye(head,v(-25,s*22,16),s,eye,.88)
            m.horn(head,v(-36,18*s,22),v(-19,23*s,33),v(29,26*s,51),9,p)
            for i in range(5):
                a=v(-9,s*22,14-i*8)
                m.blade(head,a,a+V((24,12*s,1)),a+V((43,s*6,-12-i*4)),11,mask,t,ACROSS*s)
            for j in range(5):
                a=chest+V((-18,30*s,20-j*9))
                m.blade(shoulder,a,a+V((18,10*s,4)),a+V((51,8*s,-21-j*4)),12,p,belly,ACROSS*s)
        fan=m.bone('Train',origin,origin+V((70,0,-11)),body)
        for i in range(9):
            j=i-4
            tail=origin+V((123-abs(j)*13,11*j,-23+11*j))
            m.blade(fan,origin,origin.lerp(tail,.41)+UP*16,tail,13,flight if i%3 else t,belly)
            if kind=='phoenix' and i%2:
                tip=m.pivot(f'Flare{i}',tail,fan)
                m.sweep(tip,[tail,tail+V((35,0,-19)),tail+V((74,0,8)),tail+V((108,0,0))],
                        [6,9,5,.5],FIRE,11)
    if crest and not wyrm:
        for i in range(5):
            a=v(-6,6*(i-2),33)
            m.blade(head,a,a+V((18,0,34)),a+V((68+i*4,0,41-i*12)),12,t,eye)
    for s,side in SIDES:
        x=-29 if s<0 else -13
        a,b,c=V((6,19*s,79)),V((x,27*s,56)),V((x+8,27*s,30))
        thigh=m.bone('Rake'+side,a,b)
        leg=m.bone('Hock'+side,b,c,thigh)
        foot=m.bone('Talon'+side,c,c+FRONT*25,leg)
        m.sweep(thigh,[a,(a+b)*.5,b],[18,19,11],p,17)
        m.sweep(leg,[b,(b+c)*.5,c],[11,9,8],t,13)
        m.oval(foot,c,(14,13,10),t)
        for j in (-1,0,1):
            p0=c+V((-6,5*j,1))
            p1=c+V((-24,j*11,5))
            p2=c+V((-35,j*15,-12))
            m.sweep(foot,[p0,p1,p2,c+V((-31,j*15,-22))],[6,6,3,.4],IVORY,11,4)
        m.horn(foot,c,c+V((17,0,-7)),c+V((11,0,-19)),6,INK)
        if s<0 and not (wyrm or bat):
            m.pivot('Impact',c+V((-34,0,-14)),foot)
