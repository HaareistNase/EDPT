#include "scene_output.h"
#include "src/log.h"
#include "src/d3d12_presenter.h"
#include "../CobraLab/gpu_startup.h"
#include "../CobraLab/gpu_events.h"
#include <dcomp.h>
namespace feed {
#ifdef PRESENTER_TEST
static bool dockedActive() noexcept { return false; }
static bool sideActive() noexcept { return false; }
bool testServicesFocus=false;
static bool stationServicesActive() noexcept { return testServicesFocus; }
#else
bool dockedActive() noexcept;
bool sideActive() noexcept;
bool stationServicesActive() noexcept;
#endif
namespace {
// DX12 produces HDR. The original swap chain presents the verified post chain.
struct Output {
 IDXGISwapChain* source=nullptr; // non-owning, cleared on Resize/Release
 edpe::D3D12ProxyPresenter presenter;
 std::unique_ptr<Startup> session;
 Startup* active(){
#ifdef COBRA_FEED_STARTUP
  return presenter.feedStartup();
#else
  return session.get();
#endif
 }
 unsigned frames=0,selected=0,planetMode=~0u;
 std::chrono::steady_clock::time_point last{};
 void report(bool dx12){
  ++frames;selected+=dx12;
  if(dx12){
   const auto& planet=active()->runtime.planet;
   unsigned mode=unsigned(planet.diskDraw)|unsigned(planet.ready)<<1|unsigned(planet.diskOnly)<<2|unsigned(planet.terrainReady)<<3;
   if(mode!=planetMode){
    wchar_t entry[160];
    swprintf_s(entry,L"Path49 planet frame=%u diskDraw=%u layer=%u diskOnly=%u terrain=%u",
     frames,unsigned(planet.diskDraw),unsigned(planet.ready),unsigned(planet.diskOnly),unsigned(planet.terrainReady));
    EdpeLog(entry);planetMode=mode;
   }
  }
  auto& stats=active()->runtime.renderer.times;
  auto now=std::chrono::steady_clock::now();
  double interval=frames<=1?0:std::chrono::duration<double,std::milli>(now-last).count();
  last=now;
  bool slow=interval>50||stats.wait+stats.present>50||stats.shade+stats.build>50;
  if(frames!=1&&frames%(slow?5:120))return;
  auto& r=active()->route;
  wchar_t line[256];
  swprintf_s(line,L"Cobra scene frames=%u selected=%u path=%s state=%u triangles=%u mapped=%u lights=%u snapshots=%u effects=%u panel=%u flare=%u tail=%u late=%u overlay8=%u rejectLine=%u",
    frames,selected,dx12?L"DX12":L"skipped",unsigned(r.state),(dx12||r.r.active)?r.r.stream.count/3:0,r.mappedTriangles,
    (dx12||r.r.active)?r.r.grid.count:0,r.r.panels.next,
    unsigned((dx12||r.r.active)&&r.r.panels.effects),unsigned(r.panel),unsigned(r.flare),r.tail,r.lateDraws,unsigned(dx12&&r.r.panels.lateReady),
    unsigned(r.rejection.line()));
  EdpeLog(line);
  if(r.r.grid.failure){
   swprintf_s(line,L"Path49 light error=%s count=%u batch=%u limit=%u",r.r.grid.failure,r.r.grid.count,r.r.grid.failedBatch,unsigned(LIGHT_LIMIT));
   EdpeLog(line);
  }
  if(dx12){
   auto& tri=r.r.tri;
   for(unsigned j=0;j<tri.missing.size();j++){
    const auto& x=tri.missing[j];if(!x.triangles)continue;
    wchar_t vs[33]{},ps[33]{};
    for(int k=0;k<16;k++){
     swprintf_s(vs+2*k,3,L"%02x",unsigned(x.vs[k]));
     swprintf_s(ps+2*k,3,L"%02x",unsigned(x.ps[k]));
    }
    swprintf_s(line,L"DX12 missing line=%u triangles=%u largest=%u VS=%s PS=%s atlas=%u layers=%u",j,x.triangles,x.largest,vs,ps,tri.cursor,tri.layerCursor);
    EdpeLog(line);
   }
   swprintf_s(line,L"Path49 ms GPU(sample=%llu submitted=%llu invalid=%llu) total=%.3f detail=%.3f copy=%.3f AS=%.3f rays=%.3f CPU wait=%.3f interval=%.3f terrain=%u",
    stats.sampleFrame,stats.submitted,stats.invalid,stats.total,stats.detail,stats.copy,stats.build,stats.shade,stats.wait,interval,unsigned(r.r.planet.terrainReady));
   EdpeLog(line);
  }
 }
 bool start(IDXGISwapChain* chain){
  DXGI_SWAP_CHAIN_DESC sc{};GPU(chain->GetDesc(&sc));
  if(!sc.Windowed||!sc.OutputWindow||sc.BufferDesc.Width<32||sc.BufferDesc.Height<32)return false;
  ComPtr<ID3D11Device> a;GPU(chain->GetDevice(IID_PPV_ARGS(&a)));
  frameWidth=sc.BufferDesc.Width;frameHeight=sc.BufferDesc.Height;
  wchar_t sizeLog[96];swprintf_s(sizeLog,L"Path49 initialize %ux%u",frameWidth,frameHeight);EdpeLog(sizeLog);
  if(!presenter.initialize(a.Get(),sc.OutputWindow,frameWidth,frameHeight,DXGI_FORMAT_R8G8B8A8_UNORM,2,0,false))return false;
#ifndef COBRA_FEED_STARTUP
  session=std::make_unique<Startup>(presenter.bridge());
#endif
  if(!active())return false;
  source=chain;return true;
 }
 ~Output(){
  presenter.bridge().waitGpuIdle();

 }
};
thread_local std::unique_ptr<Output> output;
// Start in DX11. Require a release before accepting the first F6 press.
thread_local bool nativeSelected=true,held=true;
thread_local bool wantQuality=false,f7Held=false;
thread_local bool showStatus=true,statusHeld=false;
thread_local const void* unavailable=nullptr;
thread_local bool busy=false;
}
Router* sceneFixture() noexcept{
 if(!output)return nullptr;
 auto& router=output->active()->route;
 router.servicesFocus=stationServicesActive;
 return &router;
}
void sceneStop(const void* chain) noexcept{
 if(busy)return;
 if(chain==unavailable)unavailable=nullptr;
 if(output&&output->source==chain){
  busy=true;output.reset();busy=false;
 }
}
bool scenePresent(IDXGISwapChain* source,UINT interval,UINT flags,HRESULT& result) noexcept{
 if(!source||busy||(flags&DXGI_PRESENT_TEST))return false;
 if(output&&output->source!=source)return false;
 struct Guard{Guard(){busy=true;}~Guard(){busy=false;}} guard;
 try{
  DXGI_SWAP_CHAIN_DESC sc{};
  if(FAILED(source->GetDesc(&sc))||!sc.OutputWindow)return false;
#ifdef COBRA_FEED_EMBED
  // Report the just-finished frame before switching presentation modes.
  static thread_local unsigned frame=0,previous=~0u;
  static thread_local ULONGLONG last=0;
  const auto sample=portal;portal={};
  ++frame;
  const unsigned mask=(sample.spot?1u:0u)|(sample.point?2u:0u)|(sample.control?4u:0u)|(nativeSelected?8u:0u);
  const auto now=GetTickCount64();
  if(mask!=previous||now-last>=500){
   wchar_t msg[320];
   swprintf_s(msg,L"Path49 Portal frame=%u ms=%llu mode=%s spot81152878=%u pointB7BA1B05=%u control0EA9865F=%u candidates=%u unidentified=%u",
      frame,now,nativeSelected?L"DX11":L"DX12",sample.spot,sample.point,sample.control,sample.draws,sample.unknown);
   EdpeLog(msg);previous=mask;last=now;
  }
#endif
  bool statusDown=(GetAsyncKeyState(VK_F9)&0x8000)&&(GetAsyncKeyState(VK_CONTROL)&0x8000);
  if(statusDown&&!statusHeld&&GetForegroundWindow()==sc.OutputWindow)showStatus=!showStatus;
  statusHeld=statusDown;
  bool f6=(GetAsyncKeyState(VK_F6)&0x8000)!=0;
  bool toggle=f6&&!held&&GetForegroundWindow()==sc.OutputWindow&&(GetAsyncKeyState(VK_CONTROL)&0x8000);
  held=f6;
  result=S_OK;
  if(toggle){
   nativeSelected=!nativeSelected;
   unavailable=nullptr;
   EdpeLog(nativeSelected?L"Cobra manual DX11":L"Cobra manual DX12");
   if(output){auto& r=*sceneFixture();r.reset();r.r.grid.gate={};r.compareNative=nativeSelected;}
  }
  bool f7=(GetAsyncKeyState(VK_F7)&0x8000)&&(GetAsyncKeyState(VK_CONTROL)&0x8000);
  if(f7&&!f7Held&&GetForegroundWindow()==sc.OutputWindow){
   wantQuality=!wantQuality;
   EdpeLog(wantQuality?L"Path49 DLSS Quality requested for DX12":L"Path49 native resolution");
  }
  f7Held=f7;
  if(nativeSelected){return false;}
  if(output&&(sc.BufferDesc.Width!=frameWidth||sc.BufferDesc.Height!=frameHeight))output.reset();
  if(source==unavailable){Sleep(10);return true;}
  if(!output){
   auto next=std::make_unique<Output>();
   if(!next->start(source)){unavailable=source;EdpeLog(L"DX12 start failed. CTRL+F6 selects DX11");return true;}
   output=std::move(next);EdpeLog(L"Path49 live HDR, awaiting complete frame");return true;
  }
  auto& route=*sceneFixture();
  route.solar.tick(route.r.c.Get(),EdpeLog);
  ComPtr<ID3D11Texture2D> back;
  bool valid=route.state==Router::overlay && route.post.step==11 &&
    SUCCEEDED(source->GetBuffer(0,IID_PPV_ARGS(&back))) && back==route.post.last;
  if(output->frames%120==0){
   wchar_t msg[128];
   swprintf_s(msg,L"Path49 post=%u/11 verifiedBackbuffer=%u nativeHud=%u laterHDR=%u",route.post.step,unsigned(valid),unsigned(route.nativeHud),route.lateDraws);
   EdpeLog(msg);
  }
  // V192 status strip, after game post-processing, only on verified DX12 frames.
  if(valid&&showStatus){
   ComPtr<ID3D11Device> device;back->GetDevice(&device);
   ComPtr<ID3D11RenderTargetView> view;
   if(SUCCEEDED(device->CreateRenderTargetView(back.Get(),nullptr,&view))){
    D3D11_RECT rect{12,12,44,20};
    const float live[4]={.01f,1.f,.04f,1};
    route.r.c->ClearView(view.Get(),live,&rect,1);
   }
  }
  output->report(valid);route.reset();
  auto& renderer=route.r.renderer;
  auto& sr=renderer.sr;
  if(!valid||toggle)sr.reset();
  if(sr.failed&&wantQuality){
   wantQuality=false;
   EdpeLog(L"Path49 DLSS unavailable, native. See EDPT-DLSS.log");
  }
  if(wantQuality!=sr.requested){
   route.r.drain();
   if(wantQuality){
    wantQuality=renderer.enableQuality();
    EdpeLog(wantQuality?L"Path49 DLSS ready for first frame":L"Path49 DLSS init failed, native");
   }else{sr.requested=false;sr.reset();sr.status(L"off, native");}
  }
  route.r.stream.tracking=sr.requested;
  if(!valid){output->active()->runtime.c->Flush();Sleep(1);return true;}
  // Let the observer present the verified result once on the game's swapchain.
  return false;
 }catch(...){EdpeLog(L"Cobra scene disabled after output exception");output.reset();unavailable=source;result=E_FAIL;return true;}
}
}
