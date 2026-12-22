"""Tied, braided and partially severed beings beyond the Frontier."""
from .skin import *
from .elders import crystal
from .silk import DYES
from .spirits import arc

RAVEL={
    'dune':(0,'scarf'), 'cliff':(2,'scarf'), 'bare':(1,'rag'),
    'frayed':(3,'rag'), 'loose':(5,'tail'), 'knot':(4,'knot'),
    'ravel':(0,'tail'), 'foe':(3,'knot'), 'chaos':(2,'torn'),
    'cut':(1,'shear'), 'unmaker':(3,'torn')
}


def unweave(m,kind):
    index,style=RAVEL[kind]
    hue,dark,rim,light=DYES[index]
    root=V((37,0,91))
    body=m.bone('Body',root,root+UP*37,'Root')
    braid=m.pivot('Braid',root)
    loops=3 if style in ('knot','torn') else 2
    # The interlocking bights turn about the knot while its loose tails
    # react to the same impulse with a delay increasing toward the end.
    for j in range(loops):
        base=m.pivot('Loop'+str(j),root,braid)
        for k in range(3):
            path=[]
            for i in range(73):
                a=tau*i/72
                d=a+tau*j/loops
                twist=6*a+tau*k/3
                w=43+23*cos(3*a)+7*cos(twist)
                path.append(root+V((w*cos(d),31*sin(3*a)+7*sin(twist),w*sin(d))))
            m.sweep(base,path,[6 if k else 9]*len(path),(rim,hue,light if j%2 else dark)[k],10,1)
    m.oval(braid,root,(37,39,40),dark,n=24)
    for s,side in SIDES:
        m.oval(braid,root+ACROSS*31*s,(21,13,24),rim,n=18)
        m.oval(braid,root+ACROSS*37*s,(17,14,16),hue,n=18)
        m.oval(braid,root+ACROSS*44*s,(13,11,14),light,n=18)
    # Narrow articulated neck joins the knot to a gilded, tapering mask.
    spine=[root+V(d) for d in [(-16,0,31),(-36,-6,57),(-71,0,69),(-104,-1,50)]]
    keys=[]
    for i,(a,b) in enumerate(zip(spine,spine[1:])):
        keys.append(m.bone('Cord'+str(i),a,b,keys[-1] if keys else body))
        m.sweep(keys[-1],[a,a.lerp(b,.17)],[22-i,22-i],rim,15)
    m.sweep(keys+[keys[-1]],spine,[19,21,18,16],dark,18,4)
    o=spine[-1]
    p=lambda x,y,z:o+V((x,y,z))
    head=m.bone('Head',o,p(-29,0,-12),keys[-1])
    m.sweep(head,[p(10,0,12),o,p(-16,0,-4),p(-41,0,-12)],
            [(21,24),(31,35),(26,27),(14,9)],dark,22,5)
    m.sweep(head,[p(7,0,21),p(-21,0,21),p(-35,0,11),p(-43,0,-9)],
            [(25,11),(30,16),(14,11),(5,4)],rim,17,5)
    f=m.pivot('Needle',p(-34,0,-5),head)
    m.horn(f,p(-21,0,-12),p(-43,0,-22),p(-62,0,-14),11,rim)
    m.pivot('Impact',p(-59,0,-17),f)
    for s,side in SIDES:
        m.eye(head,p(-23,24*s,3),s,light,.89,False)
        m.sweep(head,[p(-43,16*s,4),p(-28,29*s,9),p(0,29*s,27),p(25,37*s,54)],[2,7,10,.6],hue,14)
        if style=='shear':
            tine=m.pivot('Shear'+side,p(-23,s*15,-11),f)
            m.sweep(tine,[p(-23,s*15,-11),p(-52,s*29,-17),p(-74,s*4,-11)],
                    [(7,11),(6,18),.2],rim,13)
        if style in ('torn','knot'):
            for j in range(3):
                q=p(-14+j*13,s*19,21)
                crystal(m,head,q,q+V((11+j*12,s*11,51-4*j)),11,hue,light)
        if style=='scarf':
            arc(m,head,p(9,0,17),FRONT*59,UP*47,.21,4.67,6,1,light)
        for j in range(4):
            a=p(-9,s*22,-7-j*5)
            path=[a,a+V((9,9*s,-34-j*4)),a+V((42,11*s,-62)),a+V((58,2*s,-91+j*7))]
            chain=[]
            for i,(q,t) in enumerate(zip(path,path[1:])):
                chain.append(m.bone('Strip'+str(j)+side+str(i),q,t,chain[-1] if chain else head))
            m.sweep(chain+[chain[-1]],path,[6,9,6,.3],(light,hue,dark,rim)[j],10,5)
        for j in range(3):
            a=root+V((18,22*s,21-j*19))
            chain=[]
            path=[a+V((31*k,8*s*sin(k),sin(k*1.6+j)*14+k*(14-11*j))) for k in range(5)]
            for i,(q,t) in enumerate(zip(path,path[1:])):
                chain.append(m.bone('Fray'+str(j)+side+str(i),q,t,chain[-1] if chain else body))
            m.sweep(chain+[chain[-1]],path,[(6,15),(7,13),(6,12),(3,9),.3],
                    hue if j%2 else dark,13,4)
            m.sweep(chain+[chain[-1]],[q+ACROSS*5*s for q in path],[3,3,3,2,.2],light if j%2 else rim,9,4)
            if style in ('rag','tail'):
                m.oval(chain[-1],path[-1],(7,6,8),light,n=12)
