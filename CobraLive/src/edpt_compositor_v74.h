#pragma once
#include <d3d11_4.h>
#include <d3dcompiler.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include "sync100.h"
#include "receiver167.h"
namespace edpt_compositor74 {
using Microsoft::WRL::ComPtr;
struct Info { DWORD pid; LUID luid; uint64_t texture,fence; UINT width,height; };
static_assert(sizeof(Info)==40);
struct Handle { HANDLE h=nullptr; ~Handle(){if(h)CloseHandle(h);} };
inline void log(const char* s){if(auto f=std::fopen("edpt_compositor_v75.log","a")){std::fprintf(f,"%llu %s\n",(unsigned long long)GetTickCount64(),s);std::fclose(f);}}
#include "surface160.h"
struct State {
 Surface160 surface;
 UINT rw=3840,rh=2160;
 unsigned priorPose=0,latePose=0,tracked=0,untracked=0;
 bool identified=false,earlyCamera=false;
 unsigned deferredProof=0,ipcFailed=0,poseFailed=0;
 unsigned held=0,failures=0,partial=0,noPose=0,original=0,interval=0;
 bool emitted=false,freshFrame=false,showStatus=true,statusKey=false;
 // A submitted DXR texture stays valid until explicit shutdown or device reset.
 // Pose validity controls submission only, never the lifetime of this image.
 bool resident194() const {return calibrated && srv.Get()!=nullptr;}
 void decide101(bool ok){
  if(!ok)++failures;
  if(ok)calibrated=true;
  good=resident194();
 }
 void summary101(){
  if(!active)return;
  if(!requested)++noPose;
  if(identified)++tracked;else ++untracked;
  if(!emitted)++original;
  if(skipped&&skipped!=198)++partial;
  if(++interval%120==0 || (GetAsyncKeyState(VK_F11)&0x8000)){
   char msg[384];sprintf_s(msg,"V195 frames=%u applied=%u native=%u held=%u failed=%u noRequest=%u non198=%u noHUD=%u late=%u prev=%u tracked=%u absent=%u deferred=%u ipcFail=%u poseFail=%u",
    interval,applied,original,held,failures,noPose,partial,misses,latePose,priorPose,tracked,untracked,deferredProof,ipcFailed,poseFailed);log(msg);
  }
  report200();emitted=false;
 }

