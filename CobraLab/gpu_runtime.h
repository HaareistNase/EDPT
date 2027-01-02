#pragma once
#include <chrono>
#include <vector>
#include <exception>
#include "triangle_material.h"
#include "gpu_draw.h"
#include "nv_fg.h"
#include "gpu_panels.h"
#include "gpu_grid.h"
#include "planet.h"
#include "cockpit_ao.h"
#include "ao_times.h"
#include "feed_generated/aaVS.h"
#include "feed_generated/aaPS.h"
namespace feed {
// One immediate-context producer and one direct queue on the same adapter.
struct Runtime {
 bool optimizeMaterials() const noexcept {
  return true; // Both paths retain the Path77 material cache.
 }
 ComPtr<ID3D11Buffer> viewportCB;
 Timeline sync;
 Stream stream;
 Shared traced;
 bool aa=false,filterPass=false,filtered=false;
 CockpitAO cockpit;
 AOTimes aoTimes;
 bool cockpitApplied=false,wideApplied=false;
 void shadeCockpit(ID3D11Texture2D* ds){
  if(!cockpit.enabled||!full||!grid.count||!ds||cockpitApplied||
     !cockpit.prepare(ds,lights.maps[1].texture.Get(),ridge.texture.Get()))return;
  ComPtr<ID3DDeviceContextState> saved;
  filterPass=true;
  c->SwapDeviceContextState(isolated.Get(),&saved);
  c->ClearState();
  wideApplied=cockpit.mode==2;
  auto* timer=aoTimes.begin(c.Get(),cockpit.mode,onFoot);
  cockpit.draw(c.Get(),aaVS.Get(),viewportCB.Get(),grid.view.Get(),frameWidth,frameHeight,wideApplied);
  if(timer)timer->end(c.Get());
  c->ClearState();
  c->SwapDeviceContextState(saved.Get(),nullptr);
  filterPass=false;cockpitApplied=true;
 }
 ComPtr<ID3D11VertexShader> aaVS;
 ComPtr<ID3D11PixelShader> aaPS;
 ComPtr<ID3D11ShaderResourceView> aaInput;
 Shared albedo,hud,preFlare,glare,sky,cones,headBefore,headAfter,ridge,envBefore,envAfter;
 unsigned lightBits=48;
 bool onFoot=false,hasHeadlight=false,hasEnvironment=false;
 ComPtr<ID3D11RenderTargetView> coneTarget;
 Lighting lights;
 TriangleMaterials tri;
 Renderer renderer;
 NvFG fg;
 IDXGISwapChain* fgChain=nullptr; // borrowed from Output
 bool allowFG=false;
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
 Commands commands[FrameSlots::slots];
 ComPtr<ID3DDeviceContextState> isolated;
 UINT64 done=0;
 UINT pendingVertices=0;
 bool stable=false;
 UINT reusableVertices=0,comparisonDelay=0,denseRun=0;
 // An isolated dense frame skips one probe. Sustained motion backs off.
 void scheduleProbe(bool dense){
  denseRun=dense?std::min(denseRun+1,3u):0;
  comparisonDelay=(1u<<denseRun)-1;
 }
 bool full=false,active=false,materials=false;
 void init(ID3D11Device5* a,ID3D11DeviceContext4* ctx,ID3D12Device5* d,ID3D12CommandQueue* q,ID3DBlob* convert,ID3DBlob* isolate,ID3DBlob* cluster,ID3DBlob* decoder){
  c=ctx;queue=q;full=isolate!=nullptr;
  auto level=a->GetFeatureLevel();
  GPU(a->CreateDeviceContextState(0,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&isolated));
  D3D11_BUFFER_DESC viewportDesc{16,D3D11_USAGE_IMMUTABLE,D3D11_BIND_CONSTANT_BUFFER};
  float extent[4]={float(frameWidth),float(frameHeight)};
  D3D11_SUBRESOURCE_DATA viewportData{extent};
  GPU(a->CreateBuffer(&viewportDesc,&viewportData,&viewportCB));
  // Reserve extra landing-site geometry only on adapters with ample local budget.
  UINT vertexRows=full?4096:4;
  if(full){
   ComPtr<IDXGIDevice> dx;ComPtr<IDXGIAdapter> adapter;ComPtr<IDXGIAdapter3> budget;
   DXGI_QUERY_VIDEO_MEMORY_INFO info{};
   if(SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&dx)))&&SUCCEEDED(dx->GetAdapter(&adapter))&&
      SUCCEEDED(adapter.As(&budget))&&SUCCEEDED(budget->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))&&
      info.Budget>=16ull*1024*1024*1024 && info.Budget>=info.CurrentUsage+10ull*1024*1024*1024)
    vertexRows=EDPT_MAX_ROWS;
  }
  sync.init(a,d);stream.init(a,d,vertexRows,convert);
  albedo.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
  hud.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
  if(full)sky.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET);
  if(full){
   cones.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
   GPU(a->CreateRenderTargetView(cones.texture.Get(),nullptr,&coneTarget));
   envBefore.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   envAfter.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   headBefore.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   ridge.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R8_UNORM,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET);
   headAfter.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   preFlare.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   glare.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
  }
  lights.init(a,d);
  if(full)grid.init(a,lights,cluster,decoder);
  if(full)panels.init(a,preFlare,glare,sky,isolate);
  if(full)planet.init(a,d,panels.planetScratch.Get());
  if(full){
   tri.init(a,d,isolate,vertexRows);
   GPU(a->CreateDeviceContextState(0,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&tri.bakeState));
  }
  D3D12_FEATURE_DATA_FORMAT_SUPPORT support{DXGI_FORMAT_R11G11B10_FLOAT};
  GPU(d->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT,&support,sizeof(support)));
  if(!(support.Support2&D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE))throw std::runtime_error("HDR store unavailable");
  traced.init(a,d,frameWidth,frameHeight,support.Format,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
  renderer.hdr=traced.resource;
  GPU(a->CreateVertexShader(edgeVS,sizeof(edgeVS),nullptr,&aaVS));
  GPU(a->CreatePixelShader(edgePS,sizeof(edgePS),nullptr,&aaPS));
  GPU(a->CreateShaderResourceView(traced.texture.Get(),nullptr,&aaInput));
  renderer.init(d,stream,albedo,hud,preFlare,glare,sky,cones,planet.layer,headBefore,headAfter,ridge,envBefore,envAfter,lights,full,tri);
  for(auto& x:commands){
   GPU(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&x.alloc)));
   GPU(d->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,x.alloc.Get(),nullptr,IID_PPV_ARGS(&x.list)));
   GPU(x.list->Close());
  }
 }
 void retire(UINT index){
  auto& times=renderer.frames;
  const UINT64 target=times.slot[index].ready;
  if(!target)return;
  if(sync.second->GetCompletedValue()<target){
   GPU(sync.second->SetEventOnCompletion(target,nullptr));
  }
  GPU(renderer.device->GetDeviceRemovedReason());
  times.collect(index);
  times.slot[index].ready=0;
 }
 void drain(){
  for(UINT j=0;j<FrameSlots::slots;++j)retire(UINT((done/2+j)%FrameSlots::slots));
  GPU(renderer.device->GetDeviceRemovedReason());
 }
 void begin(){
  if(active)throw std::logic_error("duplicate begin");
  // trace() already queued the wait before copying HDR on this same context.
  wideApplied=cockpitApplied=false;hasEnvironment=hasHeadlight=hasCones=hasFlare=false;planet.begin();
  tri.begin();
  grid.failure=nullptr;grid.failedBatch=0;grid.spots=grid.points=grid.tubes=grid.count=0;stream.count=0;panels.begin();materials=false;active=true;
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
  ComPtr<ID3D11RenderTargetView> target;
  if(aa&&!renderer.nv.running){
   ComPtr<ID3D11Device> device;scene->GetDevice(&device);
   D3D11_RENDER_TARGET_VIEW_DESC desc{};
   desc.Format=DXGI_FORMAT_R11G11B10_FLOAT;desc.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;
   device->CreateRenderTargetView(scene,&desc,&target);
  }
  c->SwapDeviceContextState(isolated.Get(),&saved);
  filtered=target.Get()!=nullptr;
  if(target){
   filterPass=true;
   c->ClearState();
   D3D11_VIEWPORT vp{0,0,float(frameWidth),float(frameHeight),0,1};
   c->RSSetViewports(1,&vp);
   c->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
   c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
   c->VSSetShader(aaVS.Get(),nullptr,0);
   c->PSSetShader(aaPS.Get(),nullptr,0);
   c->PSSetShaderResources(0,1,aaInput.GetAddressOf());
   c->PSSetConstantBuffers(0,1,viewportCB.GetAddressOf());
   c->Draw(3,0);
   c->ClearState();
   filterPass=false;
  }else c->CopyResource(scene,traced.texture.Get());
  c->SwapDeviceContextState(saved.Get(),nullptr);
 }
 // One producer and one recorder. No DX11 calls on the worker. Join before
 // submitting the list, on failure and before any slot or runtime can be reused.
 struct RecordJob {
  Runtime& rt;
  UINT layers;
  PTP_WORK work=nullptr;
  bool threaded=false,reuse=false,partial=false;
  std::exception_ptr failure;
  void render(ID3D12GraphicsCommandList4* l){
   rt.renderer.record(l,rt.stream,layers,reuse,partial);
  }
  void record(){
   auto& ts=rt.renderer.frames;
   ts.current=UINT((rt.done/2)%FrameSlots::slots);
   rt.retire(ts.current);
   LARGE_INTEGER now{};QueryPerformanceCounter(&now);
   ts.begin(rt.stream.count,rt.grid.count,layers,now.QuadPart);
   auto& cmd=rt.commands[ts.current];
   GPU(cmd.alloc->Reset());GPU(cmd.list->Reset(cmd.alloc.Get(),nullptr));
   render(cmd.list.Get());
   GPU(cmd.list->Close());
  }
  static void CALLBACK invoke(PTP_CALLBACK_INSTANCE,void* context,PTP_WORK) noexcept {
   auto& self=*static_cast<RecordJob*>(context);
   // These values are thread local in gpu_feed.h. An arbitrary pool
   // thread otherwise starts with the default 3840 x 2160 dimensions.
   const auto desc=self.rt.renderer.hdr->GetDesc();
   frameWidth=UINT(desc.Width);frameHeight=desc.Height;
   try{self.record();}catch(...){self.failure=std::current_exception();}
  }
  void replaceWithReuse(bool all=true){
   auto& cmd=rt.commands[rt.renderer.frames.current];
   GPU(cmd.list->Reset(cmd.alloc.Get(),nullptr));
   reuse=all;partial=!all;
   if(all)rt.renderer.frames.slot[rt.renderer.frames.current].row.bits|=0x80000000u;
   render(cmd.list.Get());
   GPU(cmd.list->Close());
  }
  void start(){
   work=CreateThreadpoolWork(invoke,this,nullptr);
   threaded=work!=nullptr;
   if(work)SubmitThreadpoolWork(work);
  }
  void wait() noexcept {
   if(work){WaitForThreadpoolWorkCallbacks(work,FALSE);CloseThreadpoolWork(work);work=nullptr;}
  }
  void join(){
   if(!threaded)record();
   wait();
   if(failure)std::rethrow_exception(failure);
  }
  ~RecordJob(){wait();}
 };
 void trace(ID3D11Texture2D* scene,bool beforeHud=false){
  auto& nv=renderer.nv;
  if(nv.selection){
   const UINT m=nvidiaMode();
   const bool rr=nvidiaRR();
   const UINT key=(m||rr||nvidiaFG())?((m?m:1)|(rr?8u:0u)):0;
   if(key!=nv.selection){
    // Retire old descriptor users before releasing their NGX handles.
    c->Flush();drain();
    std::destroy_at(&fg);std::construct_at(&fg);
    std::destroy_at(&nv);std::construct_at(&nv);
   }
  }
  if(!active||!stream.count||(full&&(!materials||(beforeHud?(!panels.effects||hasFlare):panels.next!=4))))throw std::logic_error("incomplete frame");
  ComPtr<ID3DDeviceContextState> prev;
  c->SwapDeviceContextState(isolated.Get(),&prev);
  c->CSSetConstantBuffers(3,1,viewportCB.GetAddressOf());
  const bool ground=planet.terrainReady&&planet.ready;
  // Keep the existing terrain bounce path for ships above resolved ground.
  if(ground&&!onFoot)hasEnvironment=false;
  RecordJob job{*this,UINT(cockpitApplied)<<9|UINT(onFoot)<<8|UINT(ground)<<6|UINT(hasFlare)|UINT(hasCones)<<1|UINT(planet.ready)<<2|UINT(hasHeadlight)<<3|UINT(hasEnvironment)<<7|lightBits};
  // The retired sample is a scheduling hint only. Never reuse from it.

  const bool eligible=stream.checked&&stream.count==reusableVertices;
  UINT checks=UINT(bool(stream.checked))|UINT(eligible)*2|UINT(comparisonDelay!=0)*4|UINT(pendingVertices!=0)*8;
  int retiredRows=-1,currentRows=-1;
  UINT witness=0,bins=0;
  // A retired result only predicts whether a blocking read may pay off.
  const UINT rowCount=(stream.count/3+4095)/4096;
  auto sparse=[&](UINT rows){return rows<=rowCount/4;};
  if(!eligible){pendingVertices=0;stable=false;}
  if(eligible&&pendingVertices){
   UINT old=~0u;
   if(pendingVertices!=stream.count)pendingVertices=0;
   else if(stream.identical(c.Get(),old)){stable=true;pendingVertices=0;scheduleProbe(false);}
   else if(old!=~0u){pendingVertices=0;stable=sparse(old);scheduleProbe(!stable);}
   if(old!=~0u){retiredRows=int(old);witness=stream.witness;bins=stream.dirtyBins;}
  }
  const bool compare=eligible&&!comparisonDelay&&!pendingVertices;
  reusableVertices=0;
  if(comparisonDelay)--comparisonDelay;
  // A speculative command list may be discarded after geometry comparison.
  // Never advance NGX history on a discarded list.
  bool defer=compare&&(nvidiaMode()||nvidiaRR()||nvidiaFG());
  if(!defer)job.start();
  if(full)grid.publish(c.Get(),(lightBits&32)!=0&&!hasEnvironment);
  if(full&&!beforeHud)panels.publish(c.Get());
  ID3D11ShaderResourceView* lens=full&&grid.count?grid.view.Get():nullptr;
  c->CSSetShaderResources(11,1,&lens);
  if(full)c->CSSetUnorderedAccessViews(3,1,tri.coords.GetAddressOf(),nullptr);
  stream.publish(c.Get(),compare,full&&optimizeMaterials()?&tri.ranges:nullptr);
  ID3D11UnorderedAccessView* clearUV=nullptr;c->CSSetUnorderedAccessViews(3,1,&clearUV,nullptr);
  lens=nullptr;
  c->CSSetShaderResources(11,1,&lens);
  c->SwapDeviceContextState(prev.Get(),nullptr);
  GPU(c->Signal(sync.first.Get(),done+1));c->Flush();
  if(!defer)job.join();
  // Only a successful Map of this submission can elide BLAS and TLAS.
  if(compare){
   UINT dirty=~0u;
   if(stream.identical(c.Get(),dirty,stable)){
    if(defer)job.reuse=true;else job.replaceWithReuse();
    stable=true;scheduleProbe(false);
   }else{
    stable=false;
    if(dirty==~0u)pendingVertices=stream.count;
    else if(sparse(dirty)){
     // Only current, successfully mapped bits can skip a block.
     std::fill_n(renderer.dirty,std::size(renderer.dirty),false);
     for(UINT i=0;i<rowCount;++i)
      if(stream.dirtyRow[i])renderer.dirty[i/Renderer::rowsPerBlock]=true;
     // If every active BLAS changed the recorded full rebuild is already correct.
     const UINT blocks=(stream.count+Renderer::block-1)/Renderer::block;
     if(!std::all_of(renderer.dirty,renderer.dirty+blocks,[](bool changed){return changed;}))
      {if(defer)job.partial=true;else job.replaceWithReuse(false);}
     stable=true;scheduleProbe(false);
    }else scheduleProbe(true);
   }
   if(dirty!=~0u){currentRows=int(dirty);witness=stream.witness;bins=stream.dirtyBins;}
  }
  if(defer)job.join();
  auto& times=renderer.frames;
  auto& l=commands[times.current].list;
  auto& sample=times.slot[times.current];
  if(sample.pending){
   sample.row.rebuilt=renderer.rebuilt;sample.row.blocks=renderer.top.Inputs.NumDescs;
   sample.row.checks=checks|UINT(compare)*16;
   sample.row.retired=retiredRows;sample.row.current=currentRows;
   sample.row.witness=witness;sample.row.bins=bins;
  }
  GPU(queue->Wait(sync.second.Get(),done+1));
  ID3D12CommandList* list=l.Get();queue->ExecuteCommandLists(1,&list);
  // Finish reading shared HDR before releasing it to the native post chain.
  if(allowFG&&fgChain&&nv.running){
   filterPass=true;
   fg.submit(fgChain,c.Get(),queue.Get(),nv.tex[1].Get(),nv.tex[2].Get(),
             nv.reset,1870.615f*frameHeight/2160.f,traced.resource.Get());
   filterPass=false;
  }
  GPU(queue->Signal(sync.second.Get(),done+2));done+=2;active=false;
  // Native post processing waits only for the scene, never for interpolation.
  fg.dispatch(queue.Get());
  times.slot[times.current].ready=done;
  reusableVertices=stream.count;
  // The next producer signal follows this copy on the immediate context.
  GPU(c->Wait(sync.first.Get(),done));
  copyHDR(scene);
 }
};
}
