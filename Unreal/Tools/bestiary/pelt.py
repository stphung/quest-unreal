"""Directional locks for the hunting packs. Original joints face -X."""
from .skin import ACROSS, FRONT, UP, V, SIDES, IVORY, GUM, INK, tau, sin, cos
from .bloom import tint, satin
from .gouache import stroke, fluted, scale, glass_eye, hue


def hound(m,origin,coat,mane,trim,skin,iris,short,bear=False):
    """Separate cranium, short stop, whisker pads and a mobile lower muzzle."""
    h=V(origin)
    head=m.bone("Head",h,h+V((-45,0,8)),"Neck")
    chin=m.bone("Chin",h+V((-7,0,-7)),h+V((-55,0,-18)),head)
    snout=.79 if short else 1.17
    def p(x,z,y=0):return h+V((x*snout,y,z))
    pale=tint(trim,0xf4d6a2,.21)
    dark=tint(mane,0x140f22,.59)
    mask=tint(coat,mane,.58)
    m.sweep(head,[p(21,4),p(4,8),p(-14,8),p(-30,6),p(-39,3),p(-58,3),p(-64,4)],
            [(11,14),(31,26),(33,25),(26,17),(21,11),(18,9),(11,6)],coat,n=26,steps=4)
    m.sweep(head,[p(3,19),p(-18,21),p(-35,10),p(-57,9),p(-63,6)],
            [(23,9),(22,13),(10,6),(11,6),(5,2)],mask,n=17,steps=4)
    # Narrow split in the lip, a rounded jaw hinge and an actual inner mouth.
    m.sweep(chin,[p(-6,-9),p(-21,-14),p(-43,-17),p(-54,-15),p(-58,-13)],
            [(22,11),(21,9),(17,7),(14,6),(9,3)],trim,n=21,steps=4)
    m.sweep(chin,[p(-10,-6),p(-29,-10),p(-50,-10),p(-56,-12)],
            [(20,5),(19,5.3),(14,3.4),9],dark,n=18,steps=4)
    m.oval(chin,p(-35,-9),(22*snout,15,4),GUM,.03,18)
    m.oval(chin,p(-43,-8),(12*snout,11,2.3),0xb14a4b,.02,17)
    m.oval(head,p(-35,-5),(26*snout,23,6),dark,.03,18)
    m.oval(head,p(-63,8),(10 if not short else 8.,16,9),satin(tint(skin,0x080c18,.46),.49),.16,n=22)
    for s,side in SIDES:
        out=ACROSS*s
        # Build the planes of the nasal bridge. A return below the whisker
        # pad makes the lighter fur readable even against pale snow.
        m.oval(head,p(-65,8,s*12),(4.2,3.5,3.3),0x100e1d,-.26,n=14)
        m.oval(head,p(-65,10,s*13.5),(4.4,2.8,1.38),satin(skin,.42),-.26,n=12)
        m.sweep(head,[p(-62,3,s*10),p(-51,2,s*12),p(-41,1,s*15),p(-26,3,s*21)],
                [(5,4),(9,7),(9,8),(9,6)],pale,n=17,steps=4)
        for j in range(3):
            q=p(-55+5*j,3-j%2*3,s*(20.2+j*.71))
            m.oval(head,q,(1.3,1.32,1.12),skin,n=9)
        m.sweep(head,[p(-60,-2,s*14),p(-51,-5,s*19),p(-40,-6,s*20),p(-22,-3,s*24)],
                [1.7,2.4,2.7,.7],dark,n=9)
        fluted(m,head,[p(-51,-3,s*17),p(-52,-9,s*18),p(-51,-17,s*18),p(-48,-25,s*17)],
               [5.2,4.4,2.3,.3],0xae7754,IVORY,n=13,steps=3,rings=2)
        for i in range(3):
            x=-42+i*7
            m.horn(head,p(x,-3,s*(18+i)),p(x,-8,s*(18+i)),p(x+3,-12,s*(18+i)),2.91,IVORY)
            m.horn(chin,p(x+5,-13,s*(15+i)),p(x+3,-9,s*(15+i)),p(x+1,-6,s*(15+i)),2.34,IVORY)
        # The eye sits in a doubly curved, dark orbital plane. Retain the
        # sharp glance and pronounce the cheek at the temple, not the nose.
        m.oval(head,p(-24,12,s*26),(20,6,12),mask,.19,n=16)
        glass_eye(m,head,p(-26,12,s*29),s,iris,1. if bear else .96,angle=.19,slit=False)
        stroke(m,head,p(-40,14,s*22),p(-25,20,s*40),p(3,32,s*34),8,
               coat,tint(pale,coat,.46),out,leaf=True,bend=.65)
        stroke(m,head,p(-34,3,s*20),p(-19,3,s*36),p(-6,12,s*33),
               5,trim,pale,out,leaf=True,bend=.44)
        scale(m,head,p(-33,18,s*15),p(-3,36,s*5),UP,8,coat,trim,ridge=4)
    m.pivot("Impact",p(-59,-9,-16),head)
    return head,chin


