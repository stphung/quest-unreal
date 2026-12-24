// Departure uses the Meadow Rowan rig and the game's actual Asprika fitting.
// In bind space one unit is one centimetre, with +X to Rowan's right,
// +Y up and -Z forward. Convert to deck units only when submitting vertices.
namespace Rowan {
constexpr float cm = .00931f;
enum Part {
    Tunic, SleeveR, SleeveL, Face, Neck, RearLeg, LeadLeg, Legs, Chest,
    Arm, Shoulder, Vambrace, RightGlove, LeftGlove, Weapon, Cape, OffHand,
    Headgear, RearBoot, LeadBoot, RearShin, LeadShin, Count,
    GuardShoulder, RearThigh, LeadThigh, JointCount
};
constexpr const char *partNames[] = {
    "Tunic", "SleeveR", "SleeveL", "Face", "Neck", "RearLeg", "LeadLeg",
    "Legs", "Chest", "Arm", "Shoulder", "Vambrace", "RightGlove", "LeftGlove",
    "Weapon", "Cape", "OffHand", "Headgear", "RearBoot", "LeadBoot",
    "RearShin", "LeadShin"
};
constexpr Surface material[] = {
    Surface::Cloth, Surface::Steel, Surface::Gold, Surface::Leather, Surface::Skin,
    Surface::Eye, Surface::Hair, Surface::Glass, Surface::Glass
};
struct Bind {
    float x,y,z, nx,ny,nz, r,g,b, u,v,w, mat;
    V point() const { return {x,y,z}; }
    V normal() const { return {nx,ny,nz}; }
    V tint() const { V dye={r,g,b}; return mat == 8 ? light(dye*1.42f) : dye; }
};
static_assert(sizeof(Bind)==52 && sizeof(unsigned)==4);
struct PartMesh { vector<Bind> vertex; vector<unsigned> index; };
struct Library {
    PartMesh mesh[3][Count];
    Library() {
        auto failed=[](){
            fprintf(stderr, "Rebuild cache/Rowan.bin with rowan.py and the matching -QuestDepartureParts export.\n");
            exit(5);
        };
        FILE *fp=fopen("cache/Rowan.bin","rb");
        auto read=[&](void *p,size_t n){if(!fp||fread(p,1,n,fp)!=n) failed();};
        char magic[4]; unsigned count;
        read(magic,4); read(&count,4);
        if(memcmp(magic,"RW07",4)||count!=Count) failed();
        for(auto &lod:mesh) for(unsigned i=0;i<Count;i++) {
            auto &p=lod[i];
            char name[16]; unsigned n,m;
            read(name,16); read(&n,4); read(&m,4);
            if(strncmp(name,partNames[i],16)||!n||!m||n>300000||m>1800000||m%3) failed();
            p.vertex.resize(n); p.index.resize(m);
            read(p.vertex.data(),sizeof(Bind)*n);
            read(p.index.data(),4*m);
            for(const Bind &v:p.vertex) if(!(v.mat>=0 && v.mat<9)) failed();
            for(auto k:p.index) if(k>=n) failed();
        }
        if(fgetc(fp)!=EOF||mesh[0][Shoulder].vertex.size()<49*21||
            mesh[0][Chest].vertex.size()<11176+65*35) failed();
        fclose(fp);
    }
};

V pitch(V v,float a) {
    return {v.x,v.y*cosf(a)-v.z*sinf(a),v.y*sinf(a)+v.z*cosf(a)};
}
Transform pose(float turn,float lift,float bank=0) {
    auto spin=[&](V p){return yaw(pitch(rot(p,bank),lift),turn);};
    return {O,spin(X),spin(Y),spin(Z)};
}
Transform pin(Transform frame,V pivot,V dest) {
    frame.o=dest-frame.vec(pivot);
    return frame;
}
Transform aim(Transform initial,V bindDirection,V direction) {
    V a=unit(initial.vec(bindDirection)),b=unit(direction),axis=cross(a,b);
    auto turn=[&](V v){
        return v+cross(axis,v)+cross(axis,cross(axis,v))/max(.00001f,1.f+dot(a,b));
    };
    return {O,turn(initial.x),turn(initial.y),turn(initial.z)};
}
V elbow(V root,V hand,float l,float r,V pole) {
    float d=length(hand-root),along=(l*l-r*r+d*d)*.5f/d;
    V n=(hand-root)/d;
    return root+along*n+unit(pole-dot(n,pole)*n)*sqrtf(max(.01f,l*l-along*along));
}
struct Pose {
    Transform joint[JointCount];
    float t, blink, gaze, sight, brow, jaw, turn, tension, wind, clench, guard;
    V grip, handContact, eyes, sightline;
    bool sword;
};
Pose act(float t) {
    Pose body{};
    auto &joint=body.joint;
    body.t=t;
    body.sword=t<46;
    float breath=sinf(t*2.22f-.48f),idle=sinf(t*1.17f-1.3f);
    auto pulse=[&](float a,float b,float c,float d){return S(a,b,t)*S(d,c,t);};
    const float finalLook=pulse(6.45f,9.8f,15.1f,17.9f);
    const float signal=pulse(50.18f,53.16f,54.75f,55.86f);
    const float turn=pulse(55.14f,56.39f,57.13f,58.48f);
    const float reach=pulse(57.62f,58.84f,59.14f,60.04f);
    const float pull=pulse(59.21f,59.98f,60.08f,60.55f);
    const float study=pulse(57.42f,58.47f,60.03f,61.34f);
    const float brace=pulse(69.92f,70.69f,70.97f,72.07f);
    const float resolve=S(70.98f,71.98f,t);
    const float thrust=S(77.91f,78.31f,t)*(.38f+.62f*S(80.f,78.32f,t));
    const float listen=body.sword?S(2.44f,5.59f,t):0;
    body.turn=turn;
    body.wind=.48f+.22f*sinf(t*2.3f)+.1f*cosf(t*5.6f)+.32f*turn+.32f*reach+
              .25f*S(66,71,t)+.9f*S(77.56f,78.43f,t);
    body.tension=brace+thrust;
    const float relaxed=(.46f+.044f*idle+.062f*signal-.08f*turn)*S(58.27f,57.88f,t);
    body.clench=body.sword?1:relaxed+S(58.55f,58.98f,t);
    body.guard=.62f+.08f*idle-.17f*finalLook-.16f*signal-.14f*turn+.29f*pull+.36f*brace;
    body.jaw=.33f+.31f*breath+.21f*brace+.15f*pull;
    body.brow=.062f*idle-.19f*listen+.57f*finalLook+.31f*signal+.52f*turn-.24f*study
             -.32f*brace+.37f*pulse(70.91f,71.22f,71.38f,71.75f)-.23f*resolve;
    for(float a:{2.06f,6.84f,13.02f,50.33f,55.51f,57.49f,70.75f,78.02f})
        body.blink=max(body.blink,pulse(a,a+.057f,a+.101f,a+.219f));
    // A glance leads the neck. The eyelid settles before the launch resolve.
    body.gaze=.10f*idle+.76f*pulse(55,55.12f,55.69f,56.26f)
            -.53f*pulse(57.11f,57.26f,57.57f,57.94f)
            +.48f*pulse(7.06f,7.17f,7.59f,8.12f)
            -.28f*pulse(9.37f,9.48f,10.31f,10.66f)
            +.55f*pulse(56.10f,56.33f,56.93f,57.29f)
            -.29f*pulse(71.03f,71.16f,71.47f,71.85f);
    body.sight=.091f*breath+.42f*pulse(7.04f,7.18f,8.04f,9.46f)
              +.47f*pulse(70.85f,71.05f,71.67f,72.43f)-.36f*study
              +.27f*pulse(55.64f,55.79f,56.28f,56.81f);

    const float yawHip=-.082f*turn+.05f*reach-.073f*pull;
    const float sitBack=S(59.22f,59.95f,t);
    const V hips={2.11f*reach-1.53f*turn-2.21f*S(58.97f,59.36f,t),115.2f-1.92f*reach-1.3f*pull-2.17f*brace-5.37f*thrust,
                  1.46f*turn-3.64f*reach+2.07f*pull+2.62f*thrust+3.6f*sitBack};
    const V pelvis=V{0,116,0};
    joint[Legs]=pin(pose(yawHip,0),pelvis,hips);
    for(int right:{0,1}) {
        const float side=right?1.f:-1.f;
        V root={side*13,116,0},knee={side*17,62,right?14.f:-36.f};
        V foot={side*21,13,right?34.f:-28.f};
        V plant=foot+X*side*3.3f+Z*(right?-4.61f:5.5f);
        V base=joint[Legs].at(root);
        V bend=elbow(base,plant,length(root-knee),length(knee-foot),V{.54f*side,0,-1});
        joint[right?RearThigh:LeadThigh]=pin(aim({},knee-root,bend-base),root,base);
        joint[right?RearShin:LeadShin]=pin(aim({},foot-knee,plant-bend),knee,bend);
        joint[right?RearBoot:LeadBoot]=pin(pose(-.12f*side,0),foot,plant);
    }
    const float spineYaw=-.033f-.46f*turn+.158f*reach-.19f*pull+.013f*idle;
    const float spinePitch=.010f*breath-.026f*listen+.036f*finalLook-.237f*reach+.048f*pull
                           -.055f*study-.101f*brace+.061f*resolve-.123f*thrust;
    const float bank=.059f*turn-.051f*reach+.039f*pull-.042f*thrust;
    V rise=Y*(.92f*breath+.41f*idle-.74f*brace);
    Transform chest=pin(pose(spineYaw,spinePitch,bank),pelvis,hips+rise);
    joint[Chest]=joint[Tunic]=chest;
    joint[Cape]=pin(pose(.66f*spineYaw,.39f*spinePitch,.61f*bank),O,chest.at(V{0,197,5}));

    float headYaw=-.044f-.128f*listen-.127f*finalLook+.024f*idle-1.75f*turn-.29f*study+.11f*resolve;
    float headPitch=.023f+.014f*breath-.175f*listen+.322f*finalLook+.127f*signal+
                    .017f*turn-.291f*study-.239f*brace+.127f*resolve-.042f*thrust;
    float tilt=-.031f-.076f*turn+.07f*study+.031f*resolve;
    V nape={0,181,-7},pivot={0,201,-11};
    Transform neck=pin(pose(mixv(spineYaw,headYaw,.45f),mixv(spinePitch,headPitch,.45f),tilt*.40f),
                       nape,chest.at(nape));
    Transform face=pin(pose(headYaw,headPitch,tilt),pivot,neck.at(pivot));
    joint[Headgear]=joint[Face]=face;
    joint[Neck]=neck;
    body.eyes=face.at(V{0,217,-28})*cm;
    body.sightline=-face.z;

    // The throw is constrained to the filmed spindle. Uncurl on approach,
    // seat the palm, then let the loaded shoulder roll back with the catch.
    float grasping=body.sword?0:grasp();
    const V handle=leverTop()/cm;
    body.grip=handle*cm;
    for(int right:{0,1}) {
        float side=right?1.f:-1.f;
        V socket=right?V{29,178,3}:V{-25,175,-10};
        V fore=right?V{29,132,3}:V{-22,131,-37};
        V palm=right?V{29,132,-45}:V{-14,165,-58};
        V anchor=chest.at(socket)+chest.x*side*4.55f;
        if(right) anchor+=chest.vec(V{1.4f*reach-1.2f*pull,2.64f*pull-1.35f*brace,5.3f*pull-3.f*reach});
        V target=chest.at(V{side*44.f,105.f+1.63f*breath,-19.f+2.f*idle});
        Transform wrist;
        if(right) {
            if(body.sword) {
                target=chest.at(V{45.f,116.f-2.6f*listen+breath,-10.f-4.f*finalLook});
                V edge=unit(V{.77f,-.61f-.036f*listen,-.36f-.123f*finalLook});
                V normal=unit(cross(edge,V{-.42f,.61f,.53f}));
                wrist={target,normal,edge,cross(normal,edge)};
                joint[Weapon]=wrist;
            } else {
                V idleHand=chest.at(V{44.5f,113.6f+breath,-15.21f});
                float reachArc=sinf(grasping*PI);
                target=mixv(idleHand,handle,grasping)+V{10,31.4f,4.2f}*reachArc;
                target.y+=7.3f*pulse(58.41f,58.61f,58.63f,58.79f);
                body.handContact=target*cm;
            }
        } else {
            target=chest.at(V{-43.f-5.f*reach,110.f+6.f*pull+3.f*brace,-23.f+8.f*reach});
            wrist=pin(pose(.09f,-.72f,-.19f),O,target);
        }
        float ul=length(fore-socket),ll=length(palm-fore);
        V axis=unit(target-anchor);
        float extra=max(0.f,length(target-anchor)-ul-ll+2.04f);
        anchor+=axis*extra;
        V bend=elbow(anchor,target,ul,ll,V{side*.89f,-.82f,.72f});
        if(right&&!body.sword) {
            // Roll from the elbow while reaching. Lock the grip axis to the
            // spindle before the thumb closes, leaving the wrist free to pitch.
            V toElbow=unit(bend-target);
            float flex=atan2f(-toElbow.y,toElbow.z)-.054f-.087f*pull;
            float roll=atan2f(toElbow.x,toElbow.z)*.73f*(1.f-S(.57f,.93f,grasping));
            wrist=pin(pose(roll,flex,mixv(.24f,PI*.5f,grasping)),O,target);
        }
        if(!right) wrist=pin(aim(wrist,Z,bend-target),O,target);
        Transform upper=aim(chest,fore-socket,bend-anchor);
        Transform lower=aim(chest,palm-fore,target-bend);
        joint[right?SleeveR:SleeveL]=pin(upper,socket,anchor);
        joint[right?Vambrace:OffHand]=pin(lower,O,bend);
        joint[right?RightGlove:LeftGlove]=wrist;
        if(right) joint[Arm]=pin(upper,O,anchor);

        Transform plate=aim(chest,fore-socket,unit(bend-anchor)*.19f+unit(chest.vec(fore-socket))*.81f);
        plate.o=anchor+chest.vec(V{side*1.57f,-4.7f,3.f});
        if(!right) plate.x=-plate.x;
        joint[right?Shoulder:GuardShoulder]=plate;
    }
    return body;
}

// Move the distal joint first. Each neighbouring ring blends into the
// rotation, preserving the original bore when the fingers close.
void digit(const Bind &v,V &p,V &n,float clench) {
    if(!v.u||clench>=1) return;
    float delay=.051f*(v.u-1);
    float open=1.f-S(delay,.76f+delay,clench);
    auto hinge=[&](float fraction,V root,float bend){
        float angle=open*bend*S(fraction-.092f,fraction+.08f,v.v);
        p=yaw(p-root,angle)+root;
        n=yaw(n,angle);
    };
    if(v.u<5) {
        open*=1-.026f*(v.u-1);
        hinge(.71f,V{-4.9f,0,-6.4f},-.81f);
        hinge(.53f,V{0,0,-8.2f},-.76f);
        hinge(.31f,V{6.4f,0,-3.2f},-1.06f);
        float fan=.046f*open*(2.5f-v.u)*S(.14f,.77f,v.v);
        p=pitch(p,fan);
        n=pitch(n,fan);
    } else {
        // Opposition moves the thumb sideways and back to open the
        // web of the hand. A simple bend here would cut through the bar.
        hinge(.54f,V{-8.7f,0,-2.1f},-.07f);
        hinge(.061f,V{-3.2f,0,7.05f},1.46f);
        V base={-3.2f,2.f,7.05f};
        float oppose=-.73f*open*S(.03f,.48f,v.v);
        p=rot(p-base,oppose)+base;
        n=rot(n,oppose);
    }
}

// A broader grip than the sword hilt. Cushion the digits against the
// leather-wrapped bar without changing the knuckle decoration or bind data.
void fitBar(const Bind &v,V &p,float clench) {
    p*=V{1.087f,1.16f,1.10f};
    if(v.w>0) {
        p.z=max(p.z,8.18f+.236f*p.z-.055f*p.x*p.x);
        return;
    }
    if(!v.u) {
        p.x=max(p.x,6.92f+.16f*(p.x-4.f)-.043f*p.z*p.z);
        return;
    }
    if(v.u==5) {
        float behind=8.13f+.27f*p.z-.055f*p.x*p.x;
        p.z=mixv(p.z,max(p.z,behind),S(.12f,.46f,1-clench));
    }
    if(clench<.19f) return;
    V radial={p.x,0,p.z};
    float r=length(radial);
    if(r<.01f||r>7.45f) return;
    float padded=6.47f+.98f*S(4.1f,7.45f,r);
    p+=radial*(max(padded-r,0.f)*S(.19f,.68f,clench)/r);
}

// The field camera sees the narrow edge of the cape. Fan out its panels
// for the shot from behind, still using the exported Asprika embroidery.
V fold(const Pose &body,float u,float v) {
    float f=v*v,t=body.t,wind=body.wind;
    float drape=S(0,.19f,v);
    float flutter=sinf(7.32f*v-3.77f*t+.98f*u)+.31f*sinf(18.8f*v-7.27f*t-3.11f*u);
    float w=21.3f+9.2f*drape+18.4f*v;
    float lift=15.7f*wind+7.1f*flutter;
    float x=u*w-34.f*powf(max(0.f,v),1.6f)+v*(7.44f*flutter+5.9f*wind);
    float y=-1.f-v*141.6f+f*(lift+2.36f*sinf(u*10)+5.91f*u*u+5.4f*cosf(7*u));
    float z=4.3f+21.7f*drape-6.1f*u*u+v*(30.f*wind+16.4f+10.4f*flutter);
    float s=13.62f*u+1.61f*v+.77f*sinf(6*v-3.13f*t)*v;
    z+=(2.2f+v*4.6f)*sinf(s)+1.4f*sinf(1.8f*s)+3.1f*v*sinf(5.83f*u+3*v+3.7f*t);
    return {x,y,z};
}
V seam(const Pose &body,float u,float v) {
    V p=fold(body,u,v),side=fold(body,u+.001f,v)-p,down=fold(body,u,v+.001f)-p;
    return p+unit(cross(down,side))*.73f;
}
// Both silk tails emerge from the left knot. The longer crimson strip
// lifts first. The lining lags and twists into view beneath it.
V silkTail(const Pose &body,float u,float v,float w) {
    float under=w-1.f,t=body.t,wind=body.wind;
    float phase=6.74f*v-3.98f*t-.88f*under;
    float twist=.41f+1.15f*sinf(.64f*phase-1.f)*v;
    float offset=(.5f-u)*10.5f*(1-.98f*S(.78f,1.f,v));
    float along=v*(1-.22f*under);
    float side=-16.f-along*(29.f+34.f*along+8.4f*wind+5.9f*sinf(.84f*phase));
    float lift=along*(8.73f*wind-2.2f-26.f*under+9.82f*sinf(phase)+3.2f*sinf(2.1f*phase));
    float arc=4.9f+along*(110.f-17.5f*along+3.6f*cosf(phase));
    return {side+offset*sinf(twist),-3.1f-under*2.98f+lift+offset*cosf(twist),
            arc+offset*sinf(twist)*.56f};
}
void crest(const Pose &body) {
    auto previous=tr;
    auto cape=body.joint[Cape];
    tr={previous.at(cape.o*cm),previous.vec(cape.x),previous.vec(cape.y),previous.vec(cape.z)};
    SurfaceScope tag(Surface::Gold);
    auto stitch=[&](float a,float b,float c,float d,float width,V tint){
        vector<V> p;
        vector<float> widths;
        int count=max(12,int(fabsf(c-a)*39+fabsf(d-b)*80));
        for(int i=0;i<=count;i++){
            float f=i/float(count);
            p.push_back(seam(body,mixv(a,c,f),mixv(b,d,f))*cm);
            widths.push_back(width*cm*(.75f+.44f*sinf(f*PI)));
        }
        tube(p,widths,tint,6);
    };
    V piping=rgb(0xf1b95b),silk=rgb(0xffde97);
    stitch(0,.164f,0,.586f,.94f,piping);
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<3;i++) {
            float a=.29f+i*.083f,b=.263f*side;
            stitch(0,a,b,a-.045f,1.f,piping);
            stitch(b,a-.045f,b*1.19f,a-.115f,.67f,silk);
            stitch(b,a-.045f,b*1.89f,a-.060f,.68f,piping);
            stitch(b*1.89f,a-.060f,b*2.19f,a-.091f,.48f,silk);
        }
        stitch(0,.51f,.29f*side,.584f,.76f,piping);
        stitch(0,.55f,.13f*side,.635f,.63f,piping);
        stitch(.29f*side,.584f,.51f*side,.575f,.51f,silk);
        stitch(.13f*side,.635f,.34f*side,.659f,.42f,silk);
        stitch(0,.13f,.103f*side,.180f,.67f,silk);
        stitch(0,.23f,.103f*side,.180f,.67f,silk);
        stitch(.82f*side,.11f,.88f*side,.77f,.53f,piping);
    }
    V stone=seam(body,0,.18f)*cm;
    ball(stone,V{.022f,.035f,.012f},light(V{.19f,1.26f,1.57f}),12);
    tr=previous;
}
struct Sample { V p,n; };
Sample skin(const Bind &v,const Pose &pose,Part part) {
    V p=v.point(),n=v.normal();
    auto &joint=pose.joint;
    const Transform &move=joint[part];
    float t=pose.t;
    auto blend=[&](Part a,Part b,float f)->Sample {
        return {mixv(joint[a].at(p),joint[b].at(p),f)*cm,mixv(joint[a].vec(n),joint[b].vec(n),f)};
    };
    switch(part) {
    case Face: {
        // Move the brow ridge and skin together. Blend fully away by the
        // wet line and edge of the temple so the upper lid remains seated.
        float x=fabsf(p.x);
        float brow=S(217.62f,218.81f,p.y)*S(223.91f,220.34f,p.y)
                    *S(12.28f,7.81f,x)*S(-17.f,-22.f,p.z);
        float lift=brow*pose.brow*(p.x>0?1.f:.74f);
        p+=V{p.x>0?.21f:-.21f,1.f,-.09f}*lift;
        p+=V{0,-1.74f,-.16f}*(pose.blink*v.u);
        p+=V{pose.gaze,pose.sight,0}*((1-pose.blink)*v.v);
        p+=V{0,-.51f,.17f}*(v.w*pose.jaw);
        break;
    }
    case Neck:
        return p.y<193 ? blend(Chest,Neck,S(181,193,p.y)) : blend(Neck,Face,S(193,203,p.y));
    case Headgear:
        if(v.mat==6) {
            // Seat each lock inside its ferrule and let the tip lag behind
            // a turn. A coherent travelling wave keeps adjacent locks alike.
            float u=v.u,q=v.v,delay=t-.16f*u;
            V root=V{0,247.84f,-10}+(p-V{0,249.97f,-10})*V{.62f,.36f,.51f};
            p=mixv(root,p,S(0,.124f,u));
            float trail=S(55.14f,56.39f,delay)*S(58.48f,57.13f,delay);
            float angle=(pose.turn-trail)*1.61f;
            p=yaw(p+Z*10,angle)-Z*10;
            n=yaw(n,angle);
            float wave=4.96f*t-7.48f*u+.18f*q;
            float gust=pose.wind;
            V shift={6.7f*sinf(wave)+6.94f*gust+1.21f*q,
                     7.98f*sinf(wave+q*.21f)+9.3f*gust+1.98f*cosf(2.15f*wave),
                     -2.4f*gust+2.1f*cosf(wave*.8f)};
            p+=shift*(u*u*(1.68f-.68f*u));
        }
        break;
    case RearBoot: case LeadBoot:
        // Compress the leather tread slightly under the standing load.
        p.y*=S(.48f,1.18f,p.y);
        break;
    case Vambrace:
        // The field forearm extends to the center of a closed fist. End
        // its inner sleeve inside the cuff instead, behind the lever.
        if(p.z< -43.f) p.z=-37.62f;
        else p.z+=2.11f*S(-20.f,-40.f,p.z);
        break;
    case LeftGlove:
        p.x=-p.x;n.x=-n.x;
        digit(v,p,n,pose.guard);
        p.x=-p.x;n.x=-n.x;
        break;
    case RightGlove:
        digit(v,p,n,pose.clench);
        if(!pose.sword) fitBar(v,p,pose.clench);
        break;
    case RearLeg: case LeadLeg: {
        bool right=part==RearLeg;
        Part thigh=right?RearThigh:LeadThigh, shin=right?RearShin:LeadShin;
        if(p.y>=90) return blend(thigh,Legs,S(101.f,127.f,p.y));
        if(p.y<26) return blend(right?RearBoot:LeadBoot,shin,S(12.f,24.f,p.y));
        return blend(shin,thigh,S(50.f,76.f,p.y));
    }
    case Tunic:
        return blend(Legs,Chest,S(125.f,154.f,p.y));
    case Cape: {
        float u=v.u,a=v.v;
        if(!v.w) {
            p=fold(pose,u,a);
            n=unit(cross(fold(pose,u,a+.001f)-p,fold(pose,u+.001f,a)-p));
        } else {
            p=silkTail(pose,u,a,v.w);
            n=unit(cross(silkTail(pose,u,a+.001f,v.w)-p,silkTail(pose,u+.001f,a,v.w)-p));
        }
        break;
    }
    default: break;
    }
    return {move.at(p)*cm,move.vec(n)};
}

