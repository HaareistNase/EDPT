#pragma once
#include <chrono>
#include "triangle_material.h"
#include "gpu_draw.h"
#include "gpu_panels.h"
#include "gpu_grid.h"
#include "planet.h"
namespace feed {
// One immediate-context producer and one direct queue on the same adapter.
struct Runtime {
 ComPtr<ID3D11Buffer> viewportCB;
 Timeline sync;
 Stream stream;
 Shared traced;
 Shared albedo,hud,preFlare,glare,sky,cones;
 ComPtr<ID3D11RenderTargetView> coneTarget;
 Lighting lights;
 TriangleMaterials tri;
 Renderer renderer;
 Panels panels;
 PlanetLayer planet;
 bool hasCones=false,hasFlare=false;
 Grid grid;
 ComPtr<ID3D11DeviceContext4> c;
 ComPtr<ID3D12CommandQueue> queue;
 struct Commands {
  ComPtr<ID3D12CommandAllocator> alloc;
  ComPtr<ID3D12GraphicsCommandList4> list;
 };
 Commands commands[FrameTimes::slots];
 ComPtr<ID3DDeviceContextState> isolated;
 UINT64 done=0;
 bool full=false,active=false,materials=false;
 void init(ID3D11Device5* a,ID3D11DeviceContext4* ctx,ID3D12Device5* d,ID3D12CommandQueue* q,ID3DBlob* convert,ID3DBlob* isolate,ID3DBlob* cluster,ID3DBlob* decoder){
  c=ctx;queue=q;full=isolate!=nullptr;
  auto level=a->GetFeatureLevel();
  GPU(a->CreateDeviceContextState(0,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&isolated));
  D3D11_BUFFER_DESC viewportDesc{16,D3D11_USAGE_IMMUTABLE,D3D11_BIND_CONSTANT_BUFFER};
  float extent[4]={float(frameWidth),float(frameHeight)};
  D3D11_SUBRESOURCE_DATA viewportData{extent};
  GPU(a->CreateBuffer(&viewportDesc,&viewportData,&viewportCB));
  sync.init(a,d);stream.init(a,d,full?4096:4,convert);
  albedo.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
  hud.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
  if(full)sky.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
  if(full){
   cones.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
   GPU(a->CreateRenderTargetView(cones.texture.Get(),nullptr,&coneTarget));
   preFlare.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   glare.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
  }
  lights.init(a,d);
  if(full)grid.init(a,lights,cluster,decoder);
  if(full)panels.init(a,preFlare,glare,sky,isolate);
  if(full)planet.init(a,d,panels.fallbackSky.Get());
  if(full)tri.init(a,d,isolate);
  D3D12_FEATURE_DATA_FORMAT_SUPPORT support{DXGI_FORMAT_R11G11B10_FLOAT};
  GPU(d->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT,&support,sizeof(support)));
  if(!(support.Support2&D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE))throw std::runtime_error("HDR store unavailable");
  traced.init(a,d,frameWidth,frameHeight,support.Format,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
  renderer.hdr=traced.resource;
  renderer.times.init(d,q);
  renderer.init(d,stream,albedo,hud,preFlare,glare,sky,cones,planet.layer,lights,full,tri);
  for(auto& x:commands){
   GPU(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&x.alloc)));
   GPU(d->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,x.alloc.Get(),nullptr,IID_PPV_ARGS(&x.list)));
   GPU(x.list->Close());
  }
 }
 void retire(UINT index){
  auto& times=renderer.times;
  const UINT64 target=times.slot[index].ready;
  if(!target)return;
  if(sync.second->GetCompletedValue()<target){
   using Clock=std::chrono::steady_clock;
   const auto before=Clock::now();
   GPU(sync.second->SetEventOnCompletion(target,nullptr));
   times.wait=std::chrono::duration<double,std::milli>(Clock::now()-before).count();
  }
  GPU(renderer.device->GetDeviceRemovedReason());
  times.collect(index);
 }
 void drain(){
  // After explicit drains, keep the newest valid GPU sample.
  for(UINT j=0;j<FrameTimes::slots;++j)retire(UINT((done/2+j)%FrameTimes::slots));
  GPU(renderer.device->GetDeviceRemovedReason());
 }
 void begin(){
  if(active)throw std::logic_error("duplicate begin");
  // trace() already queued the wait before copying HDR on this same context.
  hasCones=hasFlare=false;planet.begin();
  tri.begin();if(full){UINT zero[4]{};c->ClearUnorderedAccessViewUint(tri.links.Get(),zero);}
  grid.failure=nullptr;grid.failedBatch=0;grid.spots=grid.points=grid.tubes=grid.count=0;stream.count=0;stream.spans.clear();panels.begin();materials=false;active=true;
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
 void copyHDR(ID3D11Texture2D* scene){
  // The scene is still bound as an RTV at the first panel, as an SRV at Bloom.
  ComPtr<ID3DDeviceContextState> saved;
  c->SwapDeviceContextState(isolated.Get(),&saved);
  c->CopyResource(scene,traced.texture.Get());
  c->SwapDeviceContextState(saved.Get(),nullptr);
 }
 void trace(ID3D11Texture2D* scene,bool beforeHud=false){
  if(!active||!stream.count||(full&&(!materials||(beforeHud?(!panels.effects||hasFlare):panels.next!=4))))throw std::logic_error("incomplete frame");
  ComPtr<ID3DDeviceContextState> prev;
  c->SwapDeviceContextState(isolated.Get(),&prev);
  c->CSSetConstantBuffers(3,1,viewportCB.GetAddressOf());
  if(full)grid.publish(c.Get());
  if(full&&!beforeHud)panels.publish(c.Get());
  ID3D11ShaderResourceView* lens=full&&grid.count?grid.view.Get():nullptr;
  c->CSSetShaderResources(11,1,&lens);
  if(full)c->CSSetUnorderedAccessViews(3,1,tri.coords.GetAddressOf(),nullptr);
  stream.publish(c.Get());
  ID3D11UnorderedAccessView* clearUV=nullptr;c->CSSetUnorderedAccessViews(3,1,&clearUV,nullptr);
  lens=nullptr;
  c->CSSetShaderResources(11,1,&lens);
  c->SwapDeviceContextState(prev.Get(),nullptr);
  GPU(c->Signal(sync.first.Get(),done+1));c->Flush();
  // D3D11 and D3D12 still serialize shared textures through the timeline.
  // Only CPU command recording overlaps the preceding GPU submission.
  auto& times=renderer.times;
  times.current=UINT((done/2)%FrameTimes::slots);
  times.wait=0;
  retire(times.current);
  auto& alloc=commands[times.current].alloc;
  auto& l=commands[times.current].list;
  GPU(alloc->Reset());GPU(l->Reset(alloc.Get(),nullptr));
  times.stamp(l.Get(),7);
  renderer.record(l.Get(),stream,UINT(hasFlare)|UINT(hasCones)<<1|UINT(planet.ready)<<2);GPU(l->Close());
  GPU(queue->Wait(sync.second.Get(),done+1));
  ID3D12CommandList* list=l.Get();queue->ExecuteCommandLists(1,&list);
  GPU(queue->Signal(sync.second.Get(),done+2));done+=2;active=false;
  times.slot[times.current].ready=done;times.submitted=done/2;
  // The next producer signal follows this copy on the immediate context.
  GPU(c->Wait(sync.first.Get(),done));
  copyHDR(scene);
 }
};
}
