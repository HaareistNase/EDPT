#pragma once
#include <atomic>
#include "nv_eval.h"
#include "feed_generated/nv.h"
#include "feed_generated/nvfoot.h"
#include "feed_generated/nvflow.h"
unsigned nvidiaMode() noexcept;
bool nvidiaRR() noexcept;
bool nvidiaFG() noexcept;
inline std::atomic<const char*> nvMessage{"NVIDIA aus"};
inline const char* nvidiaStatus() noexcept{return nvMessage.load();}
namespace feed {
struct NvTrace {
 ComPtr<ID3D12Resource> tex[9];
 ComPtr<ID3D12PipelineState> standard,foot,flow;
 NvEval ngx;
 UINT selection=0,prevLayers=0;
 bool running=false,history=false,reset=true,ready=false,onlyFG=false;
 ULONGLONG stamp=0;
 bool setup(ID3D12Device* d,ID3D12RootSignature* root,ID3D12DescriptorHeap* heap,UINT mode,bool rr){
  if(!ngx.init(d,mode,rr))return false;
  auto make=[&](auto& code,auto& target){
   D3D12_COMPUTE_PIPELINE_STATE_DESC p{root,{code,sizeof(code)}};
   return SUCCEEDED(d->CreateComputePipelineState(&p,IID_PPV_ARGS(&target)));
  };
  if(!make(nvShader,standard)||!make(nvFootShader,foot)||!make(nvFlowShader,flow))return ngx.fail("NVIDIA shader unavailable");
  D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;
  D3D12_RESOURCE_DESC t{};t.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  t.DepthOrArraySize=t.MipLevels=t.SampleDesc.Count=1;t.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  auto rgba=DXGI_FORMAT_R16G16B16A16_FLOAT;
  DXGI_FORMAT fmt[]={rgba,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R16G16_FLOAT,rgba,rgba,rgba,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R32_UINT,DXGI_FORMAT_R32_UINT};
  auto cpu=heap->GetCPUDescriptorHandleForHeapStart();
  auto step=d->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
  cpu.ptr+=21*step;
  for(UINT i=0;i<9;i++){
   bool dummy=!rr&&i>=3&&i<=6;
   t.Width=dummy?1:ngx.w;t.Height=dummy?1:ngx.h;t.Format=fmt[i];
   if(FAILED(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&t,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&tex[i]))))return ngx.fail("NVIDIA allocation failed");
   d->CreateUnorderedAccessView(tex[i].Get(),nullptr,nullptr,cpu);cpu.ptr+=step;
  }
  return true;
 }
 bool begin(ID3D12Device* d,ID3D12RootSignature* root,ID3D12DescriptorHeap* heap,UINT layers){
  running=false;
  UINT mode=nvidiaMode();bool rr=nvidiaRR();
  onlyFG=!mode&&!rr&&nvidiaFG();
  if(!mode&&!rr&&!onlyFG){history=false;nvMessage="NVIDIA aus";return false;}
  if(!mode)mode=1;
  UINT key=mode|(rr?8:0);
  if(!selection){
   selection=key;
   ready=setup(d,root,heap,mode,rr);
  }
  if(key!=selection||!ready||ngx.failed){
   history=false;nvMessage=key!=selection?"Moduswechsel: Spiel neu starten":ngx.status;return false;
  }
  auto now=GetTickCount64();
  reset=!history||now-stamp>250||((layers^prevLayers)&(256|64|512));
  stamp=now;prevLayers=layers;
  return true;
 }
 template<class Barrier>
 bool render(ID3D12GraphicsCommandList4* l,UINT layers,ID3D12Resource* hdr,Barrier transition){
  UINT args[]={layers,ngx.w,ngx.h,UINT(ngx.rr),UINT(reset),UINT(onlyFG)};
  l->SetComputeRoot32BitConstants(3,6,args,0);
  l->SetPipelineState((layers&256)?foot.Get():standard.Get());
  l->Dispatch((ngx.w+7)/8,(ngx.h+7)/8,1);
  D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
  l->ResourceBarrier(1,&b);
  l->SetPipelineState(flow.Get());
  l->Dispatch((ngx.w+63)/64,(ngx.h+63)/64,1);
  l->ResourceBarrier(1,&b);
  constexpr auto u=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
  constexpr auto r=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
  transition(tex[7].Get(),u,D3D12_RESOURCE_STATE_COPY_SOURCE);
  transition(tex[8].Get(),u,D3D12_RESOURCE_STATE_COPY_DEST);
  l->CopyResource(tex[8].Get(),tex[7].Get());
  transition(tex[7].Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,u);
  transition(tex[8].Get(),D3D12_RESOURCE_STATE_COPY_DEST,u);
  ID3D12Resource* inputs[7]{};
  UINT count=ngx.rr?7:3;
  for(UINT i=0;i<count;i++){inputs[i]=tex[i].Get();transition(inputs[i],u,r);}
  running=onlyFG||ngx.eval(l,inputs,hdr,0,0,reset);
  for(UINT i=0;i<count;i++)transition(inputs[i],r,u);
  l->ResourceBarrier(1,&b);
  history=running;
  nvMessage=onlyFG?"FG guides":ngx.status;
  return running;
 }
};
}