// The field camera never sees the back of a couter or the neck guard.
// Close their exposed returns in the same blued steel as the Asprika set.
void fittings(const Pose &body,const PartMesh &dome,const PartMesh &chest) {
    const Transform base=tr;
    const V midnight=rgb(0x263655),cold=rgb(0x687e9c),gilt=rgb(0xd59547),fine=rgb(0xe5bf80);
    auto frame=[&](Transform a){
        tr={base.at(a.o*cm),base.vec(a.x),base.vec(a.y),base.vec(a.z)};
    };
    auto trim=[&](auto path,float width,V color,int count,float end=1.f) {
        vector<V> p;
        vector<float> widths;
        for(int k=0;k<=count;k++){
            float f=k/float(count);
            p.push_back(path(f)*cm);
            widths.push_back(width*cm*mixv(end,1.f,sinf(f*PI)));
        }
        tube(p,widths,color,6);
    };
    auto rivet=[&](V p,float w,V tint){
        ball(p*cm,V{w,w,w}*cm,tint,10);
    };
    auto shell=[&](auto panel,int across,int deep,V color){
        SurfaceScope tag(Surface::Steel);
        for(int i=0;i<across;i++) for(int j=0;j<deep;j++){
            for(int k:{0,1,3,3,2,0}){
                float u=(i+(k&1))/float(across),v=(j+k/2)/float(deep);
                V p=panel(u,v);
                float q=max(v,.01f);
                V n=unit(cross(panel(u+.0003f,q)-panel(u,q),panel(u,v+.0003f)-p));
                vtx(p*cm,n,color);
            }
        }
    };
    SurfaceScope tag(Surface::Gold);
    // A rolled edge on the lower of the three original 65 × 35 wraps.
    // Interpolate the embroidered thread on the cloth, including its folds.
    frame(body.joint[Chest]);
    auto collar=[&](float u,int row){
        u-=64.f*floorf(u/64.f);
        int i=int(u);
        auto point=[&](int j){
            const Bind &d=chest.vertex[11176+65*row+j];
            return d.point()+d.normal()*.24f;
        };
        return mixv(point(i),point(i+1),u-i);
    };
    trim([&](float f){return collar(f*64,11);},.29f,rgb(0xbf7346),104);
    for(int i=-12;i<12;i++){
        auto twill=[&](float f){return collar(i+f*.61f,13);};
        trim(twill,.134f,rgb(0xf1bb73),4,.67f);
    }
    frame(body.joint[Headgear]);
    // Articulated nape lames with their returns tucked below the rim.
    for(int k=0;k<2;k++) {
        auto lame=[&](float u,float v){
            float a=(2*u-1)*.88f;
            float r=18.23f+.79f*v+.32f*k;
            return V{r*sinf(a),222.f-7.f*k-7.42f*v-(.77f+v*2.33f)*cosf(2.f*a),r*cosf(a)-10.07f};
        };
        shell(lame,18,2,mixv(midnight,cold,.21f-.08f*k));
        trim([&](float f){return lame(f,.97f);},.54f,k==1?gilt:cold,20);
        for(float s:{.15f,.85f})rivet(lame(s,.53f),.94f,gilt);
    }
    for(bool right:{false,true}) {
        // Trace the rear flutes directly on the exported 49 × 21 cap.
        frame(body.joint[right?Shoulder:GuardShoulder]);
        auto seat=[&](float u,float v){
            u-=48.f*floorf(u/48.f);
            int x=int(u),y=int(v);
            auto point=[&](int a,int b){
                const Bind &d=dome.vertex[49*b+a];
                return d.point()+d.normal()*.38f;
            };
            return mixv(mixv(point(x,y),point(x+1,y),u-x),
                        mixv(point(x,y+1),point(x+1,y+1),u-x),v-y);
        };
        for(int i=0;i<3;i++){
            auto flute=[&](float f){
                return seat(17.2f+f*13.f,7.f+2.54f*i+2.6f*f+2.44f*sinf(PI*f));
            };
            trim(flute,i==0?.84f:.61f,i==1?fine:gilt,24,.24f);
            rivet(flute(.82f),1.14f,gilt);
        }

        // Short pale quills carry the three vanes around the breastplate.
        for(int k=0;k<3;k++) {
            auto quill=[&](float f,float edge){
                float arc=sinf(PI*f);
                float u=mixv(8.54f,-5.2f+k*.61f,f);
                float v=7.64f+1.06f*k+.87f*arc+(3.31f+2.43f*k)*f;
                float w=(.33f+.14f*k)*arc;
                V q=seat(u,v+w*edge);
                return q+unit(q)*((1-fabsf(edge))*.82f*arc);
            };
            shell([&](float f,float side){return quill(f,side*2-1);},23,4,k==2?cold:midnight);
            trim([&](float f){return quill(f,1);},k==2?.48f:.37f,k==1?fine:gilt,24,.3f);
            trim([&](float f){return quill(f,-1);},.31f,k==2?fine:cold,24,.23f);
        }
        // The elbow cap bisects the two arm segments as the lever turns.
        V elbow=body.joint[right?Vambrace:OffHand].o;
        V shoulder=body.joint[right?Arm:GuardShoulder].o;
        V hand=body.joint[right?RightGlove:LeftGlove].o;
        V z=unit((elbow-hand)+.67f*(elbow-shoulder)),x=unit(cross(Y,z));
        frame({elbow,x,cross(z,x),z});
        auto curve=[&](float u,float v){
            float a=u*tau,w=v*1.32f,r=(16.53f+1.33f*cosf(4*a))*sinf(w);
            float point=1.f+.21f*max(0.f,-sinf(a))-.05f*cosf(2*a);
            float ridge=3.32f*(1-.64f*v)*(1+cosf(2*a))*sinf(w);
            return V{r*cosf(a),point*r*sinf(a),17.34f*cosf(w)+ridge};
        };
        shell(curve,36,9,midnight);
        trim([&](float f){return curve(f,.93f);},1.02f,gilt,40);
        for(float s:{-1.f,1.f}) {
            for(int k=0;k<2;k++){
                auto wing=[&](float f) {
                    float a=s*.76f*f,b=-.37f+.28f*k+.49f*f+.12f*f*f;
                    return curve(atan2f(b,a)/tau,sqrtf(a*a+b*b));
                };
                trim(wing,k==0?1.34f:1.f,k==0?fine:cold,12,.34f);
            }
            rivet(curve(s>0?0.f:.5f,.78f),1.29f,gilt);
        }
    }
    frame(body.joint[Cape]);
    V anchor=silkTail(body,.5f,.087f,1.4f)+Z*1.55f;
    ring(anchor,Y,X,.05f,.011f,gilt,22);
    rivet(anchor,4.f,midnight);
    rivet(anchor+Z*2.61f,2.51f,fine);
    tr=base;
}

