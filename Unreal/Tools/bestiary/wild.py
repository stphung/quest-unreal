"""Original Meadow and Thicket beasts. Mouths have independent lower jaws.
Back plates, hood chevrons and leaf veins highlight the action line."""
from .skin import *
from .bloom import curve, quilt, tint, satin, quill
from .gouache import fluted, glass_eye, scale, stroke

GREEN,TEAL,LIME,RED,ROOT = 0x458531,0x124641,0xaac542,0xbb343c,0x603337

def jaw(m,parent,h,paint,trim,light,impact=True,snout=1,tag=''):
    h=V(h)
    upper=m.bone(tag+'Head',h,h+V((-45,0,8)),parent)
    hinge=h+V((-7,0,-7))
    lower=m.bone(tag+'Chin',hinge,h+V((-55,0,-18)),upper)
    def p(x,z,y=0):return h+V((x*snout,y,z))
    m.sweep(upper,[p(17,4),p(-5,9),p(-29,7),p(-50,4),p(-63,7)],
            [(11,16),(33,23),(31,17),(24,12),(11,6)],paint,24)
    m.sweep(lower,[hinge,p(-19,-15),p(-44,-18),p(-58,-14)],[(20,9),(24,9),(19,7),(10,3)],trim,18)
    m.sweep(lower,[hinge,p(-26,-8),p(-48,-12)],[(18,5),(19,6),(15,4)],GUM,14)
    m.oval(upper,p(-31,-5),(26*snout,26,5),GUM,.03,18)
    for s,side in SIDES:
        glass_eye(m,upper,p(-31,8,s*29),s,light,1.11)
        m.sweep(upper,[p(-51,12,s*22),p(-30,20,s*33),p(-1,31,s*29),p(14,39,s*22)],
                [1.7,5,8,.45],trim,16)
        m.horn(upper,p(-50,0,s*16),p(-56,-12,s*17),p(-50,-26,s*16),5,IVORY,14)
        m.oval(upper,p(-57,10,s*13),(6,3,2.4),INK,-.4,14)
        for i in range(3):
            x=-39+i*8
            m.horn(upper,p(x,-4,s*(20+i)),p(x,-8,s*(20+i)),p(x+3,-13,s*(19+i)),2.9,IVORY)
            m.horn(lower,p(x+4,-13,s*(16+i)),p(x+3,-9,s*(16+i)),p(x+1,-6,s*(16+i)),2.6,IVORY)
    if impact:m.pivot('Impact',p(-59,-9,-16),upper)
    return upper,lower


