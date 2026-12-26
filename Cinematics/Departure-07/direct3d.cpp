// The film's drawing on Windows. metal.mm does the same work on a Mac.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11_3.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <fcntl.h>
#include <io.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstring>
#include <future>
#include <vector>
#include "draw.hpp"
using namespace std;
using Microsoft::WRL::ComPtr;

namespace {
int W,H,S;
ComPtr<ID3D11Device> gpu;
ComPtr<ID3D11DeviceContext> cm;
// A texture with whichever views its uses need.
struct Picture {
 ComPtr<ID3D11Texture2D> texture;
 ComPtr<ID3D11ShaderResourceView> in;
 ComPtr<ID3D11UnorderedAccessView> out;
 ComPtr<ID3D11RenderTargetView> target;
 ComPtr<ID3D11DepthStencilView> depth;
} sun,depths,hdr,bloom,lit,resolved,finished,letters;
ComPtr<ID3D11Texture2D> staging;
ComPtr<ID3D11Buffer> sceneBuffer,pointBuffer;
ComPtr<ID3D11ShaderResourceView> pointView;
size_t room=0;
ComPtr<ID3D11VertexShader> occlude,flat,vert;
ComPtr<ID3D11PixelShader> sky,paint;
ComPtr<ID3D11ComputeShader> shine,finish,accumulate,grade;
ComPtr<ID3D11RasterizerState> plain,biased;
ComPtr<ID3D11DepthStencilState> behind,solid;
ComPtr<ID3D11Query> clockRate,began,ended;

void need(HRESULT result,const char *what,int status){
 if(SUCCEEDED(result))return;
 if(result==DXGI_ERROR_DEVICE_REMOVED && gpu)result=gpu->GetDeviceRemovedReason();
 fprintf(stderr,"Direct3D could not %s (0x%08lx)\n",what,(unsigned long)result);exit(status);
}
Picture tex(int w,int h,DXGI_FORMAT format,UINT uses,DXGI_FORMAT seen=DXGI_FORMAT_UNKNOWN){
 Picture p;
 CD3D11_TEXTURE2D_DESC d(format,w,h,1,1,uses);
 need(gpu->CreateTexture2D(&d,nullptr,&p.texture),"make a picture",8);
 if(uses&D3D11_BIND_SHADER_RESOURCE){
  CD3D11_SHADER_RESOURCE_VIEW_DESC v(D3D11_SRV_DIMENSION_TEXTURE2D,seen==DXGI_FORMAT_UNKNOWN?format:seen);
  need(gpu->CreateShaderResourceView(p.texture.Get(),&v,&p.in),"read a picture",8);
 }
 if(uses&D3D11_BIND_UNORDERED_ACCESS)need(gpu->CreateUnorderedAccessView(p.texture.Get(),nullptr,&p.out),"write a picture",8);
 if(uses&D3D11_BIND_RENDER_TARGET)need(gpu->CreateRenderTargetView(p.texture.Get(),nullptr,&p.target),"draw on a picture",8);
 if(uses&D3D11_BIND_DEPTH_STENCIL){
  CD3D11_DEPTH_STENCIL_VIEW_DESC v(D3D11_DSV_DIMENSION_TEXTURE2D,DXGI_FORMAT_D32_FLOAT);
  need(gpu->CreateDepthStencilView(p.texture.Get(),&v,&p.depth),"make a depth picture",8);
 }
 return p;
}
ComPtr<ID3DBlob> compiled(const string &text,const char *name,const char *profile){
 ComPtr<ID3DBlob> code,errors;
 auto result=D3DCompile(text.data(),text.size(),"direct3d.shader",nullptr,nullptr,name,profile,
                        D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
 if(FAILED(result)){
  if(errors)fprintf(stderr,"%s\n",(const char *)errors->GetBufferPointer());
  need(result,name,4);
 }
 return code;
}
void connect(){
 ComPtr<IDXGIFactory6> factory;ComPtr<IDXGIAdapter1> card;
 const D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
 // A laptop may start with its slower card.
 if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
  factory->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&card));
 auto result=D3D11CreateDevice(card.Get(),card?D3D_DRIVER_TYPE_UNKNOWN:D3D_DRIVER_TYPE_HARDWARE,nullptr,0,
                               &level,1,D3D11_SDK_VERSION,&gpu,nullptr,&cm);
 need(result,"find a graphics card",2);
 D3D11_FEATURE_DATA_FORMAT_SUPPORT2 half={DXGI_FORMAT_R16G16B16A16_FLOAT,0};
 if(FAILED(gpu->CheckFeatureSupport(D3D11_FEATURE_FORMAT_SUPPORT2,&half,sizeof(half))) ||
    !(half.OutFormatSupport2&D3D11_FORMAT_SUPPORT2_UAV_TYPED_LOAD)){
  fprintf(stderr,"This graphics card cannot blend the film's samples. Use one that supports DirectX 12.\n");exit(2);
 }
}
}
void draw::open(int width,int shadow){
 // Windows would otherwise add a carriage return to every byte that looks like a new line.
 _setmode(_fileno(stdout),_O_BINARY);
 W=width;H=W/2;S=shadow;
 connect();
 const auto text=shaders("direct3d.shader");
 {
  // Compiling takes seconds, so do all nine at once. Leaving this block waits for them.
  vector<future<void>> work;
  auto add=[&](const char *name,const char *profile,auto &to,auto create){
   work.push_back(async(launch::async,[&text,name,profile,&to,create]{
    auto code=compiled(text,name,profile);
    need((gpu.Get()->*create)(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&to),name,5);
   }));
  };
  using Card=ID3D11Device;
  add("occlude","vs_5_0",occlude,&Card::CreateVertexShader);
  add("flat","vs_5_0",flat,&Card::CreateVertexShader);
  add("vert","vs_5_0",vert,&Card::CreateVertexShader);
  add("sky","ps_5_0",sky,&Card::CreatePixelShader);
  add("paint","ps_5_0",paint,&Card::CreatePixelShader);
  add("shine","cs_5_0",shine,&Card::CreateComputeShader);
  add("finish","cs_5_0",finish,&Card::CreateComputeShader);
  add("accumulate","cs_5_0",accumulate,&Card::CreateComputeShader);
  add("grade","cs_5_0",grade,&Card::CreateComputeShader);
 }

 CD3D11_RASTERIZER_DESC r(D3D11_DEFAULT);r.CullMode=D3D11_CULL_NONE;
 need(gpu->CreateRasterizerState(&r,&plain),"set up drawing",5);
 r.SlopeScaledDepthBias=1.25f;r.DepthBiasClamp=.00055f;
 need(gpu->CreateRasterizerState(&r,&biased),"set up shadows",5);
 CD3D11_DEPTH_STENCIL_DESC z(D3D11_DEFAULT);z.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
 need(gpu->CreateDepthStencilState(&z,&solid),"set up depth",5);
 z.DepthEnable=FALSE;
 need(gpu->CreateDepthStencilState(&z,&behind),"set up the sky",5);
 CD3D11_SAMPLER_DESC s(D3D11_DEFAULT);
 ComPtr<ID3D11SamplerState> linear,compare;
 need(gpu->CreateSamplerState(&s,&linear),"set up sampling",5);
 s.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;s.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
 need(gpu->CreateSamplerState(&s,&compare),"set up shadow sampling",5);

 const auto rgba=DXGI_FORMAT_R16G16B16A16_FLOAT;
 const UINT read=D3D11_BIND_SHADER_RESOURCE,write=read|D3D11_BIND_UNORDERED_ACCESS;
 sun=tex(S,S,DXGI_FORMAT_R32_TYPELESS,read|D3D11_BIND_DEPTH_STENCIL,DXGI_FORMAT_R32_FLOAT);
 depths=tex(W,H,DXGI_FORMAT_R32_TYPELESS,read|D3D11_BIND_DEPTH_STENCIL,DXGI_FORMAT_R32_FLOAT);
 hdr=tex(W,H,rgba,read|D3D11_BIND_RENDER_TARGET);
 bloom=tex(W/4,H/4,rgba,write);
 lit=tex(W,H,rgba,write);
 resolved=tex(W,H,rgba,write);
 finished=tex(W,H,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_UNORDERED_ACCESS);
 letters=tex(W,H/4,DXGI_FORMAT_R8_UNORM,read);
 CD3D11_TEXTURE2D_DESC d(DXGI_FORMAT_R8G8B8A8_UNORM,W,H,1,1,0,D3D11_USAGE_STAGING,D3D11_CPU_ACCESS_READ);
 need(gpu->CreateTexture2D(&d,nullptr,&staging),"make room for the finished picture",8);
 CD3D11_QUERY_DESC rate(D3D11_QUERY_TIMESTAMP_DISJOINT),stamp(D3D11_QUERY_TIMESTAMP);
 need(gpu->CreateQuery(&rate,&clockRate),"time the card",8);
 need(gpu->CreateQuery(&stamp,&began),"time the card",8);need(gpu->CreateQuery(&stamp,&ended),"time the card",8);

 ID3D11SamplerState *samplers[]={linear.Get(),compare.Get()};
 cm->PSSetSamplers(0,2,samplers);cm->CSSetSamplers(0,2,samplers);
 cm->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}