// A level pilot's station on the upturned bow. The top face is the
// planted sole plane (local y = 0). Each stepped skirt follows the sheer
// beneath it so that neither the console nor a heel hangs over a plank.
void pilotDais() {
    using namespace craft;
    float depth=dot(tr.o-h.eye,h.f);
    float size=h.time.y*length(tr.x)/max(.001f,depth);
    if(depth<-.5f) return;
    constexpr float half=1.046f,front=-1.078f,aft=.583f,run=.254f,rise=.178f;
    auto floor=[](V p){
        // The dock coordinate system is scaled by .423 relative to the
        // 12-unit hull. Final .022 of the skirt is hidden inside the planks.
        float u=.763f-p.z*(.423f/12.f);
        auto sheer=[](float x){return .87f*powf(1-x,3)+2.07f*powf(x,5);};
        p.y=(sheer(u)-sheer(.763f)-.165f)/.423f-.022f;
        return p;
    };
    auto facing=[&](V a,V b,float y){
        V edge=Y*(y-.062f);
        quad(a+edge,b+edge,floor(b),floor(a),night);
        quad(a+Y*y,b+Y*y,b+edge,a+edge,bronze);
        if(size<.053f) return;
        SurfaceScope brasswork(Surface::Gold);
        line(a+edge,b+edge,.009f,brass,6);
        line(a+Y*(y-.016f),b+Y*(y-.016f),.012f,gold,7);
    };
    SurfaceScope timber(Surface::Wood);
    for(float s:{-1.f,1.f}){
        V a={s*(half-.24f),0,front},b={s*half,0,front+.24f};
        V c={s*half,0,aft-.24f},d={s*(half-.24f),0,aft};
        facing(a,b,0);facing(b,c,0);facing(c,d,0);
        if(size>.053f) {
            SurfaceScope binding(Surface::Gold);
            for(int i=0;i<6;i++){
                V p=mixv(b,c,i*.2f);
                line(p-Y*.057f,floor(p),.018f,brass,7);
                ball(p-Y*.113f,V{.021f,.024f,.023f},pale,8);
            }
        }
    }
    // Quarter-sawn boards. Keep the seams outside the top face so that
    // all of the sole vertices in either boot can touch timber.
    auto timberTop=[&](V a,V b,V c,V d,V color){
        if(size<.08f){quad(a,b,c,d,color);return;}
        auto board=[&](float u,float v){
            V p=mixv(mixv(a,b,u),mixv(d,c,u),v);
            float ao=1.f;
            for(float s:{-1.f,1.f}){
                V sole=yaw(p-V{s*.228f,0,s>0?.183f:-.302f},s*.12f);
                float r=length(sole*V{6.84f,1,4.02f});
                ao-=.56f*S(1.46f,.89f,r);
            }
            float pedestal=max(fabsf(p.x-.53f)-.31f,fabsf(p.z+.56f)-.41f);
            vtx(p,Y,color*ao*(1.f-.53f*S(.102f,0,pedestal)));
        };
        for(int i=0;i<5;i++) for(int j=0;j<32;j++) for(int k:{0,2,3,3,1,0})
            board((i+k%2)*.2f,(j+k/2)/32.f);
    };
    for(int i=0;i<10;i++){
        auto edge=[&](int j){return j==0?-half:j==10?half:(j-5)*((half-.24f)*.25f);};
        float x=edge(i),y=edge(i+1);
        float dx=max(0.f,fabsf(x)-half+.24f),dy=max(0.f,fabsf(y)-half+.24f);
        V a={x,0,front+dx},b={y,0,front+dy},c={y,0,aft-dy},d={x,0,aft-dx};
        V start=mixv(a,b,.025f),end=mixv(d,c,.025f);
        quad(a,start,end,d,bronze*.48f);
        timberTop(start,b,c,end,rgb(0x8c4632)*(.9f+.11f*cosf(2.5f*i)));
    }
    float w=half-.24f;
    facing(V{w,0,front},V{-w,0,front},0);
    for(int j=0;j<=3;j++){
        float z=aft+run*j,y=-rise*j;
        V a={-w,0,z},b={w,0,z};
        facing(a,b,y);
        if(size>.053f) {
            SurfaceScope binding(Surface::Gold);
            for(float s:{-1.f,1.f}) {
                V p={s*(w-.076f),y-.107f,z+.002f};
                lozenge(p,X*.074f,Y*.056f,Z*.008f,brass,sea);
                line(p-X*(s*.069f),p-X*(s*.25f),.0064f,brass);
            }
        }
        if(j<3){
            V d=Z*run;
            V drop=Y*(y-rise);
            quad(a+drop,b+drop,b+d+drop,a+d+drop,oak);
            facing(a,a+d,y-rise);facing(b,b+d,y-rise);
        }
    }
    if(size>.053f){
        SurfaceScope binding(Surface::Gold);
        for(float s:{-1.f,1.f}){
            V b={s*(half-.062f),0,front+.256f},c={b.x,0,aft-.26f};
            tube({b-X*s*.192f-Z*.192f,b,c,c-X*s*.192f+Z*.192f},{.0095f},gold,7);
            for(int i=0;i<5;i++) {
                V p=mixv(b,c,i*.25f);
                ball(p,V{.024f,.008f,.024f},pale,8);
            }
        }
    }
}