def brine_eel(m):
    m.substrate = 'Scales'
    """A continuous S through the shoulder. All crests and scales share
    weights with the spine so they can follow the undulation of the bite."""
    midnight,reef,aqua,lip,belly=0x171e45,0x235193,0x1887a0,0x59e2d1,0xa2ded5
    body=m.bone('Body',(47,0,29),(10,0,30),'Root')
    path=[(10,0,41),(22,0,63),(46,0,71),(57,0,96),(40,0,114),(12,0,114),(-15,0,107),(-40,0,97)]
    coil=[]
    for i,(a,b) in enumerate(zip(path,path[1:])):
        coil.append(m.bone('Coil'+str(i),a,b,coil[-1] if coil else body))
    tail=[path[0],(43,0,22),(85,0,26),(117,0,42),(142,0,48),(177,0,40)]
    curls=[body]
    for i,(a,b) in enumerate(zip(tail[1:],tail[2:])):
        curls.append(m.bone('Curl'+str(i),a,b,curls[-1]))
    spine=list(map(V,tail[:0:-1]+[(15,0,41),(28,0,61),(54,0,76),
                                  (59,0,97),(38,0,116),(12,0,117),(-15,0,109),(-41,0,98)]))
    radius=[3.2,8.,14.,17.,21.4,20.7,15.4,13.,16.,19.,22.,23.,18.]
    keys=curls[::-1]+coil+[coil[-1]]
    def frame(t):
        t=max(0.,min(12.,t))
        i=min(11,int(t))
        a,b=keys[i:i+2]
        slope=(curve(spine,t+.02)-curve(spine,t-.02)).normalized()
        return (curve(spine,t),slope.cross(ACROSS),curve(radius,t),
                blend(a,b,t-i) if a!=b else a)

    def sample(t,angle,lift=0):
        p,normal,r,bind=frame(t)
        return p+(ACROSS*.91*sin(angle)+normal*cos(angle))*(r+lift),bind

    # Indigo flank. An interrupted lateral line fades at the tail.
    def flank(u,v):
        t=u*12
        a=tau*v
        p,key=sample(t,a)
        c=sin(a)
        q=cos(a)
        dye=tint(midnight,reef,.37+.69*abs(c)+.16*sin(t*4+a))
        wave=.085*sin(8*t+q*3.7)
        dye=tint(dye,aqua,1.-min(1.,abs(q-wave+.12)*5.7))
        dye=tint(dye,belly,min(1.,max(0.,q-.53)*2.5))
        return p,satin(dye,.6),key,.95+.21*abs(c)+.064*cos(9*a+3*t)
    quilt(m,96,40,flank,True)

    for s,side in SIDES:
        for row in range(3):
            for j in range(14):
                pos=1.5+.73*j+row*.14
                def scute(u,v):
                    t=pos+.81*u
                    f=2*v-1
                    a=s*(1.32+.48*row+.31*f*(.1+sin(u*pi)**.69))
                    p,key=sample(t,a,1.63*sin(pi*u)**.8*(1.32-f*f)+.26)
                    top=reef if row==0 else aqua if row==1 else midnight
                    end=lip if row==1 else aqua
                    dye=tint(top,end,.22+.25*(1-u)+.4*(f<-.7)+.2*(u<.08))
                    return p,satin(dye,.58),key,.72+.32*(1-u)+.17*cos(6*f)
                quilt(m,6,5,scute,s>0)
        for i in range(16):
            p,key=sample(1.5+.65*i,1.06*s,1.)
            r=.86+.44*(i%3)
            m.oval(key,p,(1.4*r,r,r),satin(belly,.51),.27,9)
        quill(m,curls[-1],(129,s*2,43),(177,s*7,45+s*34),
              (213,0,42+s*41),16,reef,lip,ACROSS*s)
        fluted(m,curls[-1],[(143,0,46),(169,0,47+s*13),(195,0,43+s*29)],
               [3.3,2.,.3],aqua,lip,n=12)
    # Ray fans overlap on the outside of the coil. Keep the inside open
    # so a negative space separates the head from the return of the tail.
    for i in range(1,12):
        a,d,r,key=frame(i+.18)
        tangent=(curve(spine,i+.15)-curve(spine,i-.15)).normalized()
        height=16.+16.*sin(pi*i/12)
        if i in (4,5,6):continue
        start=a-d*r*.56
        bend=a-d*(r+height*.78)-tangent*6
        tip=a-d*(r+height)-tangent*(31 if i>7 else 28)
        quill(m,key,start,bend,tip,12.7,reef if i%2 else midnight,lip)
        quill(m,key,start,bend-tangent*5,tip-tangent*14+d*9,8.3,aqua,lip,-ACROSS)

    h=V(path[-1])
    upper,lower=jaw(m,coil[-1],h,reef,belly,SUN)
    tongue=m.bone('Tongue',h+V((-48,0,-10)),h+V((-77,0,-11)),lower)
    m.sweep(tongue,[h+V((-44,0,-11)),h+V((-74,0,-13)),h+V((-86,0,-10))],
            [3.5,2.6,1.4],RED,12)
    for s,_ in SIDES:
        def at(x,y,z):
            return h+V((x,s*y,z))
        m.horn(tongue,at(-78,0,-12),at(-89,3,-9),at(-101,8,-12),1.7,RED)
        fluted(m,upper,[at(-17,18,13),at(0,21,34),at(37,19,54),at(63,15,58)],
               [10.,9.8,5.5,.2],aqua,belly,n=21,steps=6,rings=3)
        for i in range(3):
            root=at(-22+i*9,24-i*3,6)
            bow=at(7+i*12,40,10-i*4)
            tip=at(30+i*9,32,31-i*16)
            stroke(m,upper,root,bow,tip,13-i*1.2,reef if i%2 else midnight,
                   lip,s*ACROSS,bend=.75,leaf=True)
        scale(m,upper,at(-43,29,11),at(0,35,32),ACROSS*s,6,aqua,lip,ridge=4.6)
        for i in range(4):
            m.oval(upper,at(-34+i*3,28,1.6-i*.95),(1.05,1.2,1.27),lip,n=8)
        fluted(m,upper,[at(-39,18,-4),at(-43,19,-15),at(-40,19,-20)],
               [3.8,2.1,.3],0xb45c39,IVORY,n=13,steps=4,rings=2)


