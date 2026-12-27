#pragma once
#include <chrono>
#include "gpu_draw.h"
#include "gpu_panels.h"
#include "gpu_grid.h"
namespace feed {
// One immediate-context producer and one direct queue on the same adapter.
struct Runtime {
 Timeline sync;
 Stream stream;
 Shared albedo,hud,glare,sky;
 Lighting lights;
 Renderer renderer;
 Panels panels;
 Grid grid;
 ComPtr<ID3D11DeviceContext4> c;
 ComPtr<ID3D12CommandQueue> queue;
 ComPtr<ID3D12CommandAllocator> alloc;
 ComPtr<ID3D12GraphicsCommandList4> l;
 ComPtr<ID3DDeviceContextState> isolated;
 UINT64 done=0;
 bool full=false,active=false,materials=false;
 void init(ID3D11Device5* a,ID3D11DeviceContext4* ctx,ID3D12Device5* d,ID3D12CommandQueue* q,ID3DBlob* convert,ID3DBlob* isolate,ID3DBlob* cluster,ID3DBlob* decoder){
  c=ctx;queue=q;full=isolate!=nullptr;
  auto level=a->GetFeatureLevel();
  GPU(a->CreateDeviceContextState(0,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&isolated));
  sync.init(a,d);stream.init(a,d,full?4096:4,convert);
  albedo.init(a,d,3840,2160,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
  hud.init(a,d,3840,2160,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
  if(full)sky.init(a,d,3840,2160,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
  if(full)glare.init(a,d,3840,2160,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
  lights.init(a,d);
  if(full)grid.init(a,lights,cluster,decoder);
  if(full)panels.init(a,hud,glare,sky,isolate);
  renderer.times.init(d,q);
  renderer.init(d,stream,albedo,hud,glare,sky,lights,full);
  GPU(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&alloc)));
  GPU(d->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,alloc.Get(),nullptr,IID_PPV_ARGS(&l)));
  GPU(l->Close());
 }
 void drain(){
  if(done&&sync.second->GetCompletedValue()<done)GPU(sync.second->SetEventOnCompletion(done,nullptr));
  GPU(renderer.device->GetDeviceRemovedReason());
 }
 void begin(){
  if(active)throw std::logic_error("duplicate begin");
  if(done)GPU(c->Wait(sync.first.Get(),done));
  grid.count=0;stream.count=0;stream.spans.clear();panels.begin();materials=false;active=true;
 }
 void inputs(ID3D11Texture2D* base,const std::array<ComPtr<ID3D11Texture2D>,3>& maps){
  if(!active||materials)throw std::logic_error("material order");
  for(int j=0;j<4;j++){
   auto src=j==3?base:maps[j].Get();
   auto dst=j==3?albedo.texture.Get():lights.maps[j].texture.Get();
   if(!src)throw std::invalid_argument("missing map");
   D3D11_TEXTURE2D_DESC x,y;src->GetDesc(&x);dst->GetDesc(&y);
   bool compatible=x.Format==y.Format||
    (x.Format==DXGI_FORMAT_R8G8B8A8_TYPELESS&&y.Format==DXGI_FORMAT_R8G8B8A8_UNORM)||
    (x.Format==DXGI_FORMAT_R10G10B10A2_TYPELESS&&y.Format==DXGI_FORMAT_R10G10B10A2_UNORM);
   if(x.Width!=y.Width||x.Height!=y.Height||!compatible||x.ArraySize!=1||x.MipLevels!=1||x.SampleDesc.Count!=1)
    throw std::invalid_argument("map layout");
   c->CopyResource(dst,src);
  }
  materials=true;
 }
 template<class Inspect> HRESULT present(IDXGISwapChain3* swap,Inspect inspect,UINT interval=0,UINT flags=0){
  if(!active||!stream.count||(full&&(!materials||panels.next!=4)))throw std::logic_error("incomplete frame");
  ComPtr<ID3D12Resource> target;GPU(swap->GetBuffer(swap->GetCurrentBackBufferIndex(),IID_PPV_ARGS(&target)));
  auto desc=target->GetDesc();
  if(desc.Width!=3840||desc.Height!=2160||desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM)throw std::invalid_argument("target");
  ComPtr<ID3DDeviceContextState> prev;
  c->SwapDeviceContextState(isolated.Get(),&prev);
  if(full)grid.publish(c.Get());
  if(full)panels.publish(c.Get());
  ID3D11ShaderResourceView* lens=full&&grid.count?grid.view.Get():nullptr;
  c->CSSetShaderResources(11,1,&lens);
  stream.publish(c.Get());
  lens=nullptr;
  c->CSSetShaderResources(11,1,&lens);
  c->SwapDeviceContextState(prev.Get(),nullptr);
  GPU(c->Signal(sync.first.Get(),done+1));c->Flush();
  using Clock=std::chrono::steady_clock;
  auto t=Clock::now();
  drain();
  renderer.times.wait=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
  if(done)renderer.times.collect();
  GPU(alloc->Reset());GPU(l->Reset(alloc.Get(),nullptr));
  renderer.record(l.Get(),stream,target.Get());GPU(l->Close());
  GPU(queue->Wait(sync.second.Get(),done+1));
  ID3D12CommandList* list=l.Get();queue->ExecuteCommandLists(1,&list);
  GPU(queue->Signal(sync.second.Get(),done+2));done+=2;active=false;
  inspect();
  t=Clock::now();
  HRESULT hr=swap->Present(interval,flags);
  renderer.times.present=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
  return hr;
 }
};
}
