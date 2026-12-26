// The film's drawing on a Mac. direct3d.cpp does the same work on Windows.
#import <Metal/Metal.h>
#import <Foundation/Foundation.h>
#include "draw.hpp"
using namespace std;

static int W,H;
static id<MTLDevice> gpu;
static id<MTLCommandQueue> q;
static id<MTLTexture> sun,depth,hdr,bloom,linear,resolved,out,letters;
static id<MTLRenderPipelineState> sky,solid,occluder;  // Apple's headers already have a shadow.
static id<MTLComputePipelineState> prep,post,acc,grade;
static id<MTLDepthStencilState> depthState;
static MTLRenderPassDescriptor *lightPass,*mainPass;

static id<MTLTexture> tex(int w,int h,MTLPixelFormat fmt,MTLTextureUsage us){
 auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];d.usage=us;
 if(us&MTLTextureUsageRenderTarget)d.storageMode=MTLStorageModePrivate;
 return [gpu newTextureWithDescriptor:d];
}
void draw::open(int width,int shadowSize){ @autoreleasepool {
 W=width;H=W/2;
 gpu=MTLCreateSystemDefaultDevice();
 if(!gpu){fprintf(stderr,"A Metal device is required.\n");exit(2);}
 NSError *err=nil;
 auto lib=[gpu newLibraryWithSource:@(shaders("metal.shader").c_str()) options:nil error:&err];
 if(!lib){NSLog(@"%@",err);exit(4);}
 q=[gpu newCommandQueue];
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
 sky=pipeline(@"flat",@"sky");solid=pipeline(@"vert",@"paint");occluder=pipeline(@"occlude",nil);
 prep=kernel(@"shine");post=kernel(@"finish");acc=kernel(@"accumulate");grade=kernel(@"grade");
 auto ds=[[MTLDepthStencilDescriptor alloc] init];ds.depthCompareFunction=MTLCompareFunctionLessEqual;
 ds.depthWriteEnabled=YES;depthState=[gpu newDepthStencilStateWithDescriptor:ds];
 const auto readWrite=MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite;
 const auto target=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
 sun=tex(shadowSize,shadowSize,MTLPixelFormatDepth32Float,target);
 depth=tex(W,H,MTLPixelFormatDepth32Float,target);
 hdr=tex(W,H,MTLPixelFormatRGBA16Float,target);
 bloom=tex(W/4,H/4,MTLPixelFormatRGBA16Float,readWrite);
 linear=tex(W,H,MTLPixelFormatRGBA16Float,readWrite);
 resolved=tex(W,H,MTLPixelFormatRGBA16Float,readWrite);
 out=tex(W,H,MTLPixelFormatRGBA8Unorm,MTLTextureUsageShaderWrite);
 letters=tex(W,H/4,MTLPixelFormatR8Unorm,MTLTextureUsageShaderRead);
 auto pass=[](id<MTLTexture> z, id<MTLTexture> col){
    auto r=[MTLRenderPassDescriptor renderPassDescriptor];
    if(col){r.colorAttachments[0].texture=col;r.colorAttachments[0].storeAction=MTLStoreActionStore;
       r.colorAttachments[0].loadAction=MTLLoadActionDontCare;}
    r.depthAttachment.texture=z;r.depthAttachment.storeAction=MTLStoreActionStore;
    r.depthAttachment.loadAction=MTLLoadActionClear;r.depthAttachment.clearDepth=1.;
    return r;
 };
 lightPass=pass(sun,nil);mainPass=pass(depth,hdr);
}}
void draw::caption(const uint8_t *alpha){
 [letters replaceRegion:MTLRegionMake2D(0,0,W,H/4) mipmapLevel:0 withBytes:alpha bytesPerRow:W];
}
double draw::sample(const void *scene,size_t sceneSize,const void *points,size_t pointSize,size_t count,bool last){ @autoreleasepool {
 auto buf=[gpu newBufferWithBytes:points length:count*pointSize options:MTLResourceStorageModeShared];
 if(!buf){fprintf(stderr,"Scene is too large for the graphics device\n");exit(8);}
 auto cm=[q commandBuffer];
 auto enc=[cm renderCommandEncoderWithDescriptor:lightPass];
 [enc setVertexBytes:scene length:sceneSize atIndex:1];
 [enc setVertexBuffer:buf offset:0 atIndex:0];
 [enc setRenderPipelineState:occluder];[enc setDepthStencilState:depthState];
 [enc setDepthBias:0 slopeScale:1.25 clamp:.00055];
 [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:count];
 [enc endEncoding];
 enc=[cm renderCommandEncoderWithDescriptor:mainPass];
 [enc setVertexBytes:scene length:sceneSize atIndex:1];[enc setFragmentBytes:scene length:sceneSize atIndex:1];
 [enc setRenderPipelineState:sky];[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
 [enc setRenderPipelineState:solid];[enc setDepthStencilState:depthState];
 [enc setVertexBuffer:buf offset:0 atIndex:0];[enc setFragmentTexture:sun atIndex:0];
 [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:count];[enc endEncoding];
 auto e=[cm computeCommandEncoder];[e setBytes:scene length:sceneSize atIndex:1];
 [e setTexture:hdr atIndex:0];[e setTexture:bloom atIndex:1];[e setTexture:linear atIndex:2];
 [e setTexture:depth atIndex:3];[e setTexture:resolved atIndex:4];[e setTexture:out atIndex:5];[e setTexture:letters atIndex:6];
 auto run=[&](id<MTLComputePipelineState> p,int div){
    [e setComputePipelineState:p];[e dispatchThreads:MTLSizeMake(W/div,H/div,1) threadsPerThreadgroup:MTLSizeMake(16,16,1)];
    [e memoryBarrierWithScope:MTLBarrierScopeTextures];
 };
 run(prep,4);run(post,1);run(acc,1);if(last)run(grade,1);
 [e endEncoding];[cm commit];[cm waitUntilCompleted];
 if(cm.error){NSLog(@"%@",cm.error);exit(9);}
 return cm.GPUEndTime-cm.GPUStartTime;
}}
void draw::read(uint8_t *rgba){
 [out getBytes:rgba bytesPerRow:W*4 fromRegion:MTLRegionMake2D(0,0,W,H) mipmapLevel:0];
}