def grub(m):
    m.substrate = 'Chitin'
    """Six burnished amber saddles. Each skirt moves with its own joint."""
    m.bone('Body',(23,0,37),(-10,0,39),'Root')
    black=0x2c1b30
    honey=0xfac455
    wax=0xffdc89
    shell=0x822833
    for i in range(6):
        x=105-i*34
        z=29+9*sin(.7*i)+3*i
        bone=m.pivot('Ring'+str(i),(x,0,z),'Body')
        r=(24,30,35,36,36,34)[i]
        c=V((x,0,z))
        m.oval(bone,c,(29,r*.985,r*.92),tint(0xb36c27,0xf0b650,.54+.14*(i%2)),-.15,26)
        # Gently indented along the spine, flared at the two lateral lips.
        def segment(t,v):
            a=(v-.5)*3.16
            w=sin(t*pi)
            rise=(.79+.35*w**.58+.11*(1-t)+.034*cos(a*7+t*2))
            p=c+V(((t-.5)*51+7*abs(a)**1.6-2,r*rise*sin(a),r*rise*cos(a)+5+5*w-7*t))
            dye=tint(0x65203a,0xc5441a,.31+.42*(cos(a*2)+.5)+.17*sin(t*4))
            trim=max(0.,(t-.78)*4.75,9*abs(a)-12.6)
            return p,satin(tint(dye,honey,trim),.58),bone,.62+.59*w+.27*t+.11*cos(a*11)
        quilt(m,10,26,segment)
        p=V((x-5,0,z+r*1.1))
        fluted(m,bone,[p,p+V((11,0,14)),p+V((21+i,0,23-i))],[10,6,.4],
               0x802c21,0xf5ba6b,n=12,steps=3,rings=3)
        for s,_ in SIDES:
            # Pale ocellus, dark spiracle and two little amber leg bracelets.
            side=ACROSS*s
            q=c+side*(r*1.099)+UP*5
            m.oval(bone,q,(11,4,10),0xf3bd4d,-.4,16)
            m.oval(bone,q+side*3,(7,3,7),0x632130,-.4,16)
            m.oval(bone,q+side*5,(4,2,5),0x26192d,-.4,12)
            m.oval(bone,q+V((-1,s*6,2)),(1.7,1.2,2),0xdd8153,-.4,9)
            hip=(x+2,s*.71*r,z-12)
            knee=(x-2,s*(r+1),z*.59)
            ankle=(x-12,s*(r-2),9)
            fluted(m,bone,[hip,knee,ankle,(x-23,s*(r+1),2)],[9,7.4,5,.4],
                   black,0x9b5223,n=11,steps=3,rings=2)
            m.oval(bone,knee,(8.3,7,8.5),shell,0.,13)
            scale(m,bone,V(knee)+UP*5,V(ankle)+V((6,s*3,1)),side,5.7,0x963028,wax,ridge=5)
            m.oval(bone,ankle,(5.6,5.6,4.4),0xc37933,-.37,12)
    head=m.bone('Head',(-62,0,52),(-98,0,56),'Ring5')
    m.sweep(head,[(-50,0,53),(-65,0,57),(-89,0,59),(-109,0,54),(-121,0,49)],
            [(15,28),(39,39),(41,36),(30,25),(13,12)],satin(0x602136),26,5)
    fluted(m,head,[(-105,0,72),(-108,0,96),(-99,0,107),(-83,0,120)],
           [15,12,8,.38],0x692331,wax,n=19,steps=4)
    for s,side in SIDES:
        normal=ACROSS*s
        glass_eye(m,head,(-99,33*s,63),s,0xffb326,.92)
        stroke(m,head,(-114,22*s,62),(-90,52*s,80),(-53,33*s,98),
               9.6,0xaa3f23,wax,normal,bend=.69,leaf=True)
        fluted(m,head,[(-94,s*29,72),(-73,s*37,91),(-48,s*31,110)],[10,8,.4],
               0x842733,0xe29446,n=12)
        m.oval(head,(-104,21*s,45),(13,14,13),black,.1)
        for i in range(2):
            scale(m,head,(-99,32*s,48-8*i),(-57,40*s,63-8*i),normal,9,
                  0x8d3036,honey,ridge=6)
        b=m.pivot('Pincer'+side,(-100,22*s,44),head)
        fluted(m,b,[(-105,21*s,42),(-117,29*s,34),(-129,24*s,35),(-141,11*s,48)],
               [12,9,5.6,.35],0x905032,wax,n=17,steps=4,rings=3)
        m.horn(b,(-125,23*s,34),(-126,21*s,39),(-124,20*s,46),3.7,wax)
        if s<0:m.pivot('Impact',(-137,s*14,47),b)


