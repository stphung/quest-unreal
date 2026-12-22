"""Rooted elders, cut-stone sentinels and the fault line colossi.
Arms, knuckles, hanging foliage, brow and planted feet stay independent."""
from .skin import *

LILAC=(0xc37cff,.67,.0,1.21)
PULSE=(0x6dffac,.62,.0,1.21)
CHALK=0xefe5c5
# Dark core, carapace, light edge, rune, growth or stone, trim.
ELDERS={
    'treant':(0x452f32,0x805232,0xb98440,PULSE,'leaf',0x69932a),
    'blight':(0x292236,0x533445,0x955143,FIRE,'thorn',0xbe4032),
    'root':(0x2b2034,0x64435b,0xcc8059,LILAC,'root',0xc07594),
    'taproot':(0x321933,0x4c2243,0xbf7258,FIRE,'bone',0xcfab91),
    'stone':(0x302a39,0x70645d,0xb2a187,SUN,'shale',0x8da842),
    'frost':(0x172e55,0x4c8aba,0xc8f8ff,ICE,'quartz',0x88deff),
    'magmite':(0x45152a,0x42293a,0xb54c2c,FIRE,'slag',0xe45b23),
    'gem':(0x2a1a46,0x493572,0xc67fe6,LILAC,'quartz',0x9a52cf),
    'prism':(0x142044,0x32619c,0x72edfc,ICE,'crown',0x4775c1),
    'colossus':(0x251535,0x5f2f70,0xb784f0,ICE,'crown',0x8c4ab9),
    'construct':(0x1e2944,0x4c5282,0xabb8d9,ICE,'bronze',GOLD),
    'spark':(0x12213d,0x43588a,0xcaa657,SUN,'coil',GOLD),
    'core':(0x24233f,0x375372,0x659cdf,ICE,'forge',GOLD),
    'scar':(0x211833,0x4d2635,0xc25437,FIRE,'spine',0xb02f22),
    'brute':(0x3a1928,0x67373a,0xd6a360,FIRE,'boar',0xd09665),
    'fault':(0x3b1e37,0x763a3b,0xd48649,SUN,'crown',0xf1662e),
    'mirror':(0x1b294e,0x426396,0xcccbff,LILAC,'mirror',(0x929ebb,.48,.49,0.)),
    'sun':(0x432339,0x976551,0xd29b56,SUN,'mirror',GOLD),
    'night':(0x151429,0x332943,0x555380,LILAC,'spine',0x73338c),
    'dust':(0x3e3041,0x755765,0xe7a771,SUN,'tomb',0xcaaa78),
    'gate':(0x372735,0x5b4658,0xb29175,FIRE,'tomb',GOLD),
    'impact':(0x1f273c,0x285f6b,0xb07b46,ICE,'coil',GOLD),
}


def crystal(m,bone,a,b,width,paint,shine):
    d=b-a
    k=a+d*.71
    m.sweep(bone,[a,a+d*.17,k,b],[width*.81,width,width*.74,.3],paint,6,1)
    m.sweep(bone,[k-d*.035,k+d*.016],[width*.794,width*.755],shine,6,1)
    m.horn(bone,k,k+d*.132,b+UP*2,width*.73,shine,6)


def foliage(m,bone,a,s,kind,color,light):
    # Clumped silhouettes with a few long, folded individual leaves.
    for j in range(5):
        t=tau*j/5
        p=a+V((cos(t)*17,sin(t)*14,6*cos(2*t)))
        if kind=='leaf':
            m.oval(bone,p,(21,18,14),color if j%2 else 0x426331,n=16)
            m.blade(bone,p,p+UP*23,p+V((28*cos(t),s*23,18+22*sin(t))),13,0x89a733,0xe6cc4b,ACROSS*s)
        else:
            m.horn(bone,p-UP*14,p+V((9,s,11)),p+V((23,j*s,21+sin(t)*14)),6,color)
            m.oval(bone,p,(4,4,4),light,n=10)