void draw::caption(const uint8_t *alpha){
 cm->UpdateSubresource(letters.texture.Get(),0,nullptr,alpha,W,0);
}
double draw::sample(const void *scene,size_t sceneSize,const void *points,size_t pointSize,size_t count,bool last){
 if(!sceneBuffer){
  CD3D11_BUFFER_DESC d(UINT(sceneSize),D3D11_BIND_CONSTANT_BUFFER);
  need(gpu->CreateBuffer(&d,nullptr,&sceneBuffer),"hold the scene",8);
 }
 if(count>room){
  room=count+count/4;pointView.Reset();pointBuffer.Reset();
  CD3D11_BUFFER_DESC d(UINT(room*pointSize),D3D11_BIND_SHADER_RESOURCE,D3D11_USAGE_DEFAULT,0,
                       D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,UINT(pointSize));
  need(gpu->CreateBuffer(&d,nullptr,&pointBuffer),"hold this much scenery",8);
  need(gpu->CreateShaderResourceView(pointBuffer.Get(),nullptr,&pointView),"read the scenery",8);
 }
 cm->UpdateSubresource(sceneBuffer.Get(),0,nullptr,scene,0,0);
 const D3D11_BOX used={0,0,0,UINT(count*pointSize),1,1};
 cm->UpdateSubresource(pointBuffer.Get(),0,&used,points,0,0);
 cm->Begin(clockRate.Get());cm->End(began.Get());

 ID3D11Buffer *constants=sceneBuffer.Get();
 cm->VSSetConstantBuffers(0,1,&constants);cm->PSSetConstantBuffers(0,1,&constants);cm->CSSetConstantBuffers(0,1,&constants);
 cm->VSSetShaderResources(0,1,pointView.GetAddressOf());
 // A picture cannot be read while it is still set up for writing.
 ID3D11ShaderResourceView *none[4]={};ID3D11UnorderedAccessView *nowhere[2]={};
 cm->PSSetShaderResources(0,4,none);
 const D3D11_VIEWPORT sunView={0,0,float(S),float(S),0,1},view={0,0,float(W),float(H),0,1};
 cm->OMSetRenderTargets(0,nullptr,sun.depth.Get());
 cm->ClearDepthStencilView(sun.depth.Get(),D3D11_CLEAR_DEPTH,1,0);
 cm->RSSetViewports(1,&sunView);cm->RSSetState(biased.Get());cm->OMSetDepthStencilState(solid.Get(),0);
 cm->VSSetShader(occlude.Get(),nullptr,0);cm->PSSetShader(nullptr,nullptr,0);
 cm->Draw(UINT(count),0);

 cm->OMSetRenderTargets(1,hdr.target.GetAddressOf(),depths.depth.Get());
 cm->ClearDepthStencilView(depths.depth.Get(),D3D11_CLEAR_DEPTH,1,0);
 cm->RSSetViewports(1,&view);cm->RSSetState(plain.Get());cm->OMSetDepthStencilState(behind.Get(),0);
 cm->VSSetShader(flat.Get(),nullptr,0);cm->PSSetShader(sky.Get(),nullptr,0);
 cm->Draw(3,0);
 cm->OMSetDepthStencilState(solid.Get(),0);
 cm->VSSetShader(vert.Get(),nullptr,0);cm->PSSetShader(paint.Get(),nullptr,0);
 cm->PSSetShaderResources(1,1,sun.in.GetAddressOf());
 cm->Draw(UINT(count),0);
 cm->OMSetRenderTargets(0,nullptr,nullptr);

 auto run=[&](ID3D11ComputeShader *program,Picture *first,Picture *second,Picture &to,int div){
  ID3D11ShaderResourceView *in[3]={depths.in.Get(),first->in.Get(),second?second->in.Get():nullptr};
  ID3D11UnorderedAccessView *out[2]={};out[&to==&finished]=to.out.Get();
  cm->CSSetShader(program,nullptr,0);
  cm->CSSetShaderResources(1,3,in);cm->CSSetUnorderedAccessViews(0,2,out,nullptr);
  cm->Dispatch((W/div+15)/16,(H/div+15)/16,1);
  cm->CSSetShaderResources(0,4,none);cm->CSSetUnorderedAccessViews(0,2,nowhere,nullptr);
 };
 run(shine.Get(),&hdr,nullptr,bloom,4);run(finish.Get(),&hdr,&bloom,lit,1);run(accumulate.Get(),&lit,nullptr,resolved,1);
 if(last)run(grade.Get(),&resolved,&letters,finished,1);

 cm->End(ended.Get());cm->End(clockRate.Get());
 D3D11_QUERY_DATA_TIMESTAMP_DISJOINT rate={};UINT64 from=0,to=0;
 auto wait=[&](ID3D11Query *query,void *data,UINT size){
  HRESULT result;while((result=cm->GetData(query,data,size,0))==S_FALSE)Sleep(0);
  need(result,"finish a frame",9);
 };
 wait(clockRate.Get(),&rate,sizeof(rate));wait(began.Get(),&from,sizeof(from));wait(ended.Get(),&to,sizeof(to));
 return rate.Disjoint?0:double(to-from)/rate.Frequency;
}
void draw::read(uint8_t *rgba){
 cm->CopyResource(staging.Get(),finished.texture.Get());
 D3D11_MAPPED_SUBRESOURCE rows;
 need(cm->Map(staging.Get(),0,D3D11_MAP_READ,0,&rows),"return the finished picture",9);
 for(int y=0;y<H;y++)memcpy(rgba+size_t(y)*W*4,(const uint8_t *)rows.pData+size_t(y)*rows.RowPitch,size_t(W)*4);
 cm->Unmap(staging.Get(),0);
}