def chanterelle(m,head,v,petal,edge):
    """Undercut gills, living spots and a circlet of old husks."""
    cap=m.pivot('Cap',v(-7,0,16),head)
    # A continuous section curls back on itself at the brim. The inner
    # return is ribbed to catch the light when the crown lifts.
    section=list(map(V,[(20,98),(34,84),(54,72),(73,55),(86,35),
                        (85,29),(65,25),(37,19),(12,15)]))
    def point(t,a):
        r,h=curve(section,t)
        rib=cos(32*a-.34*t)
        flute=sin(9*a+t*.41)
        crest=sin(3*a+.8)+.55*cos(5*a+2.3)
        wave=max(0,min(1,(t-1)/3.))
        gill=max(0,min(1,(t-4.2)*1.38))
        r+=1.47*flute+1.1*wave*crest-.9*gill*rib
        h+=(1.1+1.9*wave)*crest+.72*flute+gill*3.*rib
        return v(r*cos(a)+14*(1.-t/6)**2,r*sin(a),h)
    def petal_skin(u,w):
        t=8*w
        a=tau*u
        light=.86+.15*sin(8*a+.4*t)+.085*cos(19*a+1.3*t)
        line=cos(32*a-.34*t)
        edge_warm=max(0.,1.-abs(4.43-t)*2.1)
        branch=max(0.,sin(16*a+.57*t))**8
        dye=tint(0x5e1e49,petal,1.3-abs(2.-t)*.49)
        dye=tint(dye,0xff6544,max(0.,cos(8*a+t*.4))*.27+branch*.16)
        dye=tint(dye,0xffb34f,edge_warm)
        if t>=5:
            dye=tint(0x9a3f4b,0xffdf9d,.68-.3*line)
            light*=.84-.44*line
        return point(t,a),satin(dye,.72),cap,light
    quilt(m,128,29,petal_skin,True)
    m.oval(cap,v(12,0,94),(21,21,10),0x9c3143,-.05,24)
    for i in range(15):
        a=tau*i/15
        d=V((cos(a),sin(a),0.))
        t=2.1+.32*sin(3.*a+.42)
        p=point(t,a)
        b=4.8+2.4*cos(7*a)
        m.oval(cap,p,(b+2,b+2,b+1),0x892137,n=13)
        m.oval(cap,p+d*2.1+UP*2.6,(b,b,b),0xffca69,n=14)
        m.oval(cap,point(t+.48,a+.1),(2.63,2.63,2.63),0xff9780,n=11)
        m.oval(cap,point(t+.7,a+.07),(1.8,1.8,1.8),edge,n=9)
        if i%2:
            root=point(1.1,a)-UP*7
            h=22+12*sin(i*3.43)
            fluted(m,cap,[root,root+UP*12+d*3,root+UP*(21+h*.37)+d*6,root+UP*(20+h)+d*14],
                   [10,8,4,.6],0x983338,0xffdb71,n=13,rings=3)
            p=root+d*7+UP*11
            m.oval(cap,p,(3.7,3.7,4.6),ICE,n=11)
    for j in range(6):
        d=V((cos(j*tau/6),sin(j*tau/6),0))
        stroke(m,cap,v(13,0,91)+d*13,v(15,0,106)+d*22,v(19,0,115)+d*31,
               8,0xb43150,0xffbb57,d,bend=.72,leaf=True)


