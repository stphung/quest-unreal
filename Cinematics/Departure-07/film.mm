// Offline Metal rendering for the Act I film. No game session, saves, or
// internet connections. Stream resolved RGBA8 frames to FFmpeg, never disk.
#include "stage.hpp"
#include "captions.hpp"

int main(int argc,char **argv){ @autoreleasepool {
 if(argc<3){fprintf(stderr,"film WIDTH [time ... | movie fps startFrame pastLast]\n");return 1;}
 W=atoi(argv[1]); H=W/2;
 if(W<256 || W>8192 || W%8!=0){fprintf(stderr,"Width must be 256–8192 and divisible by 8.\n");return 1;}
 gpu=MTLCreateSystemDefaultDevice();
 if(!gpu){fprintf(stderr,"A Metal device is required.\n");return 2;}
 NSError *err=nil;
 auto source=[NSMutableString string];
 for(NSString *name in @[@"common.metal",@"sky.metal",@"surface.metal",@"optics.metal"]){
    NSString *part=[NSString stringWithContentsOfFile:name encoding:NSUTF8StringEncoding error:&err];
    if(!part){NSLog(@"%@",err);return 3;}[source appendString:part];[source appendString:@"\n"];
 }
 auto lib=[gpu newLibraryWithSource:source options:nil error:&err];
 if(!lib){NSLog(@"%@",err);return 4;}
 auto q=[gpu newCommandQueue];
 auto pipeline=[&](NSString *vs,NSString *fs){
    auto pd=[[MTLRenderPipelineDescriptor alloc] init];
    pd.vertexFunction=[lib newFunctionWithName:vs];
    if(fs){
       pd.fragmentFunction=[lib newFunctionWithName:fs];
       pd.colorAttachments[0].pixelFormat=MTLPixelFormatRGBA16Float;
    }
    pd.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
    NSError *e=nil;auto ps=[gpu newRenderPipelineStateWithDescriptor:pd error:&e];
    if(!ps){NSLog(@"%@",e);exit(5);}return ps;
 };
 auto kernel=[&](NSString *name){
    NSError *e=nil;auto p=[gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:name] error:&e];
    if(!p){NSLog(@"%@",e);exit(6);}return p;
 };
 auto sky=pipeline(@"flat",@"sky"),solid=pipeline(@"vert",@"paint"),shadow=pipeline(@"occlude",nil);
 auto prep=kernel(@"shine"),post=kernel(@"finish"),acc=kernel(@"accumulate"),grade=kernel(@"grade");
 auto ds=[[MTLDepthStencilDescriptor alloc] init];ds.depthCompareFunction=MTLCompareFunctionLessEqual;
 ds.depthWriteEnabled=YES;auto depthState=[gpu newDepthStencilStateWithDescriptor:ds];
 const int ss=W>=2304?4096:(W>=1280?3072:1536);
 const auto readWrite=MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite;
 const auto target=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
 auto sun=tex(ss,ss,MTLPixelFormatDepth32Float,target);
 auto depth=tex(W,H,MTLPixelFormatDepth32Float,target);
 auto hdr=tex(W,H,MTLPixelFormatRGBA16Float,target);
 auto bloom=tex(W/4,H/4,MTLPixelFormatRGBA16Float,readWrite);
 auto linear=tex(W,H,MTLPixelFormatRGBA16Float,readWrite);
 auto resolved=tex(W,H,MTLPixelFormatRGBA16Float,readWrite);
 auto out=tex(W,H,MTLPixelFormatRGBA8Unorm,MTLTextureUsageShaderWrite);
 letters=tex(W,H/4,MTLPixelFormatR8Unorm,MTLTextureUsageShaderRead);
 vector<uint32_t> pixels(W*H);
 auto pass=[](id<MTLTexture> z, id<MTLTexture> col){
    auto r=[MTLRenderPassDescriptor renderPassDescriptor];
    if(col){r.colorAttachments[0].texture=col;r.colorAttachments[0].storeAction=MTLStoreActionStore;
       r.colorAttachments[0].loadAction=MTLLoadActionDontCare;}
    r.depthAttachment.texture=z;r.depthAttachment.storeAction=MTLStoreActionStore;
    r.depthAttachment.loadAction=MTLLoadActionClear;r.depthAttachment.clearDepth=1.;
    return r;
 };
 auto lightPass=pass(sun,nil),mainPass=pass(depth,hdr);
 const int samples=getenv("QUEST_SAMPLES")?clamp(atoi(getenv("QUEST_SAMPLES")),1,32):1;
 auto render=[&](float t,int sample,float shutter){ @autoreleasepool {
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
    // Reuse the contiguous CPU memory. It stays alive until GPU completion.
    auto buf=[gpu newBufferWithBytes:model.data() length:model.size()*sizeof(Pt) options:MTLResourceStorageModeShared];
    if(!buf){fprintf(stderr,"Scene is too large for the graphics device\n");exit(8);}
    auto cm=[q commandBuffer];
    auto enc=[cm renderCommandEncoderWithDescriptor:lightPass];
    [enc setVertexBytes:&h length:sizeof(h) atIndex:1];
    [enc setVertexBuffer:buf offset:0 atIndex:0];
    [enc setRenderPipelineState:shadow];[enc setDepthStencilState:depthState];
    [enc setDepthBias:0 slopeScale:1.25 clamp:.00055];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:model.size()];
    [enc endEncoding];
    enc=[cm renderCommandEncoderWithDescriptor:mainPass];
    [enc setVertexBytes:&h length:sizeof(h) atIndex:1];[enc setFragmentBytes:&h length:sizeof(h) atIndex:1];
    [enc setRenderPipelineState:sky];[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [enc setRenderPipelineState:solid];[enc setDepthStencilState:depthState];
    [enc setVertexBuffer:buf offset:0 atIndex:0];[enc setFragmentTexture:sun atIndex:0];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:model.size()];[enc endEncoding];
    auto e=[cm computeCommandEncoder];[e setBytes:&h length:sizeof(h) atIndex:1];
    [e setTexture:hdr atIndex:0];[e setTexture:bloom atIndex:1];[e setTexture:linear atIndex:2];
    [e setTexture:depth atIndex:3];[e setTexture:resolved atIndex:4];[e setTexture:out atIndex:5];[e setTexture:letters atIndex:6];
    auto run=[&](id<MTLComputePipelineState> p,int div){
       [e setComputePipelineState:p];[e dispatchThreads:MTLSizeMake(W/div,H/div,1) threadsPerThreadgroup:MTLSizeMake(16,16,1)];
       [e memoryBarrierWithScope:MTLBarrierScopeTextures];
    };
    run(prep,4);run(post,1);run(acc,1);if(sample==samples-1)run(grade,1);
    [e endEncoding];[cm commit];[cm waitUntilCompleted];
    if(cm.error){NSLog(@"%@",cm.error);exit(9);}
    if(sample==samples-1){
       [out getBytes:pixels.data() bytesPerRow:W*4 fromRegion:MTLRegionMake2D(0,0,W,H) mipmapLevel:0];
       if(fwrite(pixels.data(),4,W*H,stdout)!=W*H)exit(10);
    }
    if(getenv("QUEST_BENCH")){
       double elapsed=chrono::duration<double>(chrono::steady_clock::now()-now).count();
       fprintf(stderr,"t=%7.3f · %zu tris · %.3fs (%.3fs GPU)\n",t,model.size()/3,elapsed,cm.GPUEndTime-cm.GPUStartTime);
    }
 }};
 if(string(argv[2])=="movie"){
    if(argc!=6||atoi(argv[3])<=0)return 1;
    int fps=atoi(argv[3]);
    for(int i=atoi(argv[4]);i<atoi(argv[5]);i++){
      if(i%fps==0)fprintf(stderr,"%d ",i/fps);
      for(int s=0;s<samples;s++)render(i/float(fps),s,.42f/fps);
    }
 }else for(int i=2;i<argc;i++)for(int s=0;s<samples;s++)render(atof(argv[i]),s,0);
 return fflush(stdout)==0?0:11;
}}