def ruff(m,bone,where,width,depth,paint,trim,bulk):
    """Two main curtains of fur. Lighter tips travel across the grain."""
    where=V(where)
    for s,_ in SIDES:
        out=ACROSS*s
        for j in range(4):
            for k in range(4):
                # Interlocking rows curve back over the shoulder blade.
                fall=.74+.14*sin(3.4*k+7.1*j)
                base=where+V(((j*13-5*k)*bulk,(width-2*abs(j-1))*s,depth-13*k*bulk-4*j))
                bow=base+V(((8+3*j)*bulk,14*s*bulk,(-9-3*k)*bulk))
                end=base+V(((29+8*j-4*k)*bulk,(5+j+.7*k)*s*bulk,
                             (-36+4*k-5*j)*bulk*fall))
                material=tint(paint,trim,(.36 if j in (1,3) else .05)+.075*sin(k*5))
                tip=tint(trim,0xf9d587,.11 if j in (2,3) else .04)
                stroke(m,bone,base,bow,end,(13.5-j*.46)*bulk,material,tip,out,
                       bend=.82 if j<3 else .57,n=7)
                if (j+k)%2:
                    stroke(m,bone,base+out*7, bow+out*2+UP*4,end+UP*3,
                           3.1*bulk,material,tip,out,bend=.38,n=6)


def elbows(m,root,shin,a,b,c,r,s,front,coat,mane,trim,hoof):
    out=ACROSS*s
    # Model the shoulder patch along the leg. A slim central tuft breaks
    # the long uninterrupted tangent of the thigh against the midsection.
    shade=tint(coat,mane,.39)
    for k in (-1,0,1):
        start=a+out*(15*r)+UP*8+FRONT*k*10
        bend=a.lerp(b,.39)+out*(24*r)+V((4-k*13,0,-4))
        end=b+out*(12*r)+V((18-k*13,0,-2-k*4))
        stroke(m,root,start,bend,end,10*r,shade if k<0 else coat,
               tint(coat,trim,.53),out,bend=.64,n=6)
    for j in (0,1):
        stroke(m,shin,b+out*7+UP*(9-10*j),b+V((16,s*13,4-11*j)),
               b+V((29-j*4,s*8,-8-14*j)),7*r,mane,coat,out,bend=.74,n=6)
    if not hoof:
        stroke(m,shin,b+UP*13+out*13*r,b.lerp(c,.6)+out*17*r,c+out*11*r,
               7.2*r,shade,coat,out,bend=.61,n=7)