void render() {
    auto probe=tr.at(Y*1.31f)-h.eye;
    float depth=dot(probe,h.f),size=length(tr.y);
    float space1=depth+2.32f*size;
    if(space1<=0||fabsf(dot(probe,h.r))>space1/h.time.y+2.32f*size||
       fabsf(dot(probe,h.u))>space1*.5f/h.time.y+2.32f*size) return;
    static const Library assets;
    const Pose body=act(filmTime);
    if(!body.sword) pilotDais();
    float scale=h.time.y*size/max(.001f,depth);
    int level=scale<.02f?2:scale<.083f?1:0;
    static vector<Sample> state;
    auto submit=[&](Part part) {
        const auto &m=assets.mesh[level][part==GuardShoulder?Shoulder:part];
        state.resize(m.vertex.size());
        for(size_t i=0;i<m.vertex.size();++i)state[i]=skin(m.vertex[i],body,part);
        for(size_t i=0;i<m.index.size();i+=3) {
            SurfaceScope tag(material[int(m.vertex[m.index[i]].mat)]);
            for(size_t j=i;j<i+3;j++) {
                unsigned k=m.index[j];
                const Bind &bind=m.vertex[k];
                const Sample &s=state[k];
                vtx(s.p,s.n,bind.tint(),bind.point()*cm);
            }
        }
    };
    for(int i=0;i<Count;i++) {
        if(i==Weapon&&!body.sword) continue;
        submit(Part(i));
    }
    submit(GuardShoulder);
    if(level==0) {crest(body); fittings(body,assets.mesh[0][Shoulder],assets.mesh[0][Chest]);}
}
} // namespace Rowan

void knight(){Rowan::render();}