def giant(m,kind):
    dark,skin,edge,light,style,trim=ELDERS[kind]
    wood=style in ('leaf','thorn','root','bone')
    jewel=style in ('quartz','crown','slag','spine','mirror')
    mach=style in ('bronze','tomb','forge','coil')
    rad=1.07 if style in ('spine','boar','coil') else 1.
    trunk=m.bone('Body',(8,0,79),(3,0,124),'Root')
    chest=m.bone('Heart',(3,0,124),(-23,0,173),trunk)
    m.pivot('Bough' if wood else 'Basalt' if not mach else 'Pulley',(23,0,145),chest)
    m.sweep([trunk,trunk,chest,chest,chest],[(7,0,67),(14,0,93),(5,0,129),(-6,0,155),(-17,0,174)],
            [(26,25),(37,31),(47,38),(62,43),(29,25)],dark,24)
    for j in range(9 if wood else 6):
        t=tau*j/(9 if wood else 6)
        def rib(x,z,r,tw):
            return V((x+r*cos(t+tw),r*1.32*sin(t+tw),z))
        a,b,c,d=rib(9,76,21,0),rib(13,105,24,.27),rib(3,141,35,.45),rib(-15,165,26,.67)
        m.sweep([trunk,trunk,chest,chest],[a,b,c,d],[10,9,16,15] if wood else [14,15,25,19],skin,12)
        if wood:
            m.sweep([trunk,trunk,chest,chest],[a,b,c,d],[11,10.5,17,16],skin if j%2 else edge,8)
            m.horn(chest,c,c+UP*30,c+V((22,0,41)),9,dark)
        elif j%2==0:
            e=c+V((cos(t+.45),sin(t+.45),0))*25
            m.oval(chest,e,(4,5,11),light,n=12)
    # Head sunk between the two shoulders.
    head=m.bone('Head',(-26,0,150),(-57,0,181),chest)
    jaw=m.bone('Jaw',(-50,0,158),(-81,0,153),head)
    m.oval(head,(-48,0,177),(34,33,36),skin,.31,24)
    m.sweep(head,[(-42,0,164),(-63,0,175),(-75,0,177)],[(33,22),(29,17),(18,11)],dark,18)
    m.sweep(jaw,[(-48,0,156),(-68,0,151),(-80,0,155)],[(28,18),(26,14),(20,9)],skin,16)
    m.sweep(head,[(-64,0,201),(-81,0,179),(-88,0,163)],[10,7,3],edge if mach else skin,13)
    if mach:
        m.sweep(head,[(-44,0,185),(-37,0,211),(-25,0,220)],[(39,37),(34,32),(15,22)],trim,18)
        m.sweep(head,[(-44,0,186),(-43,0,196)],[(40,39),(41,39)],skin,18)
        for j in range(-2,3):
            m.horn(jaw,(-77,j*9,160),(-80,j*9,141),(-74,j*7,113+abs(j)*8),7,trim)
    for s,side in SIDES:
        m.eye(head,(-69,s*22,178),s,light,.86,False)
        m.sweep(head,[(-84,9*s,179),(-68,26*s,188),(-34,33*s,194)],[5,12,10],edge if wood else skin,14)
        m.horn(head,(-64,s*24,170),(-48,s*33,168),(-31,s*37,159),9,skin)
        if wood:
            # Split crowns sway on the heavy turn. A root beard follows the chin.
            a=V((-35,s*19,197))
            b=V((-14,41*s,214))
            c=V((6,s*55,248 if style!='root' else 225))
            twig=m.bone('Crown'+side,a,b,head)
            m.sweep(twig,[a,b,c],[13,9,3],skin,14)
            m.horn(twig,b,b+V((-6,23*s,15)),b+V((-19,23*s,39)),7,edge)
            foliage(m,twig,c,s,style,trim,light)
            for j in range(3):
                a=V((-74+4*j,s*(4+8*j),149))
                m.sweep(jaw,[a,a+V((-8,s*5,-21)),a+V((8,s*3,-41+9*j)),a+V((7,-s,-52+11*j))],
                        [7,6,4,.3],trim if j==1 else edge,11)
        elif style in ('boar','spine','slag'):
            m.sweep(jaw,[(-60,25*s,152),(-89,32*s,161),(-104,37*s,188),(-94,34*s,214)],
                    [13,10,6,.3],IVORY if style=='boar' else trim,16,4)
        else:
            for j in range(3):
                a=V((-26+j*9,s*19,191))
                crystal(m,head,a,a+V((13+j*9,s*(14-j*4),35+12*j)),11,trim if jewel else edge,edge)

        # One foot per side, with bent knee and articulated root toes.
        hip=V((13+11*s,23*s,89))
        knee=V((-11+s*18,s*32,56))
        ankle=V((12+s*23,34*s,19))
        thigh=m.bone('Leg'+side,hip,knee,trunk)
        calf=m.bone('Leg'+side+'Shin',knee,ankle,thigh)
        heel=m.pivot('Leg'+side+'Foot',ankle,calf)
        m.sweep([thigh,thigh,calf,calf],[hip,knee,knee.lerp(ankle,.48),ankle],[19,17,16,21],dark,16)
        m.sweep(calf,[knee,knee.lerp(ankle,.2),ankle],[19,22,18],skin,14)
        m.oval(calf,knee+FRONT*9,(16,18,18),edge,.14,16)
        m.oval(heel,ankle-UP*6+FRONT*7,(31,22,13),skin,n=20)
        for j in range(-1,2):
            a=ankle+ACROSS*j*12
            end=a+V((-41-4*(1-abs(j)),j*7,-17))
            if wood:
                m.sweep(heel,[a,a+V((-16,j*5,-4)),end,end+FRONT*9],[10,10,5,1],edge,11)
                m.horn(calf,knee-ACROSS*7*j,knee+V((11,j*4,-13)),a+V((31,j*14,-15)),8,skin)
            else:
                m.sweep(heel,[a,end+V((9,0,10)),end+UP*5],[12,11,7],skin if j else edge,10)
        a=V((-4,s*56*rad,150))
        b=a+V((14,s*14,-54))
        c=b+V((-48,s*4,-22))
        arm=m.bone('Arm'+side,a,b,chest)
        fore=m.bone('Crook'+side,b,c,arm)
        hand=m.bone('Knuckle'+side,c,c+V((-21,0,-11)),fore)
        m.sweep([arm,arm,fore,fore],[a,a.lerp(b,.56),b,c],[24,20,17,21],dark,18)
        m.oval(arm,a,(34,31,36),skin,.45,24)
        m.oval(arm,b,(21,19,21),edge,n=16)
        m.sweep(fore,[b,b.lerp(c,.32),b.lerp(c,.88),c],[17,26,27,22],skin,16)
        m.oval(hand,c+V((-8,0,-7)),(27,25,23),skin,-.4,18)
        if s<0:
            m.pivot('Impact',c+V((-38,0,-14)),hand)
        for j in range(-1,2):
            p=c+V((-14,j*14,-12))
            f=m.pivot('Finger'+str(j+1)+side,p,hand)
            if wood:
                m.sweep(f,[p,p+V((-25,j*3,-9)),p+V((-44,j*7,-4)),p+V((-52,j*7,7))],
                        [10,8,4,.3],edge if j else skin,11)
            else:
                m.sweep(f,[p+UP*14,p+V((-14,0,6)),p+V((-12,0,-13)),p+V((1,0,-19))],[10,12,13,9],skin if j else edge,11)
        m.sweep(hand,[c+V((2,-18*s,4)),c+V((-14,-21*s,8)),c+V((-24,-21*s,3))],[10,9,7],edge)
        if wood:
            for j in range(-2,3):
                u=V((j*10,s*(25-3*abs(j)),15))
                m.horn(arm,a+u,a+u+V((-12,s*4,-27)),b+u,9,skin if j%2 else edge)
                u=V((j*4,s*(24-3*abs(j)),j*9))
                m.sweep(fore,[b+u*.63,b.lerp(c,.5)+u,c+u*.69],[6,7,4],edge if j%2 else dark,10)
            p=a+V((8,s*9,24))
            branch=m.pivot('Branch'+side,p,arm)
            end=p+V((37,14*s,52))
            m.horn(branch,p,p+V((15,s*8,36)),end+UP*11,14,skin)
            foliage(m,branch,end,s,style,trim,light)
        elif mach:
            for q in [.22,.83]:
                m.sweep(fore,[b.lerp(c,q-.06),b.lerp(c,q+.08)],[28,29],trim,16)
            dist=V((0,s,0))
            center=a+dist*18
            for depth,w,color in [(11,35,edge),(14,31,trim),(16,25,skin),(20,13,light)]:
                m.sweep(arm,[center+dist*(depth-6),center+dist*depth],[w,w],color,24,1,UP)
            for j in range(6):
                p=center+V((29*cos(tau*j/6),s*14,29*sin(tau*j/6)))
                m.oval(arm,p,(3,3,3),dark,n=8)
            for j in range(2 if style!='coil' else 3):
                p=a+V((29+11*j,-11*s*j,5))
                p2=p+V((19,0,37+11*j))
                m.sweep(chest,[p,p2],[12,10],skin,14)
                m.sweep(chest,[p2-UP*4,p2+UP*3],[14,14],trim,14)
                m.oval(chest,p2+UP*4,(8,8,9),light,n=14)
        else:
            for j in range(-2,3):
                p=a+V((j*12,s*16,17))
                tip=p+V((13+j*16,s*12,61-9*abs(j)))
                if style=='shale':
                    m.oval(arm,p,(18,16,15),trim,n=14)
                else:
                    crystal(m,arm,p,tip,13,trim if j%2 else skin,edge if j%2 else light)
            for j in range(3):
                p=b.lerp(c,.25+j*.26)+V((0,21*s,7))
                crystal(m,fore,p,p+V((11,12*s,32-j*6)),9,edge,light)
    # Exposed seams emphasize the twist between the chest and the waist.
    if not wood:
        for j in range(4):
            z=87+j*12
            m.sweep(trunk,[(11,0,z-2),(11,0,z+1)],[(38+j*3,34+j*3),(38+j*3,34+j*3)],trim if j==0 else light,24,1)
    if style=='mirror':
        disk=m.pivot('Mirror',(33,0,156),chest)
        for j in range(10):
            a=tau*j/10
            d=V((0,cos(a),sin(a)))
            p=V((33,0,156))+d*79
            crystal(m,disk,p,p+d*38,14,trim,light)
