// The last view of the world. The camera retreats from a valley built into
// an old branch of Yggdrasil. Local widths are fractions of the landscape.
#pragma once
namespace Bough {
using Haven::sq;
const V wood=rgb(0x40293c),charcoal=rgb(0x231e31),russet=rgb(0x684051);
const V frost=rgb(0x95acbf),granite=rgb(0x312a49),warm=V{1,.071f,.011f};

// The dead cambium cups the valley. A shared function positions exposed
// roots, fire in the splits, and the mouths of the hanging waterfalls.
float crest(float x){
    return .034f+.029f*x+.017f*sinf(11*x-.14f)+.011f*cosf(18.6f*x+.13f);
}
float girth(float x){
    return (.112f+.057f*S(.57f,-.59f,x)+.007f*cosf(x*19.f))*(1-.887f*S(.24f,.673f,x));
}
V root(float x,float angle,float scale=1.f){
    float r=girth(x);
    float noise=.033f*sinf(15*angle+x*9)+.051f*cosf(9*angle-x*11)
               +.021f*sinf(31*angle+x*8)+.012f*cosf(41*angle-x*3);
    V core=V{x,crest(x)-r-.006f+.217f*S(.381f,.773f,x),-.016f+.026f*sinf(8*x)};
    float bulge=1+.183f*cosf(angle)*sinf(12*x)+.11f*cosf(2*angle-7*x);
    return core+V{0,r*sinf(angle),r*1.47f*bulge*cosf(angle)}*(scale*(1+noise));
}
void cambium(){
    SurfaceScope timber(Surface::Bark);
    constexpr int nx=194,na=86;
    V old[na],on[na],oc[na];
    for(int j=0;j<=nx;j++){
        V p[na],n[na],c[na];
        float x=mixv(-1.08f,.701f,j/float(nx));
        for(int i=0;i<na;i++){
            float a=i*tau/float(na);
            p[i]=root(x,a);
            V along=root(x+.006f,a)-root(x-.006f,a);
            V across=root(x,a+.027f)-root(x,a-.027f);
            n[i]=unit(cross(along,across));
            float lightness=.43f+.135f*cosf(11*a-7*x)+.112f*sinf(43*x+9*a)+.16f*cosf(a*5-2*x);
            c[i]=mixv(charcoal,russet,lightness);
        }
        if(j)for(int i=0;i<na;i++){
            int k=(i+1)%na;
            vtx(old[i],on[i],oc[i]);vtx(p[i],n[i],c[i]);vtx(p[k],n[k],c[k]);
            vtx(p[k],n[k],c[k]);vtx(old[k],on[k],oc[k]);vtx(old[i],on[i],oc[i]);
        }
        memcpy(old,p,sizeof(p));memcpy(on,n,sizeof(n));memcpy(oc,c,sizeof(c));
    }

    seed=6382;
    for(int i=0;i<37;i++){
        float phase=i*tau/37;
        float width=rnd(.012f,.025f);
        float turn=(i%3==2?-.813f:1.15f);
        float x0=rnd(-1.09f,-.812f),x1=rnd(.52f,.717f);
        vector<V> path;vector<float> widths;
        for(int k=0;k<=158;k++){
            float u=k/158.f,x=mixv(x0,x1,u);
            float a=phase+turn*x+.22f*sinf(10*x+i)+.14f*sinf(6*x+i*.83f);
            float pulse=.75f+.229f*cosf(x*16+i)+.097f*sinf(34*x+i*1.3f);
            float radius=width*pulse*S(x1,x1-.44f,x)*S(x0,x0+.23f,x);
            path.push_back(root(x,a,1.01f+.027f*sinf(x*16+i)));
            widths.push_back(radius+.00017f);
        }
        V tint=mixv(wood,russet,rnd(.07f,.93f))*(.76f+.27f*cosf(i*3.2f));
        tube(path,widths,tint,8,.104f);
    }
    // Two paths cross beneath the country, occasionally exposing a
    // copper-red fault. Their large contours survive the final wide cut.
    Haven::knot({{{-1.003f,-.351f,.044f},.107f},{{-.722f,-.363f,.088f},.076f},
                 {{-.572f,-.247f,.174f},.052f},{{-.24f,-.163f,.209f},.019f},
                 {{.097f,-.161f,.164f},.016f},{{.363f,-.138f,.122f},.029f},
                 {{.58f,.059f,.016f},.0031f}},wood,true);
    Haven::knot({{{-.948f,.103f,-.112f},.113f},{{-.668f,-.132f,.091f},.051f},
                 {{-.317f,-.257f,.178f},.042f},{{-.035f,-.212f,.172f},.028f},
                 {{.12f,-.171f,.138f},.031f},{{.433f,-.047f,.124f},.012f},
                 {{.623f,.108f,.058f},.003f}},wood*.82f);
}
void fracture(){
    SurfaceScope embers(Surface::Thread);
    seed=15763;
    for(int j=0;j<23;j++){
        float x0=rnd(-.774f,.312f),length=rnd(.118f,.313f);
        float a0=rnd(-1.41f,.231f),roll=rnd(-.54f,.65f);
        vector<V> fissure;vector<float> widths;
        float intensity=rnd(.85f,1.921f);
        for(int k=0;k<=37;k++){
            float t=k/37.f;
            float x=x0+t*length,a=a0+roll*t+.091f*cosf(t*13+j)+.046f*sinf(t*22+3*j);
            float u=rnd(-.032f,.034f);
            V p=root(x,a+u,1.125f);
            fissure.push_back(p);
            float width=rnd(.00084f,.00247f)*powf(max(0.f,sinf(PI*t)),.64f)+.000081f;
            widths.push_back(width);
            if(k%5==2){
                vector<V> side{p};
                for(int l=0;l<7;l++)side.push_back(root(x+.0056f*l,a+u+.032f*l+rnd(-.047f,.052f),1.117f));
                tube(side,{width*.38f},light(warm*.63f*intensity),4);
            }
        }
        tube(fissure,widths,light(warm*intensity),5);
    }
    for(int j=0;j<18;j++){
        float x=rnd(-.63f,.44f),a=rnd(-1.59f,-.52f);
        V p=root(x,a,.944f);
        float drop=rnd(.136f,.38f);
        const V down{rnd(-.88f,.71f),-.961f,-.12f};
        const float width=rnd(.007f,.024f);
        Haven::twig(p,down,drop,width,2,wood);
    }
}
void trunk(){
    seed=824;
    V bark=wood*.873f;
    // Continue below and above the frame. Three major knots and many
    // smaller branches prevent a straight edge behind the propulsion.
    Haven::knot({{{-1.711f,-3.32f,-.39f},.728f},{{-1.482f,-1.884f,-.34f},.556f},
                 {{-1.19f,-1.26f,-.17f},.448f},{{-1.17f,-.816f,-.153f},.362f},
                 {{-.933f,-.467f,-.116f},.318f},{{-1.017f,-.162f,-.121f},.236f},
                 {{-.866f,.116f,-.163f},.212f},{{-.847f,.451f,-.199f},.142f},
                 {{-.723f,.756f,-.139f},.121f},{{-.775f,1.14f,-.147f},.077f},
                 {{-.611f,1.597f,-.235f},.022f},{{-.48f,1.82f,-.32f},.001f}},bark,true);
    Haven::knot({{{-1.232f,-.95f,-.088f},.272f},{{-.993f,-.592f,.071f},.172f},
                 {{-.724f,-.291f,.037f},.116f},{{-.447f,-.174f,.08f},.081f},
                 {{-.221f,-.083f,.086f},.012f}},bark);
    Haven::knot({{{-.993f,-.14f,-.155f},.135f},{{-1.126f,.12f,-.225f},.127f},
                 {{-1.452f,.35f,-.211f},.083f},{{-1.482f,.611f,-.189f},.061f},
                 {{-1.774f,1.04f,-.391f},.009f}},bark);
    Haven::knot({{{-.867f,.414f,-.222f},.079f},{{-1.057f,.61f,-.189f},.073f},
                 {{-1.116f,.847f,-.192f},.064f},{{-1.418f,1.041f,-.234f},.037f},
                 {{-1.637f,1.25f,-.4f},.007f}},bark);
    Haven::knot({{{-.783f,.64f,-.175f},.069f},{{-.534f,.882f,-.342f},.056f},
                 {{-.359f,.934f,-.384f},.044f},{{-.232f,1.192f,-.436f},.024f},
                 {{.15f,1.364f,-.53f},.003f}},bark);
    using Haven::twig;
    twig(V{-1.152f,-.707f,-.156f},V{-.91f,.38f,.16f},1.02f,.131f,3,bark);
    twig(V{-1.417f,.33f,-.217f},V{-1,.7f,-.2f},.811f,.051f,4,bark);
    twig(V{-.882f,.362f,-.197f},V{-.811f,.32f,-.14f},.512f,.041f,4,bark);
    twig(V{-1.12f,.846f,-.186f},V{.113f,.87f,.108f},.721f,.031f,3,bark);
    twig(V{-.778f,1.137f,-.153f},V{-.574f,.916f,.123f},.72f,.046f,4,bark);
    twig(V{-.53f,.879f,-.341f},V{-.25f,.87f,-.014f},.531f,.036f,4,bark);
    twig(V{-.358f,.935f,-.372f},V{.833f,.319f,-.116f},.383f,.025f,4,bark);
    twig(V{-.72f,-.06f,-.188f},V{.32f,.76f,-.36f},.5f,.061f,3,bark);
    twig(V{-.846f,.378f,-.201f},V{.51f,.731f,-.48f},.487f,.021f,3,bark);
    twig(V{.393f,-.039f,-.029f},V{.792f,.177f,-.22f},.344f,.044f,3,bark);
    twig(root(.515f,.45f,.19f),V{.39f,.878f,.05f},.293f,.027f,3,bark);
    twig(root(.679f,.247f,.11f),V{.73f,.341f,-.147f},.163f,.014f,3,bark);
    twig(root(.543f,.1f,.136f),V{.66f,-.57f,-.154f},.205f,.019f,3,bark);
}


// A valley carved between two glacial ridges. Vertex colors follow the
// strata and snow collects preferentially in the hollows of each ridge.
struct Peak {float x,y,z,run,cliff;};
float peakHeight(float x,float z){
    constexpr Peak peaks[]={
        {-.666f,.079f,-.026f,1.01f,1.11f},{-.579f,.102f,-.097f,1.51f,1.17f},
        {-.488f,.178f,-.049f,1.861f,1.38f},{-.406f,.149f,-.113f,1.57f,1.37f},
        {-.314f,.205f,-.139f,1.568f,1.66f},{-.251f,.172f,-.071f,2.222f,1.704f},
        {-.174f,.112f,-.045f,1.58f,1.29f},{-.13f,.083f,-.103f,1.51f,1.37f},
        {.127f,.089f,-.049f,1.67f,1.341f},{.163f,.126f,-.089f,1.248f,1.62f},
        {.207f,.143f,-.053f,1.832f,1.5f},{.254f,.183f,-.108f,1.79f,1.66f},
        {.294f,.147f,-.097f,1.951f,1.12f},{.377f,.089f,-.041f,1.118f,1.341f}
    };
    float y=.0f;
    float drift=.007f*sinf(33*x+7*z)+.003f*cosf(52*x-33.4f*z);
    float crinkle=.008f*sinf(z*17.6f)+.006f*cosf(x*32.1f-z*23.f);
    for(auto p:peaks){
        float u=(x-p.x+drift)*p.run;
        float v=(z-p.z+crinkle)*p.cliff;
        float wedge=p.y-sqrtf(sq(u)+sq(v));
        if(wedge>y)y=wedge;
    }
    float folds=.838f+.08f*cosf(x*93+z*22)+.088f*sinf(x*127-z*35)
               +.045f*sinf(x*144+z*98)+.056f*sinf(223*x-36*z);
    return y*folds;
}
float meadowHeight(float x,float z){
    float h=crest(x)+.013f+.011f*sinf(x*25+z*33)+.0046f*cosf(41*x-17*z)
             +.0029f*cosf(82*x+73*z)+.0013f*sinf(259*x-113*z)+.0011f*cosf(311*x+183*z);
    float mountain=peakHeight(x,z);
    float valley=S(.086f,.025f,fabsf(x))*S(.149f,.074f,fabsf(z));
    float shelf=.033f*S(.186f,.066f,fabsf(z))+.016f*S(.081f,.026f,fabsf(z));
    return mixv(h+shelf*.313f+mountain,.049f,valley);
}
void ridge(){
    seed=36823;
    SurfaceScope cliff(Surface::Stone);
    constexpr int nx=363,nz=102;
    V previous[nz],nc[nz],cc[nz];
    for(int i=0;i<nx;i++){
        V next[nz],normal[nz],color[nz];
        float t=i/float(nx-1),x=mixv(-.807f,.474f,t);
        for(int j=0;j<nz;j++){
            float u=j/float(nz-1);
            float span=(.193f+.01f*cosf(31*x)+.009f*sinf(39*x))*(1-.477f*S(.17f,.46f,x));
            float z=mixv(-span*1.119f,span,u)-.013f;
            float edge=S(.071f,.0f,u)+S(.697f,.998f,u)+S(.407f,.474f,x);
            float level=meadowHeight(x,z)-.061f*edge;
            V n=unit(V{meadowHeight(x-.0028f,z)-meadowHeight(x+.0028f,z),
                        .0056f,meadowHeight(x,z-.0028f)-meadowHeight(x,z+.0028f)+.089f*S(.69f,.81f,u)});
            float high=level-crest(x);
            float trough=.5f+.22f*cosf(147*x-z*29)+.14f*sinf(87*x+71*z)+.117f*cosf(277*x-z*19);
            float ledge=.5f+.12f*cosf(183*x+z*51)+.23f*sin(15*x)+.092f*sinf(143*x-111*z);
            float frostLine=.111f+.037f*sinf(x*47+1.123f)+.027f*cosf(z*61-x*71)+.016f*trough;
            float ice=S(frostLine-.014f,frostLine+.031f,high)*S(.080f,.57f,n.y);
            float forest=S(.067f,.016f,high)*S(.141f,.064f,abs(z));
            V turf=mixv(rgb(0x213d48),rgb(0x689071),ledge);
            V rock=mixv(granite,rgb(0x6f8099),trough*(.37f+.6f*n.y));
            V face=mixv(mixv(rock,turf,forest),frost*(.69f+.297f*trough),ice);
            V lower=mixv(rgb(0x312338),rgb(0x43465b),trough);
            V col=mixv(face,lower,S(.05f,.49f,edge));
            next[j]={x,level,z};normal[j]=n;color[j]=col;
            if(i&&j){
                vtx(previous[j-1],nc[j-1],cc[j-1]);
                vtx(previous[j],nc[j],cc[j]);vtx(next[j],normal[j],color[j]);
                vtx(next[j],normal[j],color[j]);
                vtx(next[j-1],normal[j-1],color[j-1]);vtx(previous[j-1],nc[j-1],cc[j-1]);
            }
        }
        memcpy(previous,next,sizeof(previous));memcpy(nc,normal,sizeof(normal));memcpy(cc,color,sizeof(color));
    }
    seed=47831;
    for(int j=0;j<638;j++){
        float x=rnd(-.691f,.412f),z=rnd(-.105f,.072f);
        float y=meadowHeight(x,z);
        if(y-crest(x)>.121f||abs(x)<.086f||(z>.046f && x>.33f))continue;
        float height=rnd(.014f,.053f)*(.87f+.171f*cosf(28*x));
        Haven::fir(V{x,y-.0041f,z},height,y>.101f,z<-.031f || height<.028f?0:1);
    }
    // The same watchtowers, central door and bridge survive the pull away.
    Haven::Village town;
    town.miniature=true;
    constexpr float scale=.000237f;
    V seat={-.009f,.0161f,-.029f};
    Haven::castle(seat,scale,town);
    Haven::bridge(seat+V{.038f,.044f,.052f},V{.0389f,.0018f,.0021f},8,.0067f,town);
    Haven::bridge(seat+V{-.35f,.028f,.052f},V{.0389f,.0018f,0},8,.0067f,town);
    for(int i=0;i<132;i++){
        float x=rnd(-.58f,.327f),z=rnd(.031f,.067f);
        if(fabsf(x)<.045f)continue;
        if(fabsf(x-.25f)<.025f || fabsf(x+.23f)<.019f)continue;
        float y=meadowHeight(x,z);
        if(y-crest(x)>.061f)continue;
        float size=rnd(.0034f,.0065f);
        Haven::cottage(V{x,y+.0009f,z},size,i,town);
    }
    for(int i=0;i<261;i++){
        float x=rnd(-.582f,.336f),z=rnd(.023f,.069f);
        float y=meadowHeight(x,z);
        if(y-crest(x)>.058f)continue;
        ball(V{x,y+.004f,z},V{.00161,.00182,.00153},light(V{1,.336f,.064f}*rnd(1.081f,4.13f)),6);
    }
}

// A veil of trickling water falls off the world into the void. Each ribbon
// hugs the lip, then peels away and dissolves into a few drops of blue.
void fall(float x,float spread,float drop){
    SurfaceScope water(Surface::Glass);
    const float now=filmTime-84.f;
    for(int j=0;j<34;j++){
        float phase=rnd(0,tau),delta=rnd(-1,1);
        float base=x+delta*spread;
        float height=drop*(.91f-.32f*fabsf(delta))*rnd(.713f,1.13f);
        float width=rnd(.00074f,.00236f),tint=rnd(.233f,.974f);
        float mouth=.019f+.036f*fabsf(delta);
        float lip=meadowHeight(base,mouth)-.0142f;
        float curl=girth(base)*1.47f+.081f+.046f*cosf(14*x);
        const float speed=rnd(.32f,.56f);
        auto track=[&](float u){
            float k=u*u;
            float sway=phase+1.87f*now;
            float stream=-.058f*k+.029f*k*sinf(8.2f*u+sway)+.121f*delta*k*k;
            float up=lip-k*height+.0073f*S(.0f,.126f,u);
            return V{base+stream,up,mouth+curl*(1-expf(-u*8.1f))+.039f*u+.022f*cosf(phase+u*4)*k};
        };
        // Near the bank the river is still a sheet. It tears into finer
        // arcs over the edge and loses its coherent shape before the roots.
        const float split=rnd(.372f,.799f);
        V prev=track(0),edge=X*width;
        V last=V{.172f,.263f,.364f}*tint;
        for(int k=1;k<=28;k++){
            float u=(k/28.f)*split;
            V p=track(u),offset=X*width*(1-.979f*S(.19f,split,u));
            float ripple=.73f+.26f*sinf(36*(u-now*speed)+phase);
            float foam=expf(-sq((u-.119f)*18.f));
            V pale=mixv(V{.109f,.147f,.251f},V{.357f,.591f,.922f},tint*ripple);
            V next=pale*(.87f+.51f*foam);
            vtx(prev-edge,Z,light(last));vtx(prev+edge,Z,light(last));vtx(p+offset,Z,light(next));
            vtx(p+offset,Z,light(next));vtx(p-offset,Z,light(next));vtx(prev-edge,Z,light(last));
            prev=p;edge=offset;last=next;
        }
        // Wrap at the dry edge of the trajectory. Each droplet fades
        // in area, leaving the galaxy visible through the far spray.
        for(int i=0;i<19;i++){
            float u=fmodf(phase+.031f*i*i+now*speed,1.f);
            float age=.27f+.73f*u;
            float fade=S(.0f,.12f,u)*S(1.f,.614f,u);
            float scatter=age*age*age;
            V drift=V{.027f*sinf(phase+3.4f*i),.024f*cosf(phase+i),.038f*sinf(7*i)}*scatter;
            V a=track(age)+drift;
            V dir=unit(track(age+.009f)-track(age));
            float w=width*rnd(.31f,.88f)*fade;
            float length=w*(2.17f+2.06f*sinf(i*1.78f+phase))*(1-.67f*scatter);
            V side=X*w;
            V ink=light(V{.486f,.747f,1.173f}*tint*(.8f+.41f*cosf(phase+age*18)+.47f*fade));
            if(w>.000082f)quad(a+side,a+dir*length,a-side,a-dir*length,ink);
        }
    }
}
// Far villages and the city's ferry road catch the last gold from home.
void lanterns(){
    seed=98211;
    SurfaceScope glass(Surface::Glass);
    for(int row=0;row<3;row++){
        for(int j=0;j<81;j++){
            float x=-.568f+.0113f*j;
            float z=.05f+.016f*cosf(27*x)+.01f*row+.005f*sinf(88*x+row);
            if(fabsf(x+.23f)<.021f || fabsf(x-.269f)<.026f)continue;
            float y=meadowHeight(x,z);
            if(y-crest(x)>.078f)continue;
            float intensity=rnd(1.07f,3.97f);
            float size=rnd(.0012f,.0021f);
            V p={x,y+.007f+.005f*sinf(j*6.78f),z+.004f};
            V gold=light(V{1,.253f,.031f}*intensity);
            quad(p-X*size,p-Y*size*1.23f,p+X*size,p+Y*size*1.23f,gold);
        }
    }
}
// Clusters of roots and shale weather the join between the grassy
// mountainside and exposed wood. No detached islands below the bough.
void banks(){
    seed=4531;
    SurfaceScope earth(Surface::Stone);
    for(int i=0;i<331;i++){
        float x=rnd(-.682f,.389f),z=rnd(.072f,.173f)*(1-.42f*S(.17f,.416f,x));
        float rise=S(.067f,.207f,z);
        float height=meadowHeight(x,z)-.036f*rise;
        float size=rnd(.008f,.047f)*(.83f+.213f*cosf(49*x));
        V p={x,height-.86f*size-.018f*rise,z-.018f};
        V c=mixv(rgb(0x353550),rgb(0x254244),rnd());
        V s=V{1.12f+.41f*sinf(71*i),.61f+.242f*cosf(43*i),1.17f+.29f*cosf(97*i)}*size;
        ball(p,s,c,8);
        if(i%2==0)ball(p+Y*.276f*size,s*V{.84,.747,.923},rgb(0x37604b)*(.92f+.24f*cosf(17*i)),8);
    }
}
bool equal(const Transform &a,const Transform &b){
    return length(a.o-b.o)<1e-6f && length(a.x-b.x)<1e-6f &&
           length(a.y-b.y)<1e-6f && length(a.z-b.z)<1e-6f;
}
void home(){
    // The trunk, skyline and keep stay still across all 223 profile frames.
    // A fresh transform at the cut to the wide view invalidates this cache.
    static vector<Pt> mesh;
    static Transform frame;
    if(mesh.empty()||!equal(tr,frame)){
        vector<Pt> previous;
        previous.swap(model);
        frame=tr;
        seed=831;
        cambium();trunk();fracture();ridge();banks();lanterns();
        mesh.swap(model);
        model.swap(previous);
    }
    model.insert(model.end(),mesh.begin(),mesh.end());
    seed=527;
    fall(-.238f,.016f,.46f);fall(.269f,.019f,.483f);
    fall(-.473f,.024f,.397f);fall(.296f,.0048f,.323f);
}
} // namespace Bough

