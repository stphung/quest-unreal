// Offline acceptance check for an existing cache. No rendering or UE startup.
// Include after stage.hpp. Pose::joint uses bind centimetres; skin() returns
// the local hero frame, where the deck plane and lever are authored.
bool checkRowan() {
    using namespace Rowan;
    const float previous=filmTime;
    const Library rig;
    auto reject=[&](const char *why){
        fprintf(stderr,"Rowan at %.5f s: %s\n",filmTime,why);
        filmTime=previous;
        return false;
    };
    for(const auto &level:rig.mesh) for(const auto &piece:level) {
        for(const Bind &v:piece.vertex){
            if(!isfinite(dot(v.point(),v.point())+dot(v.normal(),v.normal())+
                         dot(v.tint(),v.tint())+v.u+v.v+v.w))
                return reject("non-finite values in the costume cache");
        }
    }
    // A missing group in the sculpt must not silently remove the performance.
    float lid=0,focus=0;
    for(const auto &v:rig.mesh[0][Face].vertex){
        lid=max(lid,v.u);
        focus=max(focus,v.v);
    }
    if(lid<.9f||focus<.45f) return reject("missing Blink or Focus weights");

    float jointError=0,drift=0,maxWrist=0;
    for(int frame=0;frame<=102*24;frame++){
        if(frame>18*24&&frame<46*24)continue;
        filmTime=frame/24.f;
        const auto body=act(filmTime);
        const auto &j=body.joint;
        if(body.sword!=(frame<46*24)) return reject("unexpected weapon on deck");
        for(Part part:{Legs,Chest,Headgear,RightGlove,LeftGlove,RearBoot,LeadBoot}){
            const auto &a=j[part];
            if(!(fabsf(dot(cross(a.x,a.y),a.z)-1.f)<.001f && isfinite(dot(a.o,a.o))))
                return reject("invalid joint frame");
        }
        auto seam=[&](V a,V b){jointError=max(jointError,length(a-b));};
        for(bool rear:{false,true}) {
            const Part thigh=rear?RearThigh:LeadThigh,shin=rear?RearShin:LeadShin;
            const Part boot=rear?RearBoot:LeadBoot;
            const V knee=rear?V{17,62,14}:V{-17,62,-36};
            const V ankle=rear?V{21,13,34}:V{-21,13,-28};
            seam(j[thigh].at(knee),j[shin].at(knee));
            seam(j[shin].at(ankle),j[boot].at(ankle));
            const Part sleeve=rear?SleeveR:SleeveL,cuff=rear?Vambrace:OffHand;
            const Part glove=rear?RightGlove:LeftGlove;
            seam(j[sleeve].at(rear?V{29,132,3}:V{-22,131,-37}),j[cuff].o);
            seam(j[cuff].at(rear?V{0,0,-48}:V{8,34,-21}),j[glove].o);
            if(!body.sword) {
                // No sliding after the pilot steps onto the flat landing.
                const V fixed=rear?V{24.3f,13,29.39f}:V{-24.3f,13,-22.5f};
                seam(j[boot].at(ankle),fixed);
            }
            if(frame==50*24) {
                int sole=0;
                for(const Bind &v:rig.mesh[0][boot].vertex){
                    V p=skin(v,body,boot).p;
                    if(p.y<-.00001f||p.z>.583f||p.z< -1.078f||fabsf(p.x)>.806f)
                        return reject("boot outside the level landing");
                    if(p.y<.246f&&p.x>.22f&&p.z<-.15f) return reject("boot crosses the console");
                    if(p.y<.00001f)sole++;
                }
                if(sole<60) return reject("boot lifts off the landing");
            }
        }
        if(jointError>.002f) return reject("broken joint or foot slide");
        if(!body.sword) {
            V hand=j[RightGlove].o;
            float angle=acosf(clamp(dot(j[RightGlove].z,unit(j[Vambrace].o-hand)),-1.f,1.f));
            maxWrist=max(maxWrist,angle*180.f/PI);
            if(maxWrist>23.f) return reject("wrist kink");
            if(filmTime>=58.78f) {
                drift=max(drift,length(hand*cm-leverTop()));
                if(drift>.0001f||dot(j[RightGlove].y,-X)<.9999f)
                    return reject("hand slipped from the horizontal bar");
            }
        }
    }
    // Sample the reach and throw between display frames as well. Test the
    // underlying cylindrical grip, allowing the wrapping to bite the glove.
    float nearest=1.f;
    for(int tick=0;tick<=244;tick++){
        filmTime=58.f+tick/96.f;
        const auto body=act(filmTime);
        float finger[6]={1,1,1,1,1,1};
        for(Part part:{RightGlove,Vambrace}) {
            for(const Bind &v:rig.mesh[0][part].vertex) {
                const V q=skin(v,body,part).p-body.grip;
                float r=length(V{max(0.f,fabsf(q.x)-.226f),q.y,q.z});
                if(!(r>=.0549f)) return reject("glove or cuff through the lever");
                nearest=min(nearest,r);
                if(part==RightGlove&&v.u>=1&&v.u<=5)finger[int(v.u)]=min(finger[int(v.u)],r);
            }
        }
        if(filmTime>=59.f)for(int i=1;i<=5;i++)
            if(finger[i]>.065f)return reject("finger left the wrap");
    }
    for(float stamp:{6.92f,55.59f,57.57f,70.83f}){
        filmTime=stamp;
        if(act(stamp).blink<.97f)return reject("missing eyelid closure");
    }
    // Guard the turn, catch and final look against a hard pose switch.
    for(float stamp:{56.68f,59.856f,71.5f}){
        float dt=.00025f;
        auto a=act(filmTime=stamp-dt),b=act(filmTime=stamp),c=act(filmTime=stamp+dt);
        for(Part part:{Headgear,Face,Shoulder,RightGlove,Vambrace,Cape}){
            for(const Bind &v:rig.mesh[0][part].vertex){
                V l=skin(v,a,part).p,m=skin(v,b,part).p,r=skin(v,c,part).p;
                if(!(length(l+r-2*m)<.00011f))return reject("pose discontinuity");
            }
        }
    }
    filmTime=previous;
    fprintf(stderr,"Rowan: joint error %.6f cm, wrist %.2f deg, grip drift %.7f, minimum bar clearance %.5f.\n",
            jointError,maxWrist,drift,nearest-.055f);
    return true;
}
