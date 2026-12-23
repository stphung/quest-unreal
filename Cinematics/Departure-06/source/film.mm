#import <Metal/Metal.h>
#import <CoreText/CoreText.h>
#import <simd/simd.h>
#include <algorithm>
#include <vector>
#include <cmath>
#include <string>
#include <random>
using namespace std;
using V=simd_float3;
using Q=simd_float4;
const float PI=M_PI, tau=2*M_PI;
const V X={1,0,0},Y={0,1,0},Z={0,0,1},O={};
using simd::cross; using simd::dot; using simd::normalize; using simd::length;
inline V unit(V a){return a*(1.f/sqrtf(max(1.e-20f,dot(a,a))));}
float sat(float x){ return min(1.f,max(0.f,x));}
float ease(float t){t=sat(t);return t*t*(3-2*t);}
float S(float a,float b,float t){return ease((t-a)/(b-a));}
template<typename T> T mixv(T a,T b,float t){return a+(b-a)*t;}
V rgb(int i){return V{float(i>>16&255),float(i>>8&255),float(i&255)}/255.f;}
V rot(V p,float a){return {p.x*cosf(a)-p.y*sinf(a),p.y*cosf(a)+p.x*sinf(a),p.z};}
V yaw(V p,float a){return {p.x*cosf(a)+p.z*sinf(a),p.y,p.z*cosf(a)-p.x*sinf(a)};}
V polar(float a){return V{cosf(a),sinf(a),0};}
uint32_t seed;
float rnd(){seed=seed*1664525u+1013904223u;return float(seed>>8)/16777216.f;}
float rnd(float a,float b){return a+(b-a)*rnd();}
V jitter(){return V{rnd(-1,1),rnd(-1,1),rnd(-1,1)};}
struct Uniform{V eye,r,u,f;Q time;Q sun;Q planet;Q engine;Q fx;};
Uniform h;
float T,launchTime=-1; int W,H;
void camera(V eye,V target,float lens=1.45f,float roll=0){
 V f=unit(target-eye),r=unit(cross(f,Y)),u=cross(r,f);
 h.eye=eye;h.r=r*cosf(roll)+u*sinf(roll);h.u=u*cosf(roll)-r*sinf(roll);h.f=f;h.time.y=lens;
}
Q screen(V p,float intensity){V d=p-h.eye;float w=h.time.y/max(.01f,dot(h.f,d));return {dot(h.r,d)*w,dot(h.u,d)*w,intensity,w};}
struct Pt { V p,n,c; };
vector<Pt> model;
struct Transform {V o=O,x=X,y=Y,z=Z; V vec(V a)const{return a.x*x+a.y*y+a.z*z;}V at(V a)const{return o+vec(a);}};
Transform tr;
inline void vtx(V p,V n,V c){model.push_back({tr.at(p),tr.vec(n),c});}
inline void tri(V a,V b,V c,V col){V n=unit(cross(b-a,c-a));vtx(a,n,col);vtx(b,n,col);vtx(c,n,col);}
inline void quad(V a,V b,V c,V d,V col){tri(a,b,c,col);tri(c,d,a,col);}
void box(V p,V a,V b,V c,V col){
 for(int i=0;i<3;i++){for(int j:{1,-1}){
  V k=p+a*float(j);quad(k-b-c,k+b-c,k+b+c,k-b+c,col);}
 V tmp=a;a=b;b=c;c=tmp;}
}
void block(V p,V radii,V col){box(p,X*radii.x,Y*radii.y,Z*radii.z,col);}
void beam(V a,V b,float w,float d,V col){V x=(b-a)*.5f,y=unit(cross(abs(unit(x).z)>.96f?Y:Z,x)),z=unit(cross(x,y));box(a+x,x,y*w,z*d,col);}
void tube(const vector<V>&p, const vector<float>&r,V c,int sides=8,float flute=0){
 if(p.size()<2||sides>48)return;
 V prev[48],nprev[48];V tang=unit(p[1]-p[0]);V x=unit(cross(abs(tang.z)<.95f?Z:X,tang));
 for(int j=0;j<p.size();j++){
  V dir=unit(p[min(j+1,int(p.size()-1))]-p[max(0,j-1)]),y=unit(cross(dir,x));x=cross(y,dir);
  V cur[48],nc[48];
  for(int i=0;i<sides;i++){float a=i*tau/sides+.07f*j*flute;nc[i]=x*cosf(a)+y*sinf(a);cur[i]=p[j]+r[j%r.size()]*(1+flute*sinf(i*2.05f+j*.2f))*nc[i];}
  if(j)for(int i=0;i<sides;i++){int k=(i+1)%sides;
   vtx(prev[i],nprev[i],c);vtx(prev[k],nprev[k],c);vtx(cur[k],nc[k],c);
   vtx(prev[i],nprev[i],c);vtx(cur[k],nc[k],c);vtx(cur[i],nc[i],c);}
  memcpy(prev,cur,sides*sizeof(V));memcpy(nprev,nc,sides*sizeof(V));
 }
}
void line(V a,V b,float r,V c,int sides=6){tube({a,b},{r},c,sides);}
void ring(V p,V a,V b,float r,float w,V c,int n=64){
 if(launchTime>=55 && launchTime<78.13f){
  V nrm=unit(cross(a,b));
  for(int i=0;i<n;i++){
   V u=a*cosf(i*tau/n)+b*sinf(i*tau/n),v=a*cosf((i+1)*tau/n)+b*sinf((i+1)*tau/n);
   V s=unit(cross(-a*sinf(i*tau/n)+b*cosf(i*tau/n),nrm));
   V t=unit(cross(-a*sinf((i+1)*tau/n)+b*cosf((i+1)*tau/n),nrm));
   auto pt=[&](V d,V g,int j){V norm=g*cosf(j*tau/10)+nrm*sinf(j*tau/10);vtx(p+d*r+w*norm,norm,c);};
   for(int j=0;j<10;j++){
    pt(u,s,j);pt(v,t,j);pt(u,s,j+1);pt(u,s,j+1);pt(v,t,j);pt(v,t,j+1);
   }
  }
  return;
 }
 vector<V> path;for(int i=0;i<=n;i++){float u=i*tau/n;path.push_back(p+r*(a*cosf(u)+b*sinf(u)));}tube(path,{w},c,8);}
