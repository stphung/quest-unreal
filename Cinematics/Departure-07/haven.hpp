// Farewell on the hill in Sunny Fields. The bridge, keep and windows use
// the same model again at the smaller scale of the branch in bough.hpp.
#pragma once
namespace Haven {
const V shell=rgb(0x9b7b59),tile=rgb(0x2d4971),trim=rgb(0xe0ae64),loam=rgb(0x382b3e);
const V honey={1,.484f,.143f},wine=rgb(0x98243b),forest=rgb(0x20424a);
const V ochre=rgb(0xca8941),fern=rgb(0x54682e),soil=rgb(0x513f40);
inline float sq(float x){return x*x;}
inline V cylinder(float a){return {sinf(a),0,cosf(a)};}

// Windows and pennants belong to the fixed architecture. Store their
// world anchors when building the scenery and animate only these pieces.
struct Window {V p,w,u; float gain,out;};
struct Flag {V p;float size;};
struct Village {
    vector<Window> lights;
    vector<Flag> flags;
    bool miniature=false;
    void lamp(V p,V w,V u,float power,float fade){
        if(miniature){
            quad(p-u-w,p-u+w,p+u+w,p+u-w,light(V{1,.266f,.046f}*power*.93f));
        }else{
            lights.push_back({p,w,u,power,fade});
        }
    }
    void dusk(float t) const {
        SurfaceScope panes(Surface::Glass);
        for(auto &l:lights){
            const float f=S(l.out-.21f,l.out+.33f,t);
            const float k=(1-.98f*f)*(.957f+.042f*sinf(5*t+l.out*7));
            V c=light(mixv(V{.069f,.054f,.096f},honey*l.gain,k));
            const V &p=l.p,&u=l.u,&w=l.w;
            quad(p-u-w,p-u+w,p+u+w,p+u-w,c);
            tri(p+u-w,p+u+w,p+u*1.54f,c);
        }
        SurfaceScope cloth(Surface::Cloth);
        for(const auto &f:flags){
            auto wrap=[&](float a,float b){
                const float d=8*a-3.4f*t+f.p.x;
                const float fold=a*(1-.22f*sinf(b*PI));
                return f.p+V{-1.97f*fold,.20f*a*sinf(d)-.66f*b+.065f*a*cosf(2*d),
                             .26f*a*cosf(d+b*.71f)-.22f*a}*f.size;
            };
            for(int i=0;i<25;i++)for(int j=0;j<6;j++){
                float a=i/25.f,b=j/6.f,aa=(i+1)/25.f,bb=(j+1)/6.f;
                quad(wrap(a,b),wrap(aa,b),wrap(aa,bb),wrap(a,bb),
                     j==0?trim:wine*(.93f+.21f*cosf(8*a-3.4f*t+f.p.x)));
            }
        }
    }
};

// The three weather skirts, corbelled drum, heraldic standards and
// footprint follow SunnyFields.cpp, rotated for this camera's Y-up frame.
void drum(V o,float y0,float y1,float r0,float r1,V color,int n){
    for(int k=0;k<n;k++){
        V a=cylinder(k*tau/n),b=cylinder((k+1)*tau/n);
        V p=o+Y*y0,q=o+Y*y1;
        quad(p+a*r0,p+b*r0,q+b*r1,q+a*r1,color*(.98f+.055f*sinf(k*3.29f+y0)));
    }
}
void keep(V base,float height,float w,bool banner,Village &town){
    const bool small=town.miniature;
    const int n=small?10:18;
    SurfaceScope masonry(Surface::Stone);
    V eave=base+Y*height;
    drum(base,0,height,w*1.07f,w*.93f,shell,n);
    for(float level:{.29f,.64f,.919f}){
        float r=w*(1.13f-level*.11f),u=level*height;
        drum(base,u-w*.082f,u,r*.91f,r,shell*.62f,n);
        drum(base,u,u+w*.056f,r,r,level<.8f?shell*1.23f:trim,n);
    }
    drum(eave,-.44f*w,0,.92f*w,1.16f*w,shell*.72f,n);
    drum(eave,-.14f*w,.01f*w,1.18f*w,1.18f*w,trim,n);
    for(int j=0;j<(small?7:12);j++){
        float a=j*tau/(small?7:12);
        V normal=cylinder(a),side=cross(Y,normal);
        V p=eave+normal*(.99f*w)-Y*(.889f*w);
        V width=side*(.094f*w),high=Y*(.218f*w);
        box(p,width*1.64f,high*1.46f,normal*(.043f*w),loam*.82f);
        const float power=rnd(1.41f,3.41f);
        const float delay=j%4==1?500.f:rnd(6.1f,15.2f);
        town.lamp(p+normal*(.061f*w),width,high,power,delay);
        if(!small){
            V column=base+normal*(w*1.015f);
            drum(column,0,.62f*height,.125f*w,.079f*w,shell*1.11f,7);
            drum(column,.6f*height,.617f*height,.121f*w,.11f*w,trim,7);
            box(p-high*1.46f,width*1.93f,high*.119f,normal*(.114f*w),shell*1.44f);
            if(height>4.6f*w && !(j%2)){
                V slit=p-Y*height*.31f+normal*w*.036f;
                box(slit,width*1.22f,high,normal*(.052f*w),loam);
                town.lamp(slit+normal*(.061f*w),width*.66f,high*.75f,power*.61f,delay+1);
            }
            auto foot=eave+normal*w*1.017f;
            box(foot-Y*w*.16f,side*w*.057f,Y*w*.17f,normal*w*.103f,shell*1.15f);
        }
    }
    {
        SurfaceScope roofing(Surface::Enamel);
        for(int band=0;band<3;band++){
            float a=band*.79f*w,b=a+.84f*w,r=(1.39f-.44f*band)*w;
            drum(eave,a-.03f*w,a+.044f*w,r*.82f,r,tile*.44f,n);
            drum(eave,a+.044f*w,a+.093f*w,r,r*.981f,band==0?trim:tile*1.76f,n);
            float q=(.82f-.39f*band)*w;
            drum(eave,a+.093f*w,b,r*.981f,q,tile*(.82f+band*.18f),n);
            if(!small)for(int j=0;j<n;j+=3){
                V axis=cylinder(j*tau/n);
                line(eave+Y*(a+.044f*w)+axis*r,eave+b*Y+axis*q,.016f*w,tile*1.81f,5);
            }
        }
    }
    V cap=eave+Y*2.40f*w;
    drum(cap,0,w*.69f,w*.062f,w*.014f,trim,7);
    if(banner){
        V tip=cap+Y*w*.56f;
        if(small)tri(tip,tip-Y*.53f*w,tip-X*1.73f*w-Y*.076f*w,wine*1.44f);
        else{
            ball(tip+Y*.085f*w,V{.079,.079,.079}*w,trim,10);
            town.flags.push_back({tip,w});
        }
    }
}
void arch(V center,V axis,float span,float depth,V color,int stones){
    const V front=cross(axis,Y);
    for(int j=0;j<stones;j++){
        float a=PI*(j+.5f)/stones;
        V r=axis*cosf(a)+Y*sinf(a),d=cross(front,r);
        box(center+r*span,r*(j==stones/2?.198f:.121f)*span,d*(1.63f*span/stones),front*depth,
            j==stones/2?trim:color*(j%2?.915f:1.111f));
    }
}
void castle(V o,float s,Village &town){
    auto offset=[&](float x,float y,float z){return o+s*V{x,y,z};};
    SurfaceScope masonry(Surface::Stone);
    block(offset(0,257,0),V{167,63,125}*s,shell*.88f);
    for(float i:{221,273,296})block(offset(0,i,0),V{171,4,129}*s,i==273?trim:shell*.68f);
    keep(offset(0,234,0),252*s,54*s,true,town);
    keep(offset(-96,180,-28),210*s,37*s,false,town);
    keep(offset(86,180,74),198*s,46*s,true,town);
    keep(offset(-183,157,97),153*s,31*s,true,town);
    keep(offset(169,149,100),128*s,34*s,false,town);
    keep(offset(-48,165,153),148*s,39*s,false,town);
    keep(offset(62,207,-60),301*s,29*s,false,town);
    V gate=offset(-34,160,253);
    block(gate,V{169,113,31}*s,shell*.91f);
    block(gate+V{0,101,5}*s,V{176,7,36}*s,loam);
    block(gate+V{0,110,5}*s,V{176,4,42}*s,shell*1.32f);
    for(int j=-6;j<=6;j++)block(gate+V{26.f*j,123,29}*s,V{8,11,9}*s,shell);
    V door=gate+V{0,22,34}*s;
    block(door-Y*s*36,V{41,42,5}*s,loam*.41f);
    ball(door,V{38,37,7}*s,loam*.41f,16);
    arch(door+Z*s*3,X,42*s,8*s,shell*1.27f,13);
    for(float side:{-1.f,1.f}){
        V jamb=door+X*side*s*41;
        block(jamb-Y*s*43,V{6,46,11}*s,shell*1.17f);
        keep(door+V{side*136,-99,11}*s,(side<0?211:184)*s,(side<0?31:29)*s,side>0,town);
        V emblem=door+V{76*side,72,7}*s;
        block(emblem-Y*44*s,V{13,45,3}*s,wine*1.32f);
        block(emblem,V{18,3,4}*s,trim);
        tri(emblem+V{0,-26,5}*s,emblem+V{10,-44,5}*s,emblem+V{-10,-44,5}*s,trim);
        town.lamp(jamb+V{16*side,-10,11}*s,X*5*s,Y*12*s,4.4f,500.f);
    }
    // A miniature Origin Thread sits above the doorway.
    V star=door+V{0,68,14}*s;
    vector<V> aureole;
    for(int j=0;j<=18;j++)aureole.push_back(star+polar(tau*j/18.f)*16*s);
    tube(aureole,{2*s},trim,8);
    for(int j=0;j<8;j++){
        V d=polar(j*PI*.25f),b=cross(d,Z);
        tri(star+b*s*3,star-b*s*3,star+d*s*(j%2?7:14),light(honey*3.4f));
    }
    for(int j=-5;j<=5;j++){
        V p=door+V{j*24.f,37,1}*s;
        if(abs(j)>=3)town.lamp(p,X*3.5f*s,Y*7.5f*s,2.2f,j%2?11.f:500.f);
    }
}
void bridge(V start,V step,int count,float w,Village &town){
    SurfaceScope masonry(Surface::Stone);
    V direction=unit(step),ax=unit(V{step.x,0,step.z}),normal=cross(ax,Y);
    float run=length(step)*.5f;
    for(int i=0;i<=count;i++){
        V p=start+step*i;
        box(p-Y*2.34f*run,ax*.224f*run,Y*2.4f*run,normal*w,shell*.735f);
        for(float h:{.02f,.59f,1.41f,3.5f}){
            box(p-Y*h*run,ax*.285f*run,Y*.087f*run,normal*w*1.153f,h==.02f?shell*1.2f:shell*.65f);
        }
        V cap=p+Y*run*.19f;
        box(cap,ax*run*.111f,Y*run*.142f,normal*w*.64f,trim*.64f);
        town.lamp(cap+Y*run*.175f,ax*run*.045f,Y*run*.069f,2.8f,i%5?6.13f+i*.75f:500.f);
        if(i==count)break;
        const V edge=p+step*.5f;
        box(edge-Y*run*.16f,direction*run*1.01f,Y*.15f*run,normal*w*.921f,shell*.89f);
        box(edge+Y*.026f*run,direction*run*1.01f,Y*.031f*run,normal*w*.966f,trim);
        const V center=edge-Y*run*1.196f;
        arch(center,ax,.878f*run,w*.925f,shell*.957f,town.miniature?9:15);
        for(float side:{1.f,-1.f}){
            for(int j=0;j<6;j++){
                float a=j/6.f,b=(j+1)/6.f;
                V u=center+ax*side*run*a,v=center+ax*side*run*b;
                V left=u+Y*run*sqrtf(1.f-a*a),right=v+Y*run*sqrtf(1.f-b*b);
                V upper=u+Y*run*(.989f+a*direction.y*side);
                V end=v+Y*run*(.989f+b*direction.y*side);
                for(float sign:{-1.f,1.f}){
                    V z=normal*w*.829f*sign;
                    quad(left+z,right+z,end+z,upper+z,shell*.753f);
                }
            }
        }
    }
}
void cottage(V o,float s,int room,Village &town){
    SurfaceScope tag(Surface::Wood);
    const int roofColors[]={0x226164,0x244973,0x8d2e31,0x254f6a,0x375e62,0x573b58};
    auto at=[&](V p){return o+s*p;};
    const V blue=rgb(roofColors[room%6]);
    block(o-Y*.41f*s,V{.777,1.14,.673}*s,shell);
    for(float j:{-1.f,1.f}){
        V a=at(V{j*.946f,.61f,0}),b=at(V{0,1.43,0});
        tri(at(V{-.774f,.68f,.666f*j}),at(V{.774f,.68f,.666f*j}),at(V{0,1.39f,.666f*j}),shell*.78f);
        box((a+b)*.5f,(a-b)*.53f,Y*.07f*s,Z*.887f*s,blue);
        for(float t:{-1.f,1.f}){
            beam(a+Z*.89f*t*s,b+Z*.89f*t*s,.037f*s,.047f*s,trim*.87f);
            V post=at(V{j*.768f,.58f,t*.66f});
            line(post-Y*1.16f*s,post,.086f*s,soil,6);
            if(!town.miniature){
                V p=at(V{j*.789f,.22f,t*.32f});
                box(p,Z*.136f*s,Y*.224f*s,X*.028f*s,loam);
                const float power=rnd(1.07f,3.3f),fade=rnd(5,16);
                town.lamp(p+X*.033f*s*j,Z*.079f*s,Y*.147f*s,power,fade);
            }
        }
        V p=at(V{.377f*j,.233f,.677f});
        block(p,V{.178,.242,.044}*s,soil*.66f);
        const float power=rnd(1.3f,4.3f),fade=room%4?rnd(7,13):500.f;
        town.lamp(p+Z*.068f*s,X*.102f*s,Y*.158f*s,power,fade);
    }
    V p=at(V{0,.98f,.696f});
    const float power=rnd(1.3f,4.3f),fade=room%4?rnd(8,12):500.f;
    town.lamp(p,X*.097f*s,Y*.095f*s,power,fade);
    block(at(V{-.462f,1.16f,-.411f}),V{.093,.422,.106}*s,shell*.69f);
    beam(at(V{0,1.467,-.99}),at(V{0,1.467,.99}),.057f*s,.057f*s,trim*.91f);
}

// The familiar green-to-blue conifers of the field. The silhouette breaks
// into sprays, each lit on one top plane and dark under the branch above.
void spruceSpray(V foot,V d,float radius,float level,int detail,V color,float flare){
    V side=cross(Y,d);
    V knee=foot+(d*.29f-Y*.42f)*radius,tip=foot+(d-Y*.25f)*radius;
    V mid=foot+(d*.63f-Y*.39f)*radius;
    V apex=foot+Y*radius*.51f;
    for(float sign:{-1.f,1.f}){
        V spread=radius*side*sign;
        V a=foot+spread*.533f-Y*radius*.23f;
        V b=mid+spread*.262f-Y*radius*.173f;
        V tone=color*(sign<0?.81f:1.09f);
        tri(apex,foot,a,tone*.73f);tri(apex,a,mid,tone*.89f);
        tri(mid,a,b,tone*.91f);tri(mid,b,tip,tone*1.23f);
        tri(knee,b,a,tone*.69f);
        for(int j=0;j<detail;j++){
            float u=.12f+.67f*j/float(detail);
            V origin=mixv(foot,tip,u)-Y*radius*(.17f*sinf(PI*u));
            V dist=spread*((.057f+.316f*(1-u))*(.983f+.188f*sinf(j*5.4f+sign+flare)));
            V end=origin+dist+(d*.362f-Y*.292f+Y*.178f*cosf(9.3f*j+flare))*radius*(1.16f-.49f*u);
            V ridge=mixv(origin,end,.41f)+Y*radius*.071f;
            V L=dist*.42f,Y0=Y*radius*.11f;
            V leaf=tone*(.83f+.191f*level+.13f*cosf(7*flare+j));
            tri(origin-L,ridge,end,leaf*.86f);tri(origin+L,ridge,end,leaf*1.06f);
            tri(origin-L,ridge,origin+L,leaf*.91f);
            tri(end,mixv(origin-L,end,.43f),end-Y0+d*.063f*radius,leaf*.81f);
        }
    }
}
void fir(V o,float height,bool snow=false,int quality=1){
    SurfaceScope tag(Surface::Leaf);
    float lean=rnd(-.071f,.074f),offset=rnd(.2f,5.2f);
    float sweep=rnd(.82f,1.21f)*height;
    V tint=mixv(rgb(0x172b45),snow?rgb(0x3f6b78):rgb(0x2c5250),rnd(.11f,.95f));
    V axis=(Y+X*lean)*height;
    if(quality>0)tube({o-Y*.13f*height,o+axis*.924f},{.031f*height,.007f*height},loam,6);
    const int layers=4+quality*2,fan=4+quality*2;
    for(int j=0;j<layers;j++){
        float level=j/float(layers);
        V foot=o+axis*(.114f+.823f*level);
        float phase=offset+j*2.143f;
        V apex=foot+axis*(quality?.292f-.13f*level:.37f-.141f*level);
        if(quality>1){
            for(int k=0;k<fan;k++){
                float a=phase+k*tau/fan+.094f*sinf(3.12f*j+1.96f*k);
                float radius=sweep*(.21f-.151f*level)*(.91f+.229f*cosf(k*4.1f+j*.91f));
                V root=foot+Y*height*(.03f*sinf(a+1.7f*j));
                V shade=tint*(.947f+.31f*level+.131f*cosf(7*a));
                spruceSpray(root,cylinder(a),radius,level,4,shade,a);
            }
        }
        for(int k=0;k<fan;k++){
            V d=cylinder(phase+k*tau/fan),side=cross(Y,d);
            float w=sweep*(1-.68f*level)*rnd(.148f,.232f)*(quality>1?.67f:1.f);
            V a=foot+side*(w*.72f),b=foot-side*(w*.77f);
            V point=foot+d*w-Y*w*rnd(.27f,.73f);
            V col=tint*(.73f+.52f*level+.116f*sinf(2*k+j));
            if(!quality){
                tri(a,point,apex,col);
                tri(point,b,apex,col*.87f);
                continue;
            }
            V neck=mixv(point,apex,.41f)-d*w*.121f;
            tri(a,point,neck,col*.861f);tri(neck,point,b,col*.566f);
            tri(a,neck,apex,col*1.071f);tri(neck,b,apex,col*.909f);
            if(quality>1){
                for(float sign:{-1.f,1.f}){
                    V next=point+side*(sign*.377f*w)+Y*w*.169f;
                    tri(neck,point+Y*.08f*w,next,col*(sign>0?.77f:1.17f));
                    tri(foot,next,neck,col*.864f);
                }
            }
            if(snow){
                const V lift=Y*w*.094f;
                tri(point+lift+d*w*.066f,a+lift,apex,rgb(0xb4ced7)*(.59f+.41f*level));
            }
        }
    }
}

// Tapered ribbons of terrain. The hanging valley points back to the
// entrance to the keep. Staggered foothills overlap the distant snowline.
void mountains(){
    seed=97024;
    SurfaceScope terrain(Surface::Stone);
    constexpr int N=428;
    for(int layer=0;layer<5;layer++){
        float radius=178.f-layer*28.f;
        V color=mixv(rgb(0x66779c),rgb(0x22344e),layer*.233f);
        auto spine=[&](float t){
            float phi=t*1.24f+.392f,arc=phi*5.22f+1.824f*layer;
            float fold=.41f*sinf(3.62f*arc)+.57f*cosf(arc*.886f)+.21f*cosf(8.813f*arc)+.098f*sinf(17.11f*arc);
            float valley=expf(-sq((phi-.445f)/.329f));
            return radius*(.061f-.034f*layer+.061f*fold+.163f*(1.f-valley)/(1+layer*.71f));
        };
        V old[6],past[6];
        for(int i=0;i<=N+196;i++){
            float t=(i*2.f/N-1),phi=t*1.24f+.392f;
            float summit=spine(t)-radius*.085f*S(.98f,1.52f,phi),edge=summit+radius*(.0029f*sinf(i*.919f)+.0018f*cosf(i*1.69f));
            float cut=S(.022f,.189f,edge/radius)*(.038f+.032f*sinf(phi*71.f)+.029f*cosf(41.f*phi));
            float fall[6]={0,cut*.84f+.003f,cut+.028f,.149f,.257f,.65f};
            V next[6],normal[6];
            for(int j=0;j<6;j++){
                float bend=.0039f*j*cosf(phi*11+layer);
                V ray=V{sinf(phi+bend),0,-cosf(phi+bend)};
                float r=radius*(1.f-.36f*fall[j]+.018f*cosf(phi*37+layer)*j*.413f);
                next[j]=ray*r+Y*(edge-radius*fall[j]);
                float flank=(spine(t-.008f)-spine(t+.008f))/(.03f*radius);
                normal[j]=unit(-ray+Y*(.13f+.32f/(j+1))+cross(ray,Y)*flank*1.35f);
                if(i&&j){
                    const float strength=1.f+.113f*sinf(i*.224f+j*1.06f)+.085f*cosf(i*.511f);
                    V tint=color*strength;
                    if(j==1 && layer<=2){
                        tint=mixv(tint,rgb(0xe2d7cd),.87f*S(.021f,.062f,cut));
                    }
                    const V base=tint*(1-.073f*j);
                    vtx(old[j-1],past[j-1],tint);
                    vtx(old[j],past[j],base);vtx(next[j],normal[j],base);
                    vtx(next[j],normal[j],base);
                    vtx(next[j-1],normal[j-1],tint);vtx(old[j-1],past[j-1],tint);
                }
            }
            if(layer>=2){
                float heat=1.f-.41f*expf(-sq((phi-.36f)*5.f));
                float tall=radius*rnd(.013f,.056f)*heat;
                V root=next[0]-Y*tall*.176f;
                fir(root,tall,false,0);
                if(layer==4 && i%2)fir(root+X*.555f-Y*.381f,tall*1.285f,false,0);
            }
            memcpy(old,next,sizeof(old));memcpy(past,normal,sizeof(past));
        }
    }
}

// Cubic paths with an explicit fourth component for the radius. Sampling
// a transported cross section lets each fold twist with the grain.
struct Fork {V o;float radius;};
struct Hoop {V p,x,y;float size;};
V furrow(const Hoop &h,float a,float t){
    float spin=a+.493f*t+.172f*cosf(6.1f*t);
    float size=h.size*(1+.062f*cosf(11*a+2*t)+.073f*sinf(5*a+3*t)+.041f*cosf(21*a+t));
    return (h.x*cosf(spin)+h.y*sinf(spin))*size;
}
void knot(const vector<Fork> &control,V wood,bool riven=false){
    SurfaceScope timber(Surface::Bark);
    int n=(int(control.size())-1)*8;
    vector<Hoop> sections(n+1);
    for(int i=0;i<=n;i++){
        int l=min(i/8,int(control.size())-2);
        float t=i/8.f-l,p=t*t,q=t*p;
        auto &a=control[max(l-1,0)],&b=control[l],&c=control[l+1],&d=control[min(l+2,int(control.size())-1)];
        const V point=(a.o*(-t+2*p-q)+b.o*(2-5*p+3*q)+c.o*(t+4*p-3*q)+d.o*(q-p))*.5f;
        sections[i]={point,O,O,mixv(b.radius,c.radius,t)};
    }
    V x=Z;
    constexpr int sides=45;
    V old[sides],normals[sides];
    for(int i=0;i<=n;i++){
        Hoop &hoop=sections[i];
        V axis=unit(sections[min(i+1,n)].p-sections[max(i-1,0)].p);
        V y=unit(cross(axis,x));x=unit(cross(y,axis));hoop.x=x;hoop.y=y;
        float t=i/float(n);
        V next[sides],nextNormals[sides];
        for(int j=0;j<sides;j++){
            float a=j*tau/sides;
            next[j]=hoop.p+furrow(hoop,a,t);
            nextNormals[j]=unit(cross(furrow(hoop,a+.016f,t)-furrow(hoop,a-.016f,t),axis));
        }
        if(i)for(int j=0;j<sides;j++){
            int k=(j+1)%sides;
            float m=.74f+.187f*sinf(j*1.11f+2.38f*t)+.226f*cosf(j*.728f-.85f*t);
            V tint=wood*m;
            vtx(old[j],normals[j],tint);vtx(old[k],normals[k],tint);vtx(next[k],nextNormals[k],tint);
            vtx(next[k],nextNormals[k],tint);vtx(next[j],nextNormals[j],tint);vtx(old[j],normals[j],tint);
        }
        memcpy(old,next,sizeof(old));memcpy(normals,nextNormals,sizeof(normals));
    }
    for(int j=0;j<17;j++){
        vector<V> vein;vector<float> widths;
        for(int i=0;i<=n;i++){
            float t=i/float(n);
            const Hoop &hoop=sections[i];
            float a=j*tau/17+.163f*sinf(t*12+j)+.096f*cosf(t*5-j);
            V r=furrow(hoop,a,t);
            float size=hoop.size*(.061f+.015f*cosf(17*t+j)+.043f*sinf(8*t+j));
            vein.push_back(hoop.p+r*.98f);
            widths.push_back(.83f*size);
        }
        tube(vein,widths,wood*(.79f+.29f*cosf(2.74f*j)),7,.084f);
    }
    if(!riven)return;
    // Fire in the grain. Only the deepest cuts go incandescent.
    SurfaceScope fire(Surface::Thread);
    for(int j=0;j<11;j++){
        vector<V> split;vector<float> widths;
        int run=int(rnd(.23f,.71f)*n),start=int(rnd(0,n-run));
        float a=rnd(-1.71f,1.31f);
        for(int i=0;i<=run;i++){
            float t=(start+i)/float(n);
            const Hoop &hoop=sections[start+i];
            if(i%4==0)a+=rnd(-.086f,.123f);
            V r=furrow(hoop,a+.082f*sinf(t*11+j),t);
            split.push_back(hoop.p+r*1.014f);
            float bulge=sinf(PI*i/run);
            widths.push_back(hoop.size*max(.0001f,.012f*bulge)*rnd(.53f,1.45f));
        }
        tube(split,widths,light(V{1,.072f,.009f}*rnd(.37f,1.38f)),5);
    }
}

// Thin twigs split obliquely rather than growing as radial spokes.
void twig(V o,V direction,float distance,float width,int depth,V timber){
    SurfaceScope tag(Surface::Bark);
    V dir=unit(direction);
    vector<V> path{o};vector<float> widths{width};
    const float swing=rnd(-.52f,.52f);
    for(int k=1;k<=9;k++){
        dir=unit(rot(dir,.086f*swing+.156f*sinf(.81f*k+o.x))+jitter()*.092f);
        o+=dir*(distance/9);
        path.push_back(o);widths.push_back(width*(1.f-.986f*k/9));
    }
    tube(path,widths,timber,depth>1?9:5,.094f);
    if(depth>0){
        for(int k=0;k<3;k++){
            int i=k*2+4;
            float turn=rnd(.39f,.841f)*(k==1?-1:1);
            V d=rot(unit(path[i]-path[i-1]),turn)+Z*rnd(-.29f,.29f);
            float reach=rnd(.28f,.64f)*distance;
            twig(path[i],d,reach,widths[i]*.71f,depth-1,timber*(.92f+.07f*k));
        }
    }
}


float valley(float x,float z,float seat){
    float rise=5.14f*expf(-sq((x-seat)*.088f)-sq((z+45)*.11f));
    float edge=8.4f*S(12,36,fabsf(x-seat))*(.78f+.22f*sinf(x*.38f));
    edge+=3.3f*S(15,27,fabsf(x-seat))*cosf(z*.179f+x*.087f);
    return -10.91f+rise+edge-3.01f*expf(-sq((x-seat)*.262f)-sq((z+40)*.247f))+1.79f*sinf(.142f*x-.139f*z)+1.36f*cosf(x*.27f+.21f*z)
          +.37f*cosf(x*1.12f-.87f*z)+.16f*cosf(x*1.93f+.737f*z);
}
void terrace(V base,float s){
    // Deep foundations under both flanking towers. The gate opens onto
    // a short flying stair, then down to a lantern route through the firs.
    SurfaceScope tag(Surface::Stone);
    V gate=base+V{-34,105,315}*s;
    V cliff=gate-Z*146*s;
    block(cliff-Y*127*s,V{184,116,185}*s,shell*.755f);
    for(int level=0;level<4;level++){
        V tier=cliff-Y*(11.f+level*68.f)*s;
        V size=V{196.f+level*9.f,7,191.f+level*14.f}*s;
        block(tier,size,shell*1.117f);
        block(tier-Y*s*9,size*V{1,.54,1},loam);
        if(level!=3)block(tier-Y*43*s,size*V{.993f,3.98f,.988f},shell*.79f);
    }
    for(float side:{-1.f,1.f}){
        V buttress=base+V{side*136-34,0,298}*s;
        drum(buttress,-123*s,99*s,54*s,35*s,shell*.75f,15);
        drum(buttress,89*s,103*s,41*s,39*s,shell*1.33f,15);
        for(int j=0;j<8;j++){
            V root=base+V{side*(192.f+13.1f*sinf(j*2.3f)),86.f+.97f*j,301.f-j*60.f}*s;
            block(root-Y*71*s,V{14,86,13}*s,shell*.828f);
            block(root+Y*11*s,V{16,4.6f,17}*s,shell*1.227f);
        }
    }
    V top=gate-Y*4*s;
    auto step=[&](float t){return top+V{3.4f*t*t,-1.98f*t,4.7f*t-1.28f*t*t}*(s/.026f);};
    for(int j=0;j<26;j++){
        V p=step(j/26.f),q=step((j+1)/26.f),d=unit((q-p)*V{1,0,1}),ax=cross(Y,d);
        float r=mixv(.87f,.697f,j/26.f);
        V mid=(p+q)*.5f;
        box(mid-Y*.352f,ax*r,Y*.366f,d*length(q-p)*.678f,shell*(j%2?.885f:1.044f));
        box(mid-Y*3.78f,ax*r,Y*3.39f,d*length(q-p)*.752f,soil*.82f);
        for(float side:{-1.f,1.f}){
            V k=mid+ax*side*r;
            box(k-Y*.81f,ax*.129f,Y*1.08f,d*length(q-p)*1.14f,loam);
            box(k+Y*.245f,ax*.135f,Y*.044f,d*length(q-p)*.89f,shell*1.24f);
            if(j%5==0){
                block(k+Y*.347f,V{.127,.107,.127},shell);
                ball(k+Y*.509f,V{.076,.094,.076},light(honey*2.46f),8);
            }
        }
    }
    // Tie the foot of the stair into the slope with a winding lantern path.
    const V foot=step(1.f);
    auto approach=[&](float t){
        V p=foot+V{t*6.17f,0,1.61f*t+1.16f*sinf(4*t)};
        p.y=mixv(foot.y,valley(p.x,p.z,base.x),S(0,.917f,t))+.036f;
        return p;
    };
    for(int j=0;j<27;j++){
        V p=approach(j/27.f),q=approach((j+1)/27.f);
        V run=q-p,across=unit(cross(Y,run));
        float width=.78f-.31f*j/27.f;
        V mid=(p+q)*.5f;
        box(mid-Y*.067f,across*width,Y*.133f,run*.61f,shell*.84f);
        box(mid-Y*2.7f,across*(width*.97f),Y*2.671f,run*.88f,soil*.63f);
        if(j%5==1){
            V marker=mid+across*(width-.13f);
            block(marker+Y*.13f,V{.118,.22,.12},shell*.83f);
            ball(marker+Y*.41f,V{.069,.091,.069},light(honey*1.71f),8);
        }
    }
    seed=3512;
    for(int i=0;i<98;i++){
        float x=rnd(-12.f,11.f),z=rnd(5.9f,14.71f);
        if(x<4.1f&&x>-3.f&&z<11.31f)continue;
        V p=base+V{x,0,z};
        p.y=valley(p.x,p.z,base.x)-.54f;
        fir(p,rnd(1.34f,2.76f),false,1);
    }
}
void valleyFloor(Village &town,bool launch){
    seed=4434;
    SurfaceScope ground(Surface::Grass);
    float seat=launch?30:14;
    constexpr int NX=178,NZ=49;
    V past[NX],np[NX],cp[NX];
    auto at=[&](float a,float b){
        return V{a,valley(a,b,seat),b};
    };
    for(int j=0;j<NZ;j++){
        V row[NX],nr[NX],cr[NX];
        for(int k=0;k<NX;k++){
            float x=-117+k*1.46f,z=-72+j*1.227f;
            row[k]=at(x,z);
            nr[k]=unit(cross(at(x,z+.65f)-at(x,z-.65f),at(x+.7f,z)-at(x-.7f,z)));
            float wave=.5f+.17f*sinf(.31f*x+.53f*z)+.21f*cosf(.92f*x-.17f*z);
            cr[k]=mixv(rgb(0x21243c),rgb(0x61764d),wave);
            if(k&&j){
                vtx(row[k-1],nr[k-1],cr[k-1]);vtx(row[k],nr[k],cr[k]);vtx(past[k],np[k],cp[k]);
                vtx(past[k],np[k],cp[k]);vtx(past[k-1],np[k-1],cp[k-1]);vtx(row[k-1],nr[k-1],cr[k-1]);
            }
        }
        memcpy(past,row,sizeof(past));memcpy(np,nr,sizeof(np));memcpy(cp,cr,sizeof(cp));
    }
    for(int i=0;i<1120;i++){
        float x=rnd(-97,117),z=rnd(-69,-18);
        float eyeLine=S(3.f,22.f,abs(x-seat));
        if((x-seat>3 && x-seat<32 && z>-43 && z<-19) || (fabsf(x-seat)<10 && z>-55))continue;
        float height=rnd(2.4f,9.18f)*(.47f+.59f*eyeLine);
        if(launch && z>-36 && x>17)height*=.51f;
        fir(at(x,z)-Y*.83f,height,false,((z>-38||height>6.f)&&i%3==0));
    }
    // Little inhabited terraces wind around the keep's foot.
    for(int i=0;i<79;i++){
        float f=i/79.f;
        float r=15.6f+2.7f*sinf(17*f);
        float x=seat+cosf(f*4.96f+.11f)*r+rnd(-2.8f,2.8f),z=-46+sinf(f*4.96f+.11f)*r+rnd(-3.7f,2.8f);
        if(z<-43 || fabsf(x-seat)<4.f)continue;
        cottage(at(x,z)+Y*.35f,rnd(.63f,1.29f),i,town);
    }
    V castleBase={seat,-7.42f,-49.f};
    constexpr float s=.026f;
    for(int j=0;j<22;j++){
        V c=castleBase+V{rnd(-5.41f,5.f),rnd(-1.62f,1.24f),rnd(-1.5f,5.34f)};
        V size={rnd(1.42f,3.61f),6.37f-.362f*abs(c.x-seat),rnd(2.14f,3.47f)};
        ball(c-Y*2.82f,size,rgb(0x454357)*rnd(.77f,1.233f),12);
    }
    castle(castleBase,s,town);
    terrace(castleBase,s);
    bridge(castleBase+V{4.15f,4.17f,3.4f},V{4.1f,-.105f,1.27f},12,.946f,town);
    // An aqueduct in the distance continues behind the foreground ridge.
    bridge(V{seat-83.f,-4.91f,-50.8f},V{5.11f,.092f,.318f},16,.863f,town);
}
void tree(bool launch){
    seed=1635;
    // Follow the horizon, leaving air between the hanging twig tips and
    // the crest of the keep. In profile the bow needs a clear runway.
    float dy=launch?7.f:0.f;
    V lift=Y*dy;
    V bark=rgb(0x563346);
    knot({{{-24,-22,-37},7.2f},{{-20,-3,-38},6.3f},{{-19,8,-38},4.1f},
        {{-22,22,-40},3.74f},{{-31,32,-44},2.03f},{{-40,45,-41},.21f}},bark,true);
    knot({{{-20,6,-38},3.8f},{{-12,7+dy*.51f,-37},2.82f},{{-6,9+dy,-37},2.16f},
        {{-.79f,11+dy,-36},1.68f},{{4.3f,15.7f+dy,-34},.87f},{{8.f,19.4f+dy,-38},.3f},
        {{15.3f,23+dy,-38},.047f}},bark,true);
    twig(V{-13,8+dy*.46f,-37},V{-.19f,.78f,-.22f},17,.98f,4,bark);
    twig(V{-3.8f,10,-37}+lift,V{.84f,-.15f,.21f},10.3f,.651f,3,bark);
    twig(V{.96f,12.3f,-35}+lift,V{-.11f,1,-.19f},13.4f,.893f,3,bark);
    twig(V{4.3f,15.7f,-34}+lift,V{1,.068f,.07f},8.82f,.376f,4,bark);
    twig(V{-22,21,-40},V{-.77f,.55f,-.21f},28,2.83f,3,bark);
    twig(V{-20,3,-39},V{-.9f,.34f,.12f},26,2.03f,4,bark);
    for(int i=0;i<8;i++){
        float x=-16.f+2.58f*i;
        float base=7.8f+.24f*(x+12)+.014f*sq(x+12)+dy;
        if(i<4)base-=dy*.31f;
        twig(V{x,base,-37.1f},V{.25f,-1,.19f},rnd(1.83f,4.77f),.128f,2,bark);
    }
}
void underRoots(){
    seed=683;
    V bark=rgb(0x563346);
    // Evoke the red scar of the Origin Wound under the slipway.
    {
        for(float side:{1.f,-1.f}){
            V root=V{side*16.4f,-15,-9};
            twig(root,V{-.32f*side,.93f,-.08f},13.94f,1.208f,3,bark);
            twig(root+X*2.37f*side,V{-.12f*side,.96f,-.15f},16.29f,.981f,3,bark);
        }
    }
}
void ravens(float t){
    // The first handful of birds crosses the valley, then another pair
    // lifts from the keep as its upper windows go dark.
    SurfaceScope feather(Surface::Feather);
    for(int i=0;i<11;i++){
        float u=t-1-i*.357f;
        float beat=u*(6.67f+.24f*i);
        float glide=.69f+.31f*cosf(1.64f*u+i*.512f);
        V center=V{5.2f+2.12f*u-.72f*i,1.2f+.36f*u+.913f*cosf(i*1.65f)+.14f*sinf(beat),-23.f-i*.77f};
        for(float side:{-1.f,1.f}){
            V d=V{.33f,0,.21f}*side;
            V wrist=center+d*.47f+.097f*Y*(1+glide*sinf(beat-.11f));
            V tip=center+d+Y*(.073f+.233f*glide*sinf(beat-.787f))-X*.115f;
            V shade=rgb(0x15192e);
            tri(center,wrist,center-X*.118f,shade);
            tri(center-X*.118f,wrist,wrist-X*.113f,shade);
            tri(wrist,tip,wrist-X*.113f,shade);
        }
    }
}
struct Backdrop {
    vector<Pt> mesh;
    Village town;
    void draw(bool launch){
        if(mesh.empty()){
            model.swap(mesh);
            mountains();valleyFloor(town,launch);tree(launch);
            model.swap(mesh);
        }
        model.insert(model.end(),mesh.begin(),mesh.end());
        town.dusk(filmTime);
    }
};
} // namespace Haven