 bool armed=false;
 unsigned applied=0,misses=0;
 ComPtr<ID3D11Texture2D> scene97;
 ComPtr<ID3D11ShaderResourceView> sceneView97;
 UINT sw=0,sh=0;
 bool seen=false,requested=false;
 UINT skipped=0,panelDraws=0;
 Receiver167 receiver;
 ComPtr<ID3D11Buffer> palette;
 bool calibrated=false;
 bool submit(const void* packet,const double* d,const double* rgb){
  if(!armed||requested||!ctx||!local)return false;
  requested=true;
  timing190::stamp(timing190::Capture);
  surface.finish(ctx.Get(),deferred.Get());
  timing190::stamp(timing190::Packed);
  surface.publish(ctx.Get());
  if(!sync100::channel.submit(packet,d,rgb)){surface.link164.Reset();++ipcFailed;decide101(false);return good;}
  auto msg=sync100::channel.data;
  if(msg->status!=5||!receiver.copy(dev.Get(),c4.Get(),local.Get(),msg->frame,msg->request)){
   if(++ipcFailed%60==1)log("V167 GPU return failed");
   receiver={};decide101(false);return false;
  }
  timing190::stamp(timing190::ReturnQueued);
  freshFrame=true;decide101(true);return good;
 }
 void beforeHud(ID3D11DeviceContext* dc,UINT64 vsHash,UINT64 psHash){
  if(!armed||dc!=ctx.Get())return;
  ComPtr<ID3D11RenderTargetView> target;
  dc->OMGetRenderTargets(1,&target,nullptr);
  if(!target)return;
  D3D11_RENDER_TARGET_VIEW_DESC v{};target->GetDesc(&v);
  if(v.Format!=DXGI_FORMAT_R11G11B10_FLOAT||v.ViewDimension!=D3D11_RTV_DIMENSION_TEXTURE2D||v.Texture2D.MipSlice)return;
  ComPtr<ID3D11Resource> res;target->GetResource(&res);
  ComPtr<ID3D11Texture2D> tex;
  if(!res||FAILED(res.As(&tex)))return;
  D3D11_TEXTURE2D_DESC t{};tex->GetDesc(&t);
  if(t.Format!=v.Format||t.SampleDesc.Count!=1||t.ArraySize!=1||t.MipLevels!=1||t.Width<640||t.Height<360)return;
  UINT count=1;D3D11_VIEWPORT vp{};
  dc->RSGetViewports(&count,&vp);
  if(count!=1||vp.TopLeftX!=0||vp.TopLeftY!=0||vp.Width!=t.Width||vp.Height!=t.Height)return;
  seen=true;armed=false;sw=t.Width;sh=t.Height;
  if(!resident194())return;
  timing190::stamp(timing190::HudStart);
  auto c=deferred.Get();c->ClearState();
  auto r=target.Get();c->OMSetRenderTargets(1,&r,nullptr);
  c->OMSetDepthStencilState(depth.Get(),0);c->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
  c->RSSetState(raster.Get());c->RSSetViewports(1,&vp);
  c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(hybrid.Get(),nullptr,0);
  auto cb=palette.Get();c->PSSetConstantBuffers(0,1,&cb);
  ID3D11ShaderResourceView* inputs[]={srv.Get(),sceneView97.Get()};
  c->PSSetShaderResources(0,2,inputs);c->Draw(3,0);
  if(surface.gameZ197 && t.Width==3840 && t.Height==2160){
   ComPtr<ID3D11Resource> res197;surface.gameZ197->GetResource(&res197);
   ComPtr<ID3D11Texture2D> tex197;
   if(SUCCEEDED(res197.As(&tex197))){
    D3D11_TEXTURE2D_DESC desc197{};tex197->GetDesc(&desc197);
    if(desc197.Width==t.Width && desc197.Height==t.Height){
     c->OMSetRenderTargets(0,nullptr,surface.gameZ197.Get());
     c->OMSetDepthStencilState(write197.Get(),0);
     c->PSSetShader(mask197.Get(),nullptr,0);c->Draw(3,0);
    }
   }
  }
  ComPtr<ID3D11CommandList> list;
  if(FAILED(c->FinishCommandList(FALSE,&list)))return;
  dc->ExecuteCommandList(list.Get(),TRUE);
  if(showStatus){
   ComPtr<ID3D11DeviceContext1> ctx1;
   if(SUCCEEDED(dc->QueryInterface(IID_PPV_ARGS(&ctx1)))){
    D3D11_RECT rect{12,12,44,20};
    const float live[4]={.01f,1.f,.04f,1},heldColor[4]={1.f,.35f,.01f,1},partialColor[4]={.4f,.02f,1.f,1};
    const bool gridReady=sync100::channel.data && sync100::channel.data->world!=0;
    ctx1->ClearView(r,!freshFrame?heldColor:(gridReady?live:partialColor),&rect,1);
   }
  }
  // V209: no HUD-light extraction or HUD texture readback.
  timing190::stamp(timing190::Composite);
  emitted=true;
  if(!freshFrame)++held;
  if(auto* msg=sync100::channel.data){if(freshFrame)msg->applied++;msg->skipped=skipped;}
  if(++applied==1||applied%300==0){
   char msg[180];sprintf_s(msg,"V195 preHUD %ux%u DXR=%ux%u VS=%016llX PS=%016llX applied=%u suppressed=%u panelDraws=%u",sw,sh,rw,rh,vsHash,psHash,applied,skipped,panelDraws);log(msg);
  }
 }