void ball(V p,V s,V col,int n=12){
 for(int i=0;i<n;i++){float a=tau*i/n,b=a+tau/n;auto pt=[&](int k,float t){float e=k*tau/n-PI*.5f;return V{cosf(t)*cosf(e),sinf(e),sinf(t)*cosf(e)};};
 for(int j=0;j<n/2;j++)for(auto v:{pt(j,a),pt(j,b),pt(j+1,a),pt(j+1,a),pt(j,b),pt(j+1,b)})vtx(p+s*v,unit(v/s),col);}
}
V light(V c){return -c;}
V amber={1,.51,.15},brass=rgb(0xbc8140),gold=rgb(0xf2bb67),oak=rgb(0x673827),slate=rgb(0x38405a),iron=rgb(0x282231);
void scene(float);
#include "controls.hpp"
#include "world.hpp"
#include "ship.hpp"
#include "bough.hpp"
#include "weave.hpp"
#include "lift.hpp"
#include "cut.hpp"
#include "launch.hpp"
void filmFrame(float t){
 const float action=t<18?t*(2.f/3.f):t<26?t-6:t<35?20+(t-26)/3:t-12;
 launchTime=-1;
 if(t>=55&&t<81.f)launchSequence(t);
 else scene(t>=81.f?action-18:action);
 T=t;
}
struct Cue{float start,end; const char *line;};
Cue cues[]={
{1.05,5.75,"The Origin Thread has spoken."},{6.17,11.12,"This branch of Yggdrasil is dying."},{11.5,17.71,"Everything you built was preparation for this moment."},
{18.5,22.6,"The Loom unweaves itself."},{23,28.33,"Twenty-eight patterns unspool into something new."},{29.14,34.66,"Woven fate becomes woven hull."},
{35.1,39.65,"Reality folds. The Deep's roots become a keel."},{39.87,45.52,"Haven's stones become ballast. The forge becomes an engine."},{45.74,50,"A vessel takes shape from everything you were."},
{50.2,53.57,"A signal from 10,000 light-years away."},{53.76,58.12,"A living branch. The last hope of a dying tree."},{76.48,79.86,"The Vessel launches into the void."}};
id<MTLDevice> gpu;
id<MTLTexture> tex(int w,int h,MTLPixelFormat fmt,MTLTextureUsage us){
 auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];d.usage=us;
 if(us&MTLTextureUsageRenderTarget)d.storageMode=MTLStorageModePrivate;
 return [gpu newTextureWithDescriptor:d];
}
id<MTLTexture> letters;
void title(){
 static int last=-2;int idx=-1;
 for(int i=0;i<12;i++){Cue s=cues[i];if(T>=s.start&&T<s.end){h.fx.x=S(s.start,s.start+.36,T)*S(s.end,s.end-.34,T);idx=i;}}
 if(idx==last)return; last=idx;
 int w=W,d=H/4;
 vector<unsigned char> alpha(w*d,0);
 if(idx>=0){
 auto ctx=CGBitmapContextCreate(alpha.data(),w,d,8,w,NULL,kCGImageAlphaOnly);
 CTFontRef font=CTFontCreateWithName(CFSTR("Baskerville"),W*.0238,NULL);
 NSAttributedString *a=[[NSAttributedString alloc] initWithString:[NSString stringWithUTF8String:cues[idx].line] attributes:@{(__bridge NSString *)kCTFontAttributeName:(__bridge id)font,(__bridge NSString*)kCTKernAttributeName:@(W*.00032)}];
 CTLineRef line=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)a);
 auto size=CTLineGetTypographicBounds(line,NULL,NULL,NULL);
 CGContextSetTextPosition(ctx,(w-size)*.5,d*.29); CTLineDraw(line,ctx);
 CFRelease(line);CFRelease(font);CGContextRelease(ctx);}
 [letters replaceRegion:MTLRegionMake2D(0,0,w,d) mipmapLevel:0 withBytes:alpha.data() bytesPerRow:w];
}
int main(int argc,char**argv){ @autoreleasepool{
 W=atoi(argv[1]);H=W/2;
 gpu=MTLCreateSystemDefaultDevice();if(!gpu){fprintf(stderr,"No metal\n");return 1;}
 NSError *err=nil;NSString *source=[NSString stringWithContentsOfFile:@"light.metal" encoding:NSUTF8StringEncoding error:&err];
 auto lib=[gpu newLibraryWithSource:source options:nil error:&err];if(!lib){NSLog(@"%@",err);return 2;}
 auto q=[gpu newCommandQueue];auto fmt=MTLPixelFormatRGBA16Float;
 auto pipe=[&](NSString*vs,NSString*fs){
 auto pd=[[MTLRenderPipelineDescriptor alloc] init];pd.vertexFunction=[lib newFunctionWithName:vs];pd.fragmentFunction=[lib newFunctionWithName:fs];pd.colorAttachments[0].pixelFormat=fmt;pd.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
 NSError *e=nil;auto ps=[gpu newRenderPipelineStateWithDescriptor:pd error:&e];if(!ps){NSLog(@"%@",e);exit(3);}return ps;};
 auto sky=pipe(@"flat",@"sky"),solid=pipe(@"vert",@"paint");
 auto post=[gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"finish"] error:&err];
 auto blur=[gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"shine"] error:&err];
 auto ds=[[MTLDepthStencilDescriptor alloc] init];ds.depthCompareFunction=MTLCompareFunctionLessEqual;ds.depthWriteEnabled=YES;auto depthState=[gpu newDepthStencilStateWithDescriptor:ds];
 auto depth=tex(W,H,MTLPixelFormatDepth32Float,MTLTextureUsageRenderTarget);
 auto hdr=tex(W,H,fmt,MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead);
 auto bloom=tex(W/4,H/4,fmt,MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite);
 auto out=tex(W,H,MTLPixelFormatRGBA8Unorm,MTLTextureUsageShaderWrite);
 letters=tex(W,H/4,MTLPixelFormatR8Unorm,MTLTextureUsageShaderRead);
 vector<uint32_t> pixels(W*H);
 auto pass=[MTLRenderPassDescriptor renderPassDescriptor];pass.colorAttachments[0].texture=hdr;pass.colorAttachments[0].storeAction=MTLStoreActionStore;pass.colorAttachments[0].loadAction=MTLLoadActionDontCare;pass.depthAttachment.texture=depth;pass.depthAttachment.loadAction=MTLLoadActionClear;pass.depthAttachment.clearDepth=1.;
 auto render=[&](float t){ @autoreleasepool{
 filmFrame(t);title();
 auto buf=[gpu newBufferWithBytes:model.data() length:model.size()*sizeof(Pt) options:MTLResourceStorageModeShared];
 auto cm=[q commandBuffer];auto enc=[cm renderCommandEncoderWithDescriptor:pass];
 [enc setVertexBytes:&h length:sizeof(h) atIndex:1];[enc setFragmentBytes:&h length:sizeof(h) atIndex:1];
 [enc setRenderPipelineState:sky];[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
 [enc setRenderPipelineState:solid];[enc setDepthStencilState:depthState];[enc setVertexBuffer:buf offset:0 atIndex:0];[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:model.size()];[enc endEncoding];
 auto e=[cm computeCommandEncoder];[e setTexture:hdr atIndex:0];[e setTexture:bloom atIndex:1];[e setTexture:out atIndex:2];[e setTexture:letters atIndex:3];[e setBytes:&h length:sizeof(h) atIndex:1];
 [e setComputePipelineState:blur];[e dispatchThreads:MTLSizeMake(W/4,H/4,1) threadsPerThreadgroup:MTLSizeMake(16,16,1)];[e memoryBarrierWithScope:MTLBarrierScopeTextures];[e setComputePipelineState:post];[e dispatchThreads:MTLSizeMake(W,H,1) threadsPerThreadgroup:MTLSizeMake(16,16,1)];[e endEncoding];[cm commit];[cm waitUntilCompleted];if(cm.error){NSLog(@"%@",cm.error);exit(4);}
 [out getBytes:pixels.data() bytesPerRow:W*4 fromRegion:MTLRegionMake2D(0,0,W,H) mipmapLevel:0];fwrite(pixels.data(),4,W*H,stdout);
 }};
 if(string(argv[2])=="movie"){int fps=atoi(argv[3]);for(int i=atoi(argv[4]);i<atoi(argv[5]);i++){if(i%fps==0)fprintf(stderr,"%d ",i/fps);render(i/float(fps));}}
 else for(int i=2;i<argc;i++)render(atof(argv[i]));
 return 0;
}}