def brush(m,keys,p,r,coat,trim,mane):
    for i,bone in enumerate(keys):
        a,b=p[i:i+2]
        d=(b-a).normalized()
        up=ACROSS.cross(d).normalized()
        for s in (-1,1):
            out=ACROSS*s
            for j in (-1,1):
                sign=j*.57
                normal=(out+up*sign).normalized()
                start=a+normal*r[i]*.71
                # Bend the tip into the next section. The rising end of
                # the brush stays a single shape against a bright sky.
                length=1. if len(keys)>3 else .48
                root=r[i]*.65+r[i+1]*.35
                bow=a.lerp(b,.58)+normal*(root+2.6*length)
                delta=(p[i+2]-b).normalized() if i+2<len(p) else d
                tip=b+normal*(r[i+1]+.9)+(d+delta)*4.6*length+up*j*3*length
                stroke(m,bone,start,bow,tip,min(root*.77,9.2),
                       mane if i<3 else tint(mane,coat,.5),coat if i<3 else trim,normal,
                       bend=.69,n=6)


def snout(m,h,s,skin,mane,coat,trim):
    """Short velvety muzzle and the natural line down a grazer's face."""
    def p(x,y,z):
        return h+V((x,s*y,z))
    n=ACROSS*s
    dark=tint(skin,INK,.61)
    m.oval('Head',p(-71,17,-25),(7.5,4.8,5.9),tint(coat,skin,.47),.24,16)
    m.oval('Head',p(-73,19,-26),(4.6,4.1,3.6),dark,.52,15)
    m.sweep('Head',[p(-81,6,-36),p(-76,17,-36),p(-58,22,-35),p(-47,20,-28)],
            [.54,1.61,1.86,.43],dark,n=11)
    m.oval('Head',p(-55,12,-39),(13.1,9,6),tint(coat,skin,.53),.4,17)
    stroke(m,'Head',p(-58,13,-18),p(-40,36,-8),p(-8,33,4),
           10,coat,trim,n,bend=.43,leaf=True)
    stroke(m,'Head',p(-54,7,-15),p(-39,5,5),p(-25,2,24),5,
           tint(coat,trim,.32),trim,(FRONT+UP).normalized(),bend=.66,n=7)
    for j in range(3):
        stroke(m,'Head',p(-26+j*5,18,-17),p(-14+11*j,37,-21),
               p(2+j*17,31,-31-4*j),13.4,mane,coat,n,bend=.63,n=7)
    for j in range(2):
        stroke(m,'Head',p(-28+6*j,7+6*j,-23),p(-33+j*16,11+8*j,-53),
               p(-15+4*j,6+11*j,-65+j*8),11.3,mane,trim,n,bend=.88,n=7)


def mammoth(m,h,mane,trim,coat):
    """Asymmetric forelock, worn harness, ear creases and cut ivory collars."""
    metal=(0xbe7439,.46,.48,0.)
    gold=(0xf3ba58,.39,.64,.06)
    blue=(0x58d9ce,.32,.18,.64)
    for i in range(-3,4):
        lift=6.*cos(i*4.17)
        a=h+V((-19+lift,10*i,44-abs(i)*3))
        b=h+V((-55+lift,13*i,65-abs(i)*6))
        c=h+V((-67+3*abs(i),11*i+6,21+lift-abs(i)*4))
        stroke(m,'Head',a,b,c,13.7,tint(mane,trim,.33+.21*sin(i)),trim,
               FRONT+UP*.57,bend=.84)
    for s,side in SIDES:
        n=ACROSS*s
        def p(x,y,z):
            return h+V((x,y*s,z))
        for i in range(4):
            stroke(m,'Ear'+side,p(-21,58,7),p(-14,72,29-17*i),p(15+i*6,60,18-17*i),
                   11.8,0x763140,trim,n,bend=.75,n=7)
            stroke(m,'Head',p(-33,25,31),p(-73+3*i,43,42-4*i),
                   p(-68+3*i,34,16-4*i),9,coat,trim,n,bend=.73,n=7)
        # The metal bands sit on the tusk roots and retain the same head
        # binding as the ivory. The glass is inset inside a warm bezel.
        a,b=p(-47,30,-28),p(-56,37,-47)
        for j in (0,1):
            q=a.lerp(b,.13+.73*j)
            m.sweep('Head',[q,q+V((-2,1*s,-3))],[17.6,17.9],gold,n=18,steps=1)
        q=a.lerp(b,.54)+n*16
        m.oval('Head',q,(6,3,7),metal,.4,n=14)
        m.oval('Head',q+n*1.9,(4,2.5,5),blue,.4,n=13)
        # Broken locks down the front of the leg and around the ankle.
        for front in ('Front','Hind'):
            b=front+side
            x=-47 if front=='Front' else 60
            for i in range(4):
                p0=V((x+i*11-18,49*s,108-6*(i%2)))
                stroke(m,b,p0,p0+V((4,25*s,-17)),p0+V((-6+5*i,19*s,-41-4*sin(3.3*i))),
                       12.4,coat,tint(trim,coat,.18),n,bend=.79,n=7)
            c=m.bones[b+'Foot'][0]
            for j in (-1,1):
                q=c+UP*(10+4*j)
                m.sweep(b+'Foot',[q,q+UP*3],[25.3,24.8],metal if j==1 else gold,n=20,steps=1)
        # Spiral folds run on a single section of the trunk.
        for i in range(5):
            bone='Trunk'+str(i)
            a,b,_=m.bones[bone]
            z=(b-a).normalized().cross(ACROSS)
            for k in (0,1):
                r=23-i*2.4-k
                q=a.lerp(b,.33+k*.42)
                m.sweep(bone,[q-z*.73*r+n*.66*r,q+n*(r+1.2)+UP*1.7,q+z*.77*r+n*.71*r],
                        [.65,1.84,.76],tint(0x72384d,trim,.34 if k else .04),n=9,steps=3)