 ComPtr<ID3D11Device> dev; ComPtr<ID3D11DeviceContext> ctx, deferred;
 ComPtr<ID3D11DeviceContext4> c4; ComPtr<ID3D11Texture2D> shared,local;
 ComPtr<ID3D11Fence> fence; ComPtr<ID3D11ShaderResourceView> srv;
 ComPtr<ID3D11VertexShader> vs; ComPtr<ID3D11PixelShader> ps, hybrid; ComPtr<ID3D11SamplerState> sampler;
 ComPtr<ID3D11DepthStencilState> write197;
 ComPtr<ID3D11PixelShader> mask197;
 ComPtr<ID3D11RasterizerState> raster; ComPtr<ID3D11DepthStencilState> depth; ComPtr<ID3D11BlendState> blend;
 HANDLE process=nullptr, mutex=nullptr; bool locked=false,good=false,active=false,key=false; ULONGLONG retry=0; UINT64 last=0; unsigned mode=0; ULONGLONG received=0;
 void disconnect(){shared.Reset();local.Reset();fence.Reset();srv.Reset();good=false;last=0;if(process){CloseHandle(process);process=nullptr;}if(locked){ReleaseMutex(mutex);locked=false;}if(mutex){CloseHandle(mutex);mutex=nullptr;}}
 bool init(ID3D11Device* d){
  dev=d;dev->GetImmediateContext(&ctx);if(!ctx||FAILED(ctx.As(&c4))||FAILED(dev->CreateDeferredContext(0,&deferred)))return false;
  static HMODULE lib=LoadLibraryW(L"d3dcompiler_47.dll");if(!lib)return false;
  auto compile=reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(lib,"D3DCompile"));if(!compile)return false;
  D3D11_BUFFER_DESC b{};b.ByteWidth=34*16;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  float neutral[34][4];for(auto& row:neutral)for(auto& x:row)x=1.f;
  D3D11_SUBRESOURCE_DATA initial{neutral,0,0};
  if(FAILED(dev->CreateBuffer(&b,&initial,&palette)))return false;
  const char code[]=R"(cbuffer Calibration:register(b0){float4 gain[34];};
Texture2D<float3> scene97:register(t1); Texture2D tex:register(t0); SamplerState smp:register(s0); struct V{float4 p:SV_Position;float2 uv:TEXCOORD0;}; V vert(uint id:SV_VertexID){V o;o.uv=float2((id<<1)&2,id&2);o.p=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;} float4 pix(V i):SV_Target{return float4(tex.Sample(smp,i.uv).rgb,1);} float4 fullpix(V i):SV_Target{uint w,h;tex.GetDimensions(w,h);uint2 xy=min(uint2(saturate(i.uv)*float2(w,h)),uint2(w-1,h-1));float4 p=tex.Load(int3(xy,0)); float3 t=p.rgb*p.rgb;
 float3 lit=t/max(.045,1-t);
 return float4(lit,1);
}
float maskDepth197(V i):SV_Depth{
 uint2 xy=uint2(i.p.xy);
 // One telemetry lane at most per horizontal pair.
 if((xy.y*3840+xy.x)%31==0)xy.x^=1;
 uint tag=uint(round(tex.Load(int3(xy,0)).a*255));
 if(tag<128)discard;
 return max(1u,tag-128u)*(.1/127.);
})";
  ComPtr<ID3DBlob> vb,pb;if(FAILED(compile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"vert","vs_5_0",0,0,&vb,nullptr))||FAILED(compile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"pix","ps_5_0",0,0,&pb,nullptr)))return false;
  if(FAILED(dev->CreateVertexShader(vb->GetBufferPointer(),vb->GetBufferSize(),nullptr,&vs))||FAILED(dev->CreatePixelShader(pb->GetBufferPointer(),pb->GetBufferSize(),nullptr,&ps)))return false;
  ComPtr<ID3DBlob> hb;if(FAILED(compile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"fullpix","ps_5_0",0,0,&hb,nullptr))||FAILED(dev->CreatePixelShader(hb->GetBufferPointer(),hb->GetBufferSize(),nullptr,&hybrid)))return false;
  ComPtr<ID3DBlob> mb197;
  if(FAILED(compile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"maskDepth197","ps_5_0",0,0,&mb197,nullptr))||FAILED(dev->CreatePixelShader(mb197->GetBufferPointer(),mb197->GetBufferSize(),nullptr,&mask197)))return false;
  D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.ComparisonFunc=D3D11_COMPARISON_NEVER;sd.MaxLOD=D3D11_FLOAT32_MAX;sd.MaxAnisotropy=1;
  D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
  D3D11_DEPTH_STENCIL_DESC dd{};dd.StencilReadMask=dd.StencilWriteMask=0xff;dd.DepthFunc=D3D11_COMPARISON_ALWAYS;dd.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;dd.FrontFace.StencilFunc=dd.BackFace.StencilFunc=D3D11_COMPARISON_ALWAYS;dd.FrontFace.StencilFailOp=dd.FrontFace.StencilDepthFailOp=dd.FrontFace.StencilPassOp=dd.BackFace.StencilFailOp=dd.BackFace.StencilDepthFailOp=dd.BackFace.StencilPassOp=D3D11_STENCIL_OP_KEEP;
  auto z197=dd;z197.DepthEnable=TRUE;z197.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;z197.DepthFunc=D3D11_COMPARISON_GREATER;
  if(FAILED(dev->CreateDepthStencilState(&z197,&write197)))return false;
  D3D11_BLEND_DESC bd{};auto& rt=bd.RenderTarget[0];rt.SrcBlend=rt.SrcBlendAlpha=D3D11_BLEND_ONE;rt.DestBlend=rt.DestBlendAlpha=D3D11_BLEND_ZERO;rt.BlendOp=rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
  return SUCCEEDED(dev->CreateSamplerState(&sd,&sampler))&&SUCCEEDED(dev->CreateRasterizerState(&rd,&raster))&&SUCCEEDED(dev->CreateDepthStencilState(&dd,&depth))&&SUCCEEDED(dev->CreateBlendState(&bd,&blend));
 }
