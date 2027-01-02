"""Tied, braided and partially severed beings beyond the Frontier."""
from .skin import *
from . import shuttlework as craft
from .silk import DYES, loom_finishes

RAVEL={
    'dune':(0,'scarf'), 'cliff':(2,'scarf'), 'bare':(1,'rag'),
    'frayed':(3,'rag'), 'loose':(5,'tail'), 'knot':(4,'knot'),
    'ravel':(0,'tail'), 'foe':(3,'knot'), 'chaos':(2,'torn'),
    'cut':(1,'shear'), 'unmaker':(3,'torn')
}


def braid_loop(m,key,center,j,loops,colors):
    """A closed, three-strand rope with alternating over- and under-passes.
    A third-turn phase would superimpose all three lobes on the same path,
    so stagger the sets within that angle before the bones begin to turn.
    """
    hue,dark,rim,light=colors
    shadow=craft.shade(dark,hue,.43)
    silk=craft.shade(hue,light,.29)
    yarn=(silk if j==0 else hue, dark if j!=1 else silk, rim if j!=1 else craft.lamp(light,.33))
    # The ribbon of gold is thinner than the paired cords of dyed silk.
    width=(8.37,6.12,3.94)
    rows=84
    base=[]
    angle=tau*j/(3*loops)+.13
    for i in range(rows):
        a=tau*i/rows
        r=46+20*cos(3*a)
        ray=V((cos(a+angle),0,sin(a+angle)))
        base.append((center+ray*r+ACROSS*(31*sin(3*a)+4*cos(2*a+j)),ray))
    for k,mat in enumerate(yarn):
        # Project out the tangent on both the main path and the wound ply.
        path=[]
        for i,(o,ray) in enumerate(base):
            d=(base[(i+1)%rows][0]-base[i-1][0]).normalized()
            a=6*tau*i/rows+k*tau/3+.46
            v=d.cross(ray).normalized()
            u=v.cross(d)
            out=u*cos(a)+v*sin(a)
            path.append((o+out*(6.64 if k<2 else 10.45),out))
        start=len(m.coords)
        n=10 if k<2 else 6
        for i,(o,ray) in enumerate(path):
            d=(path[(i+1)%rows][0]-path[i-1][0]).normalized()
            v=d.cross(ray).normalized()
            u=v.cross(d)
            for l in range(n):
                t=tau*l/n
                normal=u*cos(t)+v*sin(t)
                high=.84+.14*cos(t)+.24*normal.z+.11*cos(6*tau*i/rows)
                col=mat
                if k<2:
                    if l==0:col=craft.shade(mat,light,.62)
                    if l==1:col=craft.shade(mat,shadow,.32)
                    if l==n-1:col=craft.shade(mat,rim,.41)
                    if l==3:col=craft.shade(mat,light,.22)
                    if l==n//2:col=shadow
                    col=Textile('Cord',col)
                m.vertex(o+normal*width[k],col,key,high)
            if i:m.band(start+(i-1)*n,n)
        last=start+(rows-1)*n
        for i in range(n):
            after=(i+1)%n
            m.faces.append((last+i,last+after,start+after,start+i))


    # Each lobe is crimped at one end. The gold catches the light once
    # per turn and gives a direction cue to the spinning knot.
    for i in (1,rows//3+1,2*rows//3+1):
        o=base[i][0]
        axis=(base[i+1][0]-base[i-1][0]).normalized()
        craft.wheel(m,key,o,axis,[(-5.6,14.4,craft.enamel(shadow),.51),(-4.,16.2,rim,.86),
                                  (-3.,16.1,craft.edge(rim),1.22),(-1.8,15.8,craft.enamel(dark),.61),
                                  (1.1,15.8,craft.enamel(hue),.92),(2.,16.4,rim,1.18),
                                  (3.3,15.9,craft.edge(rim),.94),(4.,14.,craft.enamel(shadow),.55)],12)


def heart(m,key,o,colors):
    hue,dark,rim,light=colors
    low=craft.enamel(dark)
    craft.wheel(m,key,o,ACROSS,[(-39,17,low,.67),(-31,29,low,.63),(-18,37,low,.44),
                                (0,38,craft.enamel(hue),.91),(18,37,low,.44),
                                (31,29,low,.63),(39,17,low,.67)],18)
    for s,_ in SIDES:
        craft.jewel_bearing(m,key,o+ACROSS*43*s,s,24.4,colors,True)


def neck(m,keys,spine,colors):
    """A single flexible core visible between overlaid segmented collars."""
    hue,dark,rim,light=colors
    joints=keys+[keys[-1]]
    m.sweep(joints,spine,[19,20,17,15],craft.enamel(dark),17,5)
    shade=craft.enamel(craft.shade(hue,dark,.33))
    for i,key in enumerate(keys):
        a,b=spine[i:i+2]
        axis=(b-a).normalized()
        mid=a.lerp(b,.46)
        craft.wheel(m,key,mid,axis,[(-16,17,shade,.43),(-14,22,rim,.88),(-12,23,craft.edge(rim),.98),
                                     (-9,22,shade,.52),(2,21,craft.enamel(hue),1.11),
                                     (11,18,shade,.74),(13,16,rim,.79)],15)
        for s,_ in SIDES:
            out=ACROSS*s
            craft.dart(m,key,b+out*16,mid+out*31+UP*4,a+out*21+UP*7,7.1,
                       shade,craft.edge(rim),out,6)


def diadem(m,key,head,s,colors,torn):
    """The paired prongs carry a coloured sliver of the broken Loom."""
    hue,dark,rim,light=colors
    out=ACROSS*s
    for j in range(3):
        a=head+V((-15+j*13,s*19,21))
        b=a+V((4+j*3,s*12,31))
        tip=a+V((9+j*22,s*14,(64 if j==0 else 53-j*3) if torn else 53-5*j))
        craft.dart(m,key,a,b,tip,11.8,craft.enamel(hue),rim,out,7,.85)
        craft.dart(m,key,a+out*4,b+out*9+UP*8,tip+out*.17,6.6,
                   craft.lamp(light,.56),craft.edge(rim),out,7,.73)


def mantle(m,key,head,s,colors):
    hue,dark,rim,light=colors
    radial=FRONT*59
    o=head+V((9,9*s,17))
    path=[o+radial*cos(a)+UP*49*sin(a)+ACROSS*s*(6+7*sin(a))
          for a in (.21,.69,1.19,1.71,2.26,2.82,3.34,3.83,4.27,4.67)]
    craft.streamer(m,key,path,[.55,6,8,8,6,4,3,3,2,.43],s,hue,rim,light,steps=3,twist=.16,weave='WashedLinen')
    q=head+V((9,s*26,65))
    craft.stone(m,key,q,s,6.72,9.8,light,rim)


def fringe(m,head,o,s,side,colors):
    hue,dark,rim,light=colors
    dyes=(craft.shade(hue,light,.42),hue,dark,craft.shade(hue,dark,.39))
    for j in range(4):
        a=o+V((-9,s*22,-7-j*5))
        path=[a,a+V((9,9*s,-34-j*4)),a+V((42,11*s,-62)),a+V((58,2*s,-91+j*7))]
        chain=[]
        for i,(q,t) in enumerate(zip(path,path[1:])):
            chain.append(m.bone('Strip'+str(j)+side+str(i),q,t,chain[-1] if chain else head))
        # A fan of strips descends from a common cheek clasp.
        dx=(1.5-j)*12
        guide=[a+V((-2,s*5,1)),path[1]+V((dx,s*(7-j*2),4)),
               path[2]+V((dx*1.4,s*(9-j*2),dx*.39)),
               path[3]+V((dx*1.1,s*(10-j*4),dx*.74))]
        craft.streamer(m,chain+[chain[-1]],guide,[4.8,8.3,6.7,.53],s,dyes[j],rim,light,
                       steps=4,twist=.28-.12*j)
    craft.jewel_bearing(m,head,o+V((-8,s*37,-19)),s,8.7,colors)


def train(m,body,root,s,side,colors,style):
    hue,dark,rim,light=colors
    for j in range(3):
        a=root+V((18,22*s,21-j*19))
        chain=[]
        path=[a+V((31*k,8*s*sin(k),sin(k*1.6+j)*14+k*(14-11*j))) for k in range(5)]
        for i,(q,t) in enumerate(zip(path,path[1:])):
            chain.append(m.bone('Fray'+str(j)+side+str(i),q,t,chain[-1] if chain else body))
        cloth=hue if j==1 else craft.shade(hue,dark,.51 if j==0 else .66)
        # Thread the fixed end through the heart rather than exposing
        # a hard cutoff at the back. Let the tips separate in profile.
        path[0]=root+V((6,21*s,16-j*16))
        path[-1]+=V((-4,3*s,s*(3-j)))
        ragged=style in ('rag','torn')
        widths=[5,17,15,11,8.6 if ragged else .92]
        craft.streamer(m,chain+[chain[-1]],path,widths,s,cloth,rim,light,
                       steps=5,twist=.42-.34*j,frayed=ragged)
        if style in ('rag','tail'):
            q=path[-1]-(path[-1]-path[-2]).normalized()*(7.7 if ragged else 2.5)
            craft.stone(m,chain[-1],q+ACROSS*s*1.5,s,5.4,9.3,light,rim)


def sundered(m,key,head,s,colors):
    """A sheared half-crown, broad where it leaves the bent neck."""
    hue,dark,rim,light=colors
    out=ACROSS*s
    def p(x,y,z):return head+V((x,s*y,z))
    halo=[p(16,22,11),p(44,28,27),p(64,26,55),p(49,24,78),
          p(21,17,85),p(1,15,82)]
    craft.streamer(m,key,halo,[8.,12.,7.,7.6,6.3,.38],s,dark,rim,light,steps=4,twist=.11)
    craft.dart(m,key,p(-7,21,38),p(-33,25,89),p(-56,21,59),11.5,
               craft.enamel(hue),craft.edge(rim),out,9,.69)
    craft.dart(m,key,p(-8,26,41),p(-34,36,96),p(-56,21,59),5.6,
               craft.enamel(dark),craft.lamp(light),out,9,.51)
    craft.stone(m,key,p(63,30,57),s,6.7,10.5,light,rim)


def unweave(m,kind):
    m.substrate = 'Wool'
    loom_finishes(m)
    index,style=RAVEL[kind]
    colors=DYES[index]
    root=V((37,0,91))
    body=m.bone('Body',root,root+UP*37,'Root')
    braid=m.pivot('Braid',root)
    loops=3 if style in ('knot','torn') else 2
    for j in range(loops):
        base=m.pivot('Loop'+str(j),root,braid)
        braid_loop(m,base,root,j,loops,colors)
    heart(m,braid,root,colors)
    spine=[root+V(d) for d in [(-16,0,31),(-36,-6,57),(-71,0,69),(-104,-1,50)]]
    keys=[]
    for i,(a,b) in enumerate(zip(spine,spine[1:])):
        keys.append(m.bone('Cord'+str(i),a,b,keys[-1] if keys else body))
    neck(m,keys,spine,colors)
    o=spine[-1]
    p=lambda x,y,z:o+V((x,y,z))
    head=m.bone('Head',o,p(-29,0,-12),keys[-1])
    craft.mask(m,head,o,colors,avian=False,tall=style=='torn')
    f=m.pivot('Needle',p(-34,0,-5),head)
    craft.reed(m,f,p(-21,0,-12),p(-43,0,-29),p(-59,0,-17),colors,filigree=True)
    m.pivot('Impact',p(-59,0,-17),f)
    for s,side in SIDES:
        if style=='shear':
            tine=m.pivot('Shear'+side,p(-23,s*15,-11),f)
            craft.fang(m,tine,p(-23,s*15,-11),p(-52,s*43,-29),p(-74,s*4,-11),s,colors)
        if style in ('torn','knot'):
            diadem(m,head,o,s,colors,style=='torn')
        if style=='torn':
            sundered(m,head,o,s,colors)
        if style=='scarf':
            mantle(m,head,o,s,colors)
        fringe(m,head,o,s,side,colors)
        train(m,body,root,s,side,colors,style)