def cleats(m,bone,c,skin,coat):
    """A flat keratin sole with a recessed central cleft and rounded heel."""
    n=16
    for j in (-1,1):
        first=len(m.coords)
        for z,x,y,a,b,w in ((.36,-7,7,16,6,.12),(1.6,-7,7,17,6.7,.41),
                             (6,-6,6,16,7.1,.78),(12,-3,5,13,7,.26),(16,0,3,10,6,.12)):
            for i in range(n):
                angle=tau*i/n
                a1=cos(angle)
                p=V((c.x+x+a*a1,c.y+y*j+b*sin(angle)+j*.9*(1-a1),z))
                tone=tint(skin,coat,w*.34)
                m.vertex(p,satin(tone,.58),bone,.76+.28*w+.17*sin(angle*4))
            if z>1:
                m.band(len(m.coords)-2*n,n)
        m.faces.append(tuple(reversed(range(first,first+n))))
        m.faces.append(tuple(range(len(m.coords)-n,len(m.coords))))


def ash_lizard(m,coat,mane,trim):
    for s,side in SIDES:
        out=ACROSS*s
        for j in range(6):
            p=V((-48+j*22,s*(31-3*(j%3)),54-5*sin(1.14*j)))
            base='Spine' if j<3 else 'Body'
            scale(m,base,p,p+V((23,0,17)),out,11,mane,trim,ridge=5)
            scale(m,base,p-UP*14,p+V((20,-5*s,-3)),out,10,coat,trim,ridge=4)
        for j in range(4):
            p=V((-90+7*j,24*s,42))
            stroke(m,'Head',p,p+V((6,s*17,9+j*4)),p+V((19+j*3,s*11,14+6*j)),
                   8.3,0x882437,0xffb62e,out,bend=.68,leaf=True)
        for name in ('Front','Hind'):
            b=name+side
            a,v,_=m.bones[b]
            for j in range(3):
                root=a+V((j*9-13,s*19,13))
                scale(m,b,root,v+V((13+j*7,s*12,7-7*j)),out,10.1,coat,trim,ridge=6)
        for j in range(4):
            name='Brush'+str(j)
            a,b,_=m.bones[name]
            d=17-2*j
            scale(m,name,a+out*d+UP*5,b+out*(d-1)-UP*3,out,d*.78,
                  tint(mane,coat,.32),trim,ridge=4)
