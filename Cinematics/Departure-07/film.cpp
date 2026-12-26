// Offline rendering for the Act I film. No game session, saves, or internet
// connections. Stream resolved RGBA8 frames to FFmpeg, never disk.
#include "stage.hpp"
#include "captions.hpp"
#include "draw.hpp"

int main(int argc,char **argv){
 if(argc<2){fprintf(stderr,"film WIDTH [time ... | movie fps startFrame pastLast]\n");return 1;}
 W=atoi(argv[1]); H=W/2;
 if(W<256 || W>8192 || W%8!=0){fprintf(stderr,"Width must be 256–8192 and divisible by 8.\n");return 1;}
 draw::open(W,W>=2304?4096:(W>=1280?3072:1536));
 if(argc==2){fprintf(stderr,"The shaders compile on this computer.\n");return 0;}
 vector<uint8_t> pixels(size_t(W)*H*4);
 const int samples=getenv("QUEST_SAMPLES")?clamp(atoi(getenv("QUEST_SAMPLES")),1,32):1;
 auto render=[&](float t,int sample,float shutter){
    auto now=chrono::steady_clock::now();
    float phase=(sample+.5f)/samples-.5f;
    float st=t+phase*shutter;
    // Never sample through an edit.
    for(float cut:{0.f,6.f,11.33333f,18.f,31.25f,35.125f,39.85f,42.21f,45.72f,50.f,55.f,58.f,60.54f,63.33f,66.66f,70.54f,72.21f,74.46f,77.25f,78.13f,81.f,84.7f,94.f,102.f})
      if((st<cut)!=(t<cut))st=t;
    float jy=samples>1?fmodf(.5f+(sample-(samples-1)*.5f)*.618034f+32.f,1.f)-.5f:0;
    stage(st,phase,jy);
    if(model.empty()){fprintf(stderr,"No geometry at %.4f\n",t);exit(7);}
    h.lens.w=1.f/(sample+1.f);T=t;title();
    const bool last=sample==samples-1;
    double card=draw::sample(&h,sizeof(h),model.data(),sizeof(Pt),model.size(),last);
    if(last){
       draw::read(pixels.data());
       if(fwrite(pixels.data(),1,pixels.size(),stdout)!=pixels.size())exit(10);
    }
    if(getenv("QUEST_BENCH")){
       double elapsed=chrono::duration<double>(chrono::steady_clock::now()-now).count();
       fprintf(stderr,"t=%7.3f · %zu tris · %.3fs (%.3fs GPU)\n",t,model.size()/3,elapsed,card);
    }
 };
 if(string(argv[2])=="movie"){
    if(argc!=6||atoi(argv[3])<=0)return 1;
    int fps=atoi(argv[3]);
    for(int i=atoi(argv[4]);i<atoi(argv[5]);i++){
      if(i%fps==0)fprintf(stderr,"%d ",i/fps);
      for(int s=0;s<samples;s++)render(i/float(fps),s,.42f/fps);
    }
 }else for(int i=2;i<argc;i++)for(int s=0;s<samples;s++)render(atof(argv[i]),s,0);
 return fflush(stdout)==0?0:11;
}