def thicket(m,kind='sprout'):
    m.substrate = 'Bark'
    queen=kind=='queen'
    thorn=kind=='thorn'
    bark,wood,leaf,edge,petal,light={
        'sprout':(0x633735,0xc67937,0x1e5f38,0xc2d846,0xdc501e,SUN),
        'queen':(0x5c2542,0xd78a63,0x672a64,0xffbd69,0xd33848,ICE),
        'thorn':(0x362139,0x962e49,0x125355,0x7bdd8f,0xa8284e,FIRE)}[kind]
    m.materials.update({wood:'Wood', leaf:'Leaf', edge:'Leaf', petal:'Leaf', light:'Rune'})
    m.bone('Body',(20,0,39),(-22,0,46),'Root')
    m.oval('Body',(20,0,49),(48,39,42),bark,0,24)
    for i in range(9):
        angle=tau*i/9
        d=V((cos(angle),sin(angle),0))
        stem=V((19,0,48))+d*26
        fluted(m,'Body',[stem-UP*25,stem+d*10,stem+UP*34-d*12],
               [8,12,6],bark,wood,n=10,steps=3,rings=2)
        u=i%3
        stroke(m,'Body',stem-UP*17,stem+UP*(21+u*5)+d*38,
               stem+UP*(5+6*u)+d*(56+7*u),20,leaf,edge,UP,bend=.69,leaf=True)
    p=[(9,0,53),(29,0,86),(17,0,120),(-14,0,135),(-41,0,126)]
    if not (queen or thorn):
        p=[(9,0,43),(25,0,61),(11,0,80),(-9,0,87),(-35,0,85)]
    keys=[]
    for i,(a,b) in enumerate(zip(p,p[1:])):
        keys.append(m.bone('Stem'+str(i),a,b,keys[-1] if keys else 'Body'))
    radius=[24,19,19,22,23]
    chain=keys+[keys[-1]]
    m.sweep(chain,p,radius,wood,22,6)
    for i in range(7):
        a=tau*(i/7.)
        d=V((cos(a),sin(a),.15))
        veins=[V(c)+r*V((d.x*cos(f*.4),d.y,d.x*sin(f*.4))) for f,(c,r) in enumerate(zip(p,radius))]
        m.sweep(chain,veins,[3,4,3,3,.25],tint(wood,bark,.8 if i%2 else .52),n=9,steps=5)
        if i%2==0:
            o=veins[2]
            stroke(m,keys[2],o-d*5,o+d*26+UP*23,o+d*36+UP*10,
                   11,leaf,edge,UP,bend=.52,leaf=True)
    h=V(p[-1])
    # The sapling peers over its claws even at the lowest point in a stride.
    ornament=UP*(0 if (queen or thorn) else 21.)
    v=lambda x,y,z:h+V((x,y,z))+ornament
    if thorn:
        head,chin=jaw(m,keys[-1],h,petal,edge,0xff8d25,snout=1.24)
        for i in range(13):
            a=tau*i/13
            d=V((0,cos(a),sin(a)))
            spread=(65 if i%2 else 85) if d.z>=-.35 else 57
            if abs(d.z)<.55:
                d.x=-.42
            # Broad rosette curving away from the open maw. Splayed barbs
            # let the silhouette break naturally in the downward lunge.
            stroke(m,head,h+d*12,h+d*59+FRONT*20,h+d*spread-FRONT*(42+21*(i%2)),
                   23,leaf,edge,FRONT,bend=.82,leaf=True)
            if -.42<d.z<.8:
                continue
            base=h+d*17+FRONT*4
            fluted(m,head,[base,h+d*34+FRONT*12,h+d*47+FRONT*18,h+d*54+FRONT*(24+6*(i%3))],
                   [10,8,4.3,.36],0x952d32,0xffdf91,n=12,steps=4,rings=3)
        for s,side in SIDES:
            for i in range(3):
                stroke(m,head,v(-23,27*s,7-7*i),v(8,41*s,12-5*i),v(47,35*s,32-10*i),9,
                       0x6e1949,0xe74239,ACROSS*s,bend=.72)
    else:
        head=m.pivot('Head',h,keys[-1])
        mask=0x393049 if queen else 0x412432
        m.sweep(head,[v(-52,0,-1),v(-40,0,6),v(-15,0,5),v(16,0,2),v(35,0,12)],
                [(15,14),(33,23),(43,35),(36,32),(17,16)],mask,n=25,steps=5)
        m.oval(head,v(-30,0,-14),(27,31,13),bark,.05,n=20)
        m.oval(head,v(-52,0,-6),(7,23,7),INK,-.17)
        for s,_ in SIDES:
            n=ACROSS*s
            glass_eye(m,head,v(-39,31*s,6),s,light,1.22)
            stroke(m,head,v(-57,21*s,8),v(-41,42*s,19),v(4,46*s,23),
                   8.7,wood,edge,n,bend=.6,leaf=True)
            fluted(m,head,[v(-51,21*s,-1),v(-56,23*s,-8),v(-52,25*s,-20)],
                   [5.2,4,.28],wood,IVORY,n=12,rings=2)
            for j in range(3):
                stroke(m,head,v(-49+j*9,(23+j*5)*s,-4),v(-28+j*10,(50-j*2)*s,-13),
                       v(-12+14*j,(40-j*2)*s,-32+9*j),14,wood,edge,n,bend=.64)
            m.horn(head,v(-50,14*s,-10),v(-55,14*s,-5),v(-59,14*s,0),3,IVORY)
            m.sweep(head,[v(-54,0,21),v(-52,12*s,21),v(-40,30*s,23)],[6,8,7],wood,n=12)
        if queen:
            chanterelle(m,head,v,petal,edge)
        else:
            m.pivot('Bud',h+V((-6,0,30)),head)
            for i in range(8):
                a=tau*i/8
                d=V((cos(a),sin(a),0))
                b=d.cross(UP)
                stroke(m,'Bud',v(-7,0,18),v(-5,0,74)+d*48,v(-4,0,44+16*(i%2))+d*(69+7*(i%2))+b*16,
                       23,leaf,edge,UP,bend=.85,leaf=True)
                stroke(m,'Bud',v(-6,0,28)+d*9,v(-3,0,93)+d*44,v(-3,0,97-11*(i%2))+d*31+b*8,
                       19,0xa13429,0xff9e28,d,bend=.54,leaf=True)
            m.oval('Bud',v(-6,0,73),(23,21,32),petal,-.11,24)
            for i in range(5):
                x=i*6-18
                z=121-abs(i-2)*7
                m.sweep('Bud',[v(x,0,80),v(x,-5,97),v(x,0,z)],[4,3,2],0xd46221,n=10)
                m.oval('Bud',v(x,0,z),(4,4,6),SUN,.15,n=12)

    for s,side in SIDES:
        arm=ACROSS*s
        root,elbow,tip=(12,33*s,64),(34,74*s,98),(-44,77*s,87)
        name=m.bone('Vine'+side,root,elbow)
        end=m.bone('Hook'+side,elbow,tip,name)
        # The two woody strands wind around each other. Follow precisely
        # the same skeletal weights as the limb at its elbow.
        for k in (-1,1):
            controls=[root,(31,55*s,78),V(elbow)+UP*6*k,
                      (6,(77+k*7)*s,93-3*k),(-21,78*s,91-k*6),tip]
            fluted(m,[name,name,end,end,end,end],controls,[12,9,9,7.2,7.5,9],
                   leaf,tint(edge,leaf,.62),n=11,steps=4,rings=3,rough=.74)
        for j in range(3):
            x=24-j*24
            stroke(m,end,(x,s*73,93),(x+14,s*90,112-j*6),(x+36,s*84,119-j*8),10,
                   leaf,edge,arm,bend=.58,leaf=True)
        m.oval(end,tip,(19,17,15),petal,.0,20)
        fluted(m,end,[tip,(-62,74*s,99),(-78,69*s,104),(-97,65*s,96)],
               [11,8,5,.28],wood,IVORY if not queen else edge,n=13)
        fluted(m,end,[tip,(-63,73*s,66),(-84,64*s,74)],[9,6,.28],wood,IVORY,n=13)
        for j in range(3):
            z=j*10+76
            scale(m,end,(-48,89*s,z),(-20,86*s,z+3),arm,7,petal,edge,ridge=6)
        if not thorn and s<0:m.pivot('Impact',(-95,65*s,96),end)
        for i in range(2):
            name=f'Root{i}'+side
            x=4+43*i
            a,b,c=(x,20*s,45),(x+(-27+55*i),42*s,38),(x+(-38+79*i),45*s,10)
            m.bone(name,a,b)
            m.bone(name+'Shin',b,c,name)
            m.bone(name+'Foot',c,V(c)+FRONT*25,name+'Shin')
            fluted(m,[name,name+'Shin',name+'Foot'],[a,b,c],[17,16,10],bark,wood,n=16,steps=5)
            for k in (-1,1):
                stroke(m,name+'Shin',V(b)+arm*11,V(b)+arm*22+FRONT*6*k,
                       V(c)+arm*9+FRONT*11*k,9,bark,wood,arm,bend=.62)
            for j in range(-1,2):
                fluted(m,name+'Foot',[c,V(c)+V((-20,j*6,0)),V(c)+V((-37+6*abs(j),j*16,-7))],
                       [8,6,.4],wood,edge,n=10,steps=3,rings=2)