void world(){
    static Haven::Backdrop regular,side;
    const bool inProfile=T>=44.46f;
    (inProfile?side:regular).draw(inProfile);
    if(!inProfile && filmTime>=18.f)Haven::underRoots();
    if(filmTime<18)Haven::ravens(filmTime);
}

namespace Haven {


// Wind on the same hill where the story began. Feet meet an unbroken
// path. The ivy and alpine flowers give the returning crane parallax.
float hill(float x,float z){
    float lip=-2.21f+.437f*cosf(x*1.59f);
    float wear=S(.39f,1.83f,abs(x)+.42f*abs(z));
    return -.029f+wear*(.21f*sinf(1.49f*x+.42f*z)+.092f*cosf(.8f*z-.7f*x)+.027f*sinf(z*6+x*3))-
           S(lip,lip-.627f,z)*(3.74f+.84f*cosf(x*2.28f))+.18f*S(3.4f,6.22f,x);
}
void meadow(){
    seed=71109;
    constexpr int NX=87,NZ=49;
    SurfaceScope meadow(Surface::Grass);
    V prev[NX],np[NX],cp[NX];
    for(int i=0;i<NZ;i++){
        V row[NX],normal[NX],tint[NX];
        for(int j=0;j<NX;j++){
            float z=i*.13f-3.24f,x=j*.146f-5;
            float y=hill(x,z);
            row[j]={x,y,z};
            normal[j]=unit(V{hill(x-.03f,z)-hill(x+.03f,z),.06f,hill(x,z-.03f)-hill(x,z+.03f)});
            float ground=S(.27f,1.07f,abs(x-.31f*sinf(z*2.7f)));
            tint[j]=mixv(rgb(0x9f6d4a),rgb(0x5c582f),ground)*rnd(.83f,1.17f);
            if(i&&j){
                vtx(prev[j],np[j],cp[j]);vtx(prev[j-1],np[j-1],cp[j-1]);vtx(row[j-1],normal[j-1],tint[j-1]);
                vtx(row[j-1],normal[j-1],tint[j-1]);vtx(row[j],normal[j],tint[j]);vtx(prev[j],np[j],cp[j]);
            }
        }
        memcpy(prev,row,sizeof(row));memcpy(np,normal,sizeof(np));memcpy(cp,tint,sizeof(cp));
    }
    {
        SurfaceScope rocks(Surface::Stone);
        for(int i=0;i<83;i++){
            float x=rnd(-5.1f,6.63f),z=rnd(-2.283f,.34f);
            if(fabsf(x)<.63f)continue;
            float size=rnd(.073f,.41f)*(1-.633f*S(-1.42f,.47f,z));
            V o=V{x,hill(x,z)-.071f,z};
            V span=V{1.23f+rnd(0,.42f),rnd(.76f,1.12f),1}*size;
            V hue=mixv(rgb(0x332e41),rgb(0x746275),rnd());
            ball(o,span,hue,12);
            if(i%3)ball(o+Y*.23f*size,span*V{.92,.826,.89},fern*.73f,12);
        }
    }
    for(int side:{-1,1}){
        for(int i=0;i<13;i++){
            float x=side*rnd(6.34f,11.92f),z=rnd(-5.3f,-1.41f);
            fir(V{x,-2.91f,z},rnd(3.58f,7.11f),false,2);
        }
    }
}
void leaf(V base,V reach,V normal,float width,V tint){
    V side=unit(cross(reach,normal))*width;
    V tip=base+reach;
    V middle=base+reach*.43f;
    V ridge=middle+normal*width*.61f;
    V left=middle+side,right=middle-side;
    tri(base,ridge,left,tint*.85f);tri(base,right,ridge,tint*.71f);
    tri(ridge,tip,left,tint*1.13f);tri(ridge,right,tip,tint*.907f);
}
void wildflowers(float t){
    seed=21667;
    SurfaceScope tag(Surface::Grass);
    constexpr int flowers[]={0xffcb63,0xffedaf,0xe1c5ec,0xaf999e};
    float breeze=.39f+.4f*sinf(.85f*t);
    for(int i=0;i<1051;i++){
        float x=rnd(-3.91f,6.7f),z=rnd(-2.21f,1.61f);
        float height=rnd(.116f,.48f)*S(.26f,1.48f,abs(x-.31f*sinf(z*2.7f)));
        if(height<.013f)continue;
        V o={x,hill(x,z),z};
        float gust=.23f*breeze*sinf(3.2f*t-2.9f*x+.7f*z)+.11f*cosf(4.1f*t+x+z);
        V hue=mixv(fern,ochre,rnd(.12f,.71f))*rnd(.83f,1.36f);
        for(int k=0;k<7;k++){
            V direction=cylinder(2.4f*k+x)*rnd(.11f,.81f);
            V v=(Y*rnd(.51f,1.02f)+direction+X*(gust-.23f))*height;
            V side=X*rnd(.018f,.031f);
            V a=o+direction*height*.247f;
            V b=a+v*.58f+Y*height*.146f;
            V n=unit(Y*.42f+Z+direction);
            V stem=hue*.45f,c=hue*(.82f+.063f*k);
            vtx(a-side,n,stem);vtx(a+side,n,stem);vtx(b+side*.56f,n,c);
            vtx(b+side*.56f,n,c);vtx(b-side*.56f,n,c);vtx(a-side,n,stem);
            vtx(b+side*.56f,n,c);vtx(b-side*.56f,n,c);vtx(a+v,n,c*1.17f);
        }
        if(i%13==0 && height>.113f){
            V bud=o+V{gust-.21f,1.28f,.16f}*height;
            tube({o,mixv(o,bud,.49f)+X*.041f,bud},{.011f,.009f,.007f},forest,5);
            V tint=rgb(flowers[(i/13)%4]);
            for(int k=0;k<6;k++){
                float a=k*tau/6+x;
                V normal=unit(Y+Z*.82f+X*gust);
                V d=X*cosf(a)+cross(X,normal)*sinf(a);
                leaf(bud,(d*.083f+normal*.032f),normal,.026f,tint);
            }
            ball(bud,V{.033,.029,.034},ochre,8);
        }
    }
}
void ivy(V p,float t){
    seed=321;
    SurfaceScope tag(Surface::Leaf);
    for(int i=0;i<17;i++){
        float a=i*2.41f;
        V o=p+V{cosf(a)*.329f,sinf(a)*.09f,sinf(a)*.31f};
        float drop=rnd(.49f,1.52f);
        vector<V> stem;
        for(int j=0;j<=12;j++){
            float u=j/12.f;
            V q=o+V{.11f*sinf(9*u+a)-.11f*u*u*(1+sinf(3*t+a)),
                     -drop*u,.069f*cosf(7*u+a)};
            stem.push_back(q);
            for(int k=0;k<3;k++){
                float b=k*2.1f+.733f*j+a;
                V outward=cylinder(b);
                float scale=rnd(.079f,.241f)*(1-.48f*u);
                V d=scale*(outward+Y*(.47f-u*1.41f+.18f*sinf(3*t+u+a)));
                V color=mixv(forest,ochre,rnd(.091f,.72f))*(1.21f-.52f*u);
                leaf(q,d,unit(Y-outward*.51f),scale*.43f,color);
            }
        }
        tube(stem,{.012f},soil,6);
    }
}
void lantern(float t){
    // The post from the path to the fishing pond. A last light in the
    // ivy, shaded by a hipped roof that sways with its chain.
    V foot={-2.951f,hill(-2.951f,2.121f)-.16f,2.121f};
    const V bar=foot+Y*2.79f;
    V metal=rgb(0x4e4144);
    {
        SurfaceScope post(Surface::Wood);
        tube({foot,foot+Y*.45f,bar,bar+Y*.23f},{.208,.174,.127,.167},soil,12,.077f);
        beam(bar-X*.34f,bar+X*.921f,.104f,.093f,soil*1.33f);
        beam(bar-Y*.72f,bar+X*.68f,.074f,.075f,soil);
        for(int j=0;j<6;j++)ring(bar-Y*(.47f+j*.038f),X,Z,.171f,.019f,metal,24);
    }
    SurfaceScope metalwork(Surface::Gold);
    const V hook=bar+X*.80f;
    V axis=unit(V{.059f*sinf(2.14f*t)-.084f,-1,.041f*cosf(t*1.71f)});
    V across=unit(cross(Z,axis)),front=cross(axis,across);
    for(int j=0;j<4;j++){
        ring(hook+axis*(.075f+.057f*j),j%2?front:across,axis*1.62f,.034f,.011f,metal,16);
    }
    V base=hook+axis*.649f;
    auto level=[&](int j,float radius,float y){
        float a=tau*(j+.5f)/8+.061f*cosf(2.5f*t);
        return base+(cosf(a)*across+sinf(a)*front)*radius-axis*y;
    };
    for(int j=0;j<8;j++){
        V a=level(j,.143f,-.18f),b=level(j,.185f,.17f);
        V c=level(j+1,.185f,.17f),d=level(j+1,.143f,-.18f);
        float f=(.82f+.18f*cosf(j*tau/8))*(1+.03f*cosf(t*14)+.038f*cosf(29*t));
        float glow=1.997f*f*(.87f+.13f*S(18,11,t));
        {
            SurfaceScope glass(Surface::Glass);
            const V low=light(honey*.65f*glow),high=light(V{1,.674f,.286f}*glow);
            V n=unit(b+c-base*2);
            vtx(a,n,low);vtx(b,n,high);vtx(c,n,high);
            vtx(c,n,high);vtx(d,n,low);vtx(a,n,low);
        }
        V p=level(j,.228f,.204f),q=level(j+1,.228f,.204f);
        V apex=base-axis*.389f;
        tri(p,apex,q,tile*.71f);
        tri(a,base+axis*.306f,d,loam);
        line(a,b,.0121f,metal,7);line(p,apex,.008f,trim,7);
        line(a,c,.005f,metal,6);line(d,b,.005f,metal,6);
    }
    for(float y:{.186f,-.18f}){
        ring(base-axis*y,across,front,y>0?.208f:.149f,.021f,trim,32);
        ring(base-axis*(y-.021f),across,front,y>0?.189f:.134f,.014f,metal,32);
    }
    ball(base+axis*.313f,V{.042,.064,.042},trim,12);
    ivy(bar,t);
}
void driftingLeaves(float t){
    SurfaceScope tag(Surface::Leaf);
    seed=734;
    for(int i=0;i<93;i++){
        float phase=rnd(0,6.28f);
        float u=t*rnd(.31f,.67f);
        V a={rnd(-7.f,8.9f),rnd(.12f,9.3f),rnd(-9.f,.47f)};
        V center=a+V{-.58f*u+.34f*cosf(1.75f*u+phase),-.85f*u+.31f*sinf(2*u+phase),.46f*sinf(1.67f*u+phase)};
        V d=polar(phase+3.23f*t)*rnd(.026f,.143f);
        V shade=mixv(wine,ochre,rnd(.27f,.99f));
        leaf(center,d,yaw(Z,phase+3.73f*u),length(d)*.373f,shade);
    }
}
} // namespace Haven

void prologue(){
    const float now=filmTime;
    const bool profile=now>=6.f && now<11.33333f;
    if(profile){
        float u=S(6,11.33333f,now);
        V eye={1.75f,2.17f-.18f*u,-.62f-.2f*u};
        camera(eye,V{.04f,2.f,-.18f},2.02f);
        V focus={.056f,2.02f,-.259f};
        h.planet={dot(h.f,focus-eye),1.6f,0,-1};
        h.sun={.79f,.33f,.77f,0};
    }else{
        float u=sat(now/18.f),q=S(0,1,u);
        V eye={.78f-1.73f*q,2.03f+2.04f*q,3.3f+4.78f*u};
        V target={.96f+.92f*u,1.93f+.74f*q,-.83f};
        camera(eye,target,1.41f-.19f*u);
        V sun=V{1080,226,-1800};
        Q pt=screen(sun,0);
        h.sun={pt.x,pt.y,1.06f-.56f*q,0};
    }
    world();
    Haven::meadow();
    Haven::lantern(now);
    Haven::wildflowers(now);
    knight();
    Haven::driftingLeaves(now);
    motes(T,.42f,270,amber,.0081f);
    h.time.w*=S(12,11.46f,T);
}
