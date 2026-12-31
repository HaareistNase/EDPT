#pragma once
#include <chrono>
#include <vector>
#include <exception>
#include "triangle_material.h"
#include "gpu_draw.h"
#include "gpu_panels.h"
#include "gpu_grid.h"
#include "planet.h"
  #include "pipeline_probe.h"
#include "hdr_pair.h"
namespace feed {
// One immediate-context producer and one direct queue on the same adapter.
struct Runtime {
  PipelineProbe probe;
 bool optimizeMaterials() const noexcept {
  return true; // Both paths retain the Path77 material cache.
 }
  struct DrawRange {UINT end,draw,kind,vsTag,psTag;};
  std::vector<DrawRange> spans;
  HdrPair pair;
 ComPtr<ID3D11Buffer> viewportCB;
 Timeline sync;
 Stream stream;
 Shared traced;
 Shared albedo,hud,preFlare,glare,sky,cones,headBefore,headAfter;
 unsigned lightBits=48;
 bool hasHeadlight=false;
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
 UINT pendingVertices=0;
 bool stable=false;
 UINT reusableVertices=0,comparisonDelay=0;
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
  if(full)sky.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET);
  if(full){
   cones.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
   GPU(a->CreateRenderTargetView(cones.texture.Get(),nullptr,&coneTarget));
   headBefore.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   headAfter.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   preFlare.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
   glare.init(a,d,frameWidth,frameHeight,DXGI_FORMAT_R11G11B10_FLOAT,D3D11_BIND_SHADER_RESOURCE);
  }
  lights.init(a,d);
  if(full)grid.init(a,lights,cluster,decoder);
  if(full)panels.init(a,preFlare,glare,sky,isolate);
  if(full)planet.init(a,d,panels.planetScratch.Get());
  if(full){
   tri.init(a,d,isolate);
   GPU(a->CreateDeviceContextState(0,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&tri.bakeState));
  }
  D3D12_FEATURE_DATA_FORMAT_SUPPORT support{DXGI_FORMAT_R11G11B10_FLOAT};
  GPU(d->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT,&support,sizeof(support)));
  if(!(support.Support2&D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE))throw std::runtime_error("HDR store unavailable");
  traced.init(a,d,frameWidth,frameHeight,support.Format,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
  renderer.hdr=traced.resource;
  renderer.init(d,stream,albedo,hud,preFlare,glare,sky,cones,planet.layer,headBefore,headAfter,lights,full,tri);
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
   GPU(sync.second->SetEventOnCompletion(target,nullptr));
  }
  GPU(renderer.device->GetDeviceRemovedReason());
  if(pair.owner==int(index)){
   int diff=pair.compare();
   auto& row=probe.rows[pair.row];
   if(row.at==pair.key)row.different=diff;
   if(pair.row>=PipelineProbe::capacity-PipelineProbe::blockSize||!probe.target)pair.staging.Reset();
  }
  times.collect(index);
  times.slot[index].ready=0;
 }
 void drain(){
  // After explicit drains, keep the newest valid GPU sample.
  for(UINT j=0;j<FrameTimes::slots;++j)retire(UINT((done/2+j)%FrameTimes::slots));
  GPU(renderer.device->GetDeviceRemovedReason());
 }
 void begin(){
  if(active)throw std::logic_error("duplicate begin");
  // trace() already queued the wait before copying HDR on this same context.
  probe.mark(PipelineProbe::geometry);
  hasHeadlight=hasCones=hasFlare=false;planet.begin();
  tri.begin();
  grid.failure=nullptr;grid.failedBatch=0;grid.spots=grid.points=grid.tubes=grid.count=0;stream.count=0;spans.clear();panels.begin();materials=false;active=true;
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
 // One producer and one recorder. No DX11 calls on the worker. Join before
 // submitting the list, on failure and before any slot or runtime can be reused.
 struct RecordJob {
  Runtime& rt;
  UINT layers,lights;
  long long qpc;
  PTP_WORK work=nullptr;
  bool threaded=false,reuse=false,paired=false,baseline=false;

  void render(ID3D12GraphicsCommandList4* l){
   rt.renderer.record(l,rt.stream,layers,reuse,baseline);
  }
  long long retireTicks=0,recordTicks=0;
  std::exception_ptr failure;
  void record(){
   auto& ts=rt.renderer.times;

   ts.current=UINT((rt.done/2)%FrameTimes::slots);
   auto start=qpc?PipelineProbe::now():0;
   rt.retire(ts.current);
   auto middle=qpc?PipelineProbe::now():0;
   auto& cmd=rt.commands[ts.current];
   GPU(cmd.alloc->Reset());GPU(cmd.list->Reset(cmd.alloc.Get(),nullptr));
   // Validate the selected material path against its own fresh AS.
   // Both use this one set of captured inputs and the same feature flags.
   auto& pair=rt.pair;
   bool check=rt.probe.active&&!rt.probe.native&&rt.probe.count%PipelineProbe::blockSize==0;
   if(check){
    rt.probe.active->different=-2;
    check=pair.init(rt.renderer.device.Get(),rt.renderer.hdr.Get());
   }
   if(check){
    render(cmd.list.Get());
    pair.copy(cmd.list.Get(),rt.renderer.hdr.Get(),0);
   }
   ts.begin(rt.stream.count,lights,rt.lightBits,qpc);
   render(cmd.list.Get());
   if(check){
    pair.copy(cmd.list.Get(),rt.renderer.hdr.Get(),1);
    paired=true;pair.owner=int(ts.current);pair.row=rt.probe.count;pair.key=qpc;
   }
   GPU(cmd.list->Close());
   if(qpc){retireTicks=middle-start;recordTicks=PipelineProbe::now()-middle;}
  }
  static void CALLBACK invoke(PTP_CALLBACK_INSTANCE,void* context,PTP_WORK) noexcept {
   auto& self=*static_cast<RecordJob*>(context);
   try{self.record();}catch(...){self.failure=std::current_exception();}
  }
  void replaceWithReuse(){
   auto& cmd=rt.commands[rt.renderer.times.current];
   GPU(cmd.list->Reset(cmd.alloc.Get(),nullptr));
   reuse=true;
   render(cmd.list.Get());
   if(paired){
    // Validate the previous AS against a fresh build of the same capture.
    rt.pair.copy(cmd.list.Get(),rt.renderer.hdr.Get(),0);
    reuse=false;
    render(cmd.list.Get());
    rt.pair.copy(cmd.list.Get(),rt.renderer.hdr.Get(),1);
   }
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
  if(!active||!stream.count||(full&&(!materials||(beforeHud?(!panels.effects||hasFlare):panels.next!=4))))throw std::logic_error("incomplete frame");
  ComPtr<ID3DDeviceContextState> prev;
  c->SwapDeviceContextState(isolated.Get(),&prev);
  c->CSSetConstantBuffers(3,1,viewportCB.GetAddressOf());
  const bool ground=planet.terrainReady&&planet.ready;
  RecordJob job{*this,UINT(ground)<<6|UINT(hasFlare)|UINT(hasCones)<<1|UINT(planet.ready)<<2|UINT(hasHeadlight)<<3|lightBits,
                grid.count,probe.active?probe.active->at:0};
  // The retired sample is a scheduling hint only. Never reuse from it.
  const bool adaptive=true; // Same exact reuse policy on both sides.
  const bool eligible=stream.checked&&stream.count==reusableVertices;
  if(!adaptive||!eligible){pendingVertices=0;stable=false;}
  if(adaptive&&eligible&&pendingVertices){
   UINT old=~0u;
   if(pendingVertices!=stream.count)pendingVertices=0;
   else if(stream.identical(c.Get(),old)){stable=true;pendingVertices=0;}
   else if(old!=~0u){pendingVertices=0;comparisonDelay=31;}
  }
  const bool checkFrame=probe.active&&!probe.native&&probe.count%PipelineProbe::blockSize==0;
  if(adaptive&&checkFrame){pendingVertices=0;comparisonDelay=0;}
  const bool compare=eligible&&!comparisonDelay&&!pendingVertices
      &&(adaptive||!checkFrame)
      &&(adaptive||sync.second->GetCompletedValue()==done);
  if(probe.active){
   probe.active->ground=ground;
   probe.active->reason=!stream.checked?1:!eligible?2:pendingVertices?3:comparisonDelay?4:5;
  }
  reusableVertices=0;
  if(comparisonDelay)--comparisonDelay;
  job.baseline=probe.active && probe.active->path==77;
  job.start();
  probe.mark(PipelineProbe::grid);
  if(full)grid.publish(c.Get(),(lightBits&32)!=0);
  probe.mark(PipelineProbe::panels);
  if(full&&!beforeHud)panels.publish(c.Get());
  probe.mark(PipelineProbe::stream);
  ID3D11ShaderResourceView* lens=full&&grid.count?grid.view.Get():nullptr;
  c->CSSetShaderResources(11,1,&lens);
  if(full)c->CSSetUnorderedAccessViews(3,1,tri.coords.GetAddressOf(),nullptr);
  stream.publish(c.Get(),compare,full&&optimizeMaterials()?&tri.ranges:nullptr);
  ID3D11UnorderedAccessView* clearUV=nullptr;c->CSSetUnorderedAccessViews(3,1,&clearUV,nullptr);
  lens=nullptr;
  c->CSSetShaderResources(11,1,&lens);
  c->SwapDeviceContextState(prev.Get(),nullptr);
  auto sample=probe.active;
  probe.mark(PipelineProbe::signal);
  long long t=0;
  if(sample){sample->bits=lightBits;sample->vertices=stream.count;sample->lights=grid.count;t=PipelineProbe::now();}
  auto split=[&](UINT i){if(sample){auto n=PipelineProbe::now();sample->cpu[i]+=n-t;t=n;}};
  if(sample){
   sample->behind=sync.second->GetCompletedValue()<done;
   t=PipelineProbe::now();
  }
  GPU(c->Signal(sync.first.Get(),done+1));split(PipelineProbe::signalCpu);c->Flush();
  split(PipelineProbe::flush);
  job.join();
  // Only a successful Map of this submission can elide BLAS and TLAS.
  // Wait only after an exact hit or for a dedicated HDR validation frame.
  if(compare){
   UINT dirty=~0u;
   if((adaptive||sync.second->GetCompletedValue()==done+1)
      &&stream.identical(c.Get(),dirty,adaptive&&(stable||job.paired))){
    job.replaceWithReuse();
    stable=adaptive;
   }else{
    stable=false;
    if(adaptive&&dirty==~0u)pendingVertices=stream.count;
    else comparisonDelay=dirty==~0u?63:31;
   }
   if(sample&&dirty!=~0u){
    sample->reason=dirty?6:7;sample->dirtyRows=dirty;sample->witness=stream.witness;
    if(dirty)for(const auto& span:spans)if(span.end>=stream.witness){
     sample->drawId=span.draw;sample->kind=span.kind;
     sample->vsTag=span.vsTag;sample->psTag=span.psTag;break;
    }
   }
  }
  split(PipelineProbe::joinCpu);
  if(sample){
   sample->asyncRecord=job.threaded;sample->reuseAS=job.reuse;
   sample->cpu[PipelineProbe::retire]=job.retireTicks;
   LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);
   sample->recordUs=UINT(job.recordTicks*1000000.0/hz.QuadPart);
  }
  auto& times=renderer.times;
  auto& l=commands[times.current].list;
  GPU(queue->Wait(sync.second.Get(),done+1));
  ID3D12CommandList* list=l.Get();queue->ExecuteCommandLists(1,&list);
  GPU(queue->Signal(sync.second.Get(),done+2));done+=2;active=false;
  times.slot[times.current].ready=done;
  reusableVertices=stream.count;
  // The next producer signal follows this copy on the immediate context.
  split(PipelineProbe::submit);
  GPU(c->Wait(sync.first.Get(),done));
  split(PipelineProbe::wait);probe.mark(PipelineProbe::resume);
  copyHDR(scene);
  probe.mark(PipelineProbe::hdr);
 }
};
}