#include "flare200.h"
 bool filter209=true,key209=false;unsigned culled209=0,sprites210=0,atlas210=0,depth210=0;
 bool noFlares195=false,key195=false;
 unsigned hidden195=0;
 void tick(IDXGISwapChain* chain){
  const bool toggle195=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_F8)&0x8000);
  if(active && toggle195 && !key195){
   noFlares195=!noFlares195;
   char line[120];sprintf_s(line,"V195 flare filter=%s previous suppressed=%u",noFlares195?"on":"off",hidden195);
   log(line);hidden195=0;
  }
  key195=toggle195;
  const bool toggle209=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_SHIFT)&0x8000)&&(GetAsyncKeyState('L')&0x8000);
  if(active && toggle209 && !key209)filter209=!filter209;
  if(active && ((toggle209 && !key209) || interval%120==0)){
   char line209[128];sprintf_s(line209,"V210 flare filter=%u skipped=%u sprites=%u atlas=%u depth=%u",unsigned(filter209),culled209,sprites210,atlas210,depth210);log(line209);
  }
  key209=toggle209;
  bool statusDown=(GetAsyncKeyState(VK_F9)&0x8000)!=0 && (GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;
  if(active && statusDown && !statusKey)showStatus=!showStatus;
  statusKey=statusDown;freshFrame=false;
  summary101();
  identified=earlyCamera=false;
  surface.reset();seen=false;requested=false;skipped=0;panelDraws=0;good=false;
  bool down=(GetAsyncKeyState(VK_F11)&0x8000)!=0;
  // Shift+F11 and Ctrl+F11 belong to the legacy geometry probes.
  if(down&&!key&&!(GetAsyncKeyState(VK_SHIFT)&0x8000)&&!(GetAsyncKeyState(VK_CONTROL)&0x8000)){active=!active;noFlares195=false;hidden195=0;calibrated=false;log(active?"V195 ON":"V195 OFF");}
  key=down;
  if(!active){
   surface.hudReady166=false;
   // Stop submissions immediately. Retire shared resources on a later
   // Present if the last D3D11 copy has not signalled its even fence yet.
   if(receiver.pending172())return;
   if(receiver.fence){
    HRESULT reason=dev?dev->GetDeviceRemovedReason():E_FAIL;
    char msg[100];sprintf_s(msg,"V172 OFF retired device=%08X",unsigned(reason));log(msg);
   }
   receiver={};surface.link164.Reset();sync100::channel.close();return;
  }
  ComPtr<ID3D11Device> d;if(FAILED(chain->GetDevice(IID_PPV_ARGS(&d))))return;
  if(dev.Get()!=d.Get()){auto selected=mode;disconnect();*this=State{};mode=selected;active=true;key=down;if(!init(d.Get())){log("device init failed");active=false;dev.Reset();return;}}
  if(!srv){
   D3D11_TEXTURE2D_DESC t{};t.Width=rw;t.Height=rh;t.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
   t.SampleDesc.Count=t.ArraySize=t.MipLevels=1;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
   if(FAILED(dev->CreateTexture2D(&t,nullptr,&local))||FAILED(dev->CreateShaderResourceView(local.Get(),nullptr,&srv)))return;
  }
  armed=true;

 }
};
inline State state;
inline void present(IDXGISwapChain* chain,UINT flags) noexcept {try{
 if(flags&DXGI_PRESENT_TEST)return;
 if(state.armed&&++state.misses%180==1)log("V167 no matching ship HUD target - native frame");
 state.armed=false;
 if(!chain||(flags&DXGI_PRESENT_TEST))return;DXGI_SWAP_CHAIN_DESC d{};if(FAILED(chain->GetDesc(&d))||d.OutputWindow!=GetForegroundWindow()){state.seen=false;return;}state.tick(chain);}catch(...){log("exception");}}
}