// Home remains fixed. Only camera travel along the ship's thrust vector
// translates this projection. The wide from astern is a separate view.
constexpr V homeOrigin={47.2f,-7.1f,-103.8f};
constexpr float homeSize=54.8f,homeTilt=.092f;
void homeInProfile(){
    Transform save=tr;
    const float c=cosf(homeTilt),s=sinf(homeTilt),rise=.133f;
    tr={homeOrigin,rot(X,rise)*homeSize,rot(Y*c+Z*s,rise)*homeSize,rot(Z*c-Y*s,rise)*homeSize};
    const Q p=screen(homeOrigin,1);
    h.planet={p.x,p.y,homeSize*p.w,homeTilt};
    Bough::home();
    tr=save;
}

void canopy(float /*time*/,float x,float y,float span,float tilt){
    Transform save=tr;
    float d=(h.eye.z+90.f)*1.26f,scale=d/h.time.y;
    V base=h.eye+h.f*d+(h.r*x+h.u*y)*scale;
    V r=h.r,u=h.u*cosf(tilt)-h.f*sinf(tilt),z=-h.f*cosf(tilt)-h.u*sinf(tilt);
    tr={base,r*(span*scale),u*(span*scale),z*(span*scale)};
    h.planet={x,y,span,tilt};
    Bough::home();
    tr=save;
}
