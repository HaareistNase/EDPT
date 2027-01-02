#include "src/reflex_scene.h"
#include "../CobraLab/light_modes.h"
#include "scene_output.h"
#include "src/scene_switch.h"
#include "src/log.h"
#include "src/d3d12_presenter.h"
#include "../CobraLab/gpu_startup.h"
#include "../CobraLab/gpu_events.h"
#include <dcomp.h>
#include "settings_hud.h"
#ifndef PRESENTER_TEST
#include "src/latency_manager.h"
#endif
#include <atomic>
namespace { std::atomic<unsigned> nvPublished{0}; }
namespace feed {
#ifdef PRESENTER_TEST
static bool testDocked=false;
static bool dockedActive() noexcept { return testDocked; }
static bool testCockpit=false;
static bool srvActive() noexcept { return false; }
static bool cockpitActive() noexcept { return testCockpit; }
static bool footActive() noexcept { return false; }
static bool testSideFocus=false;
static bool sideActive() noexcept { return testSideFocus; }
bool testServicesFocus=false;
static bool testNavigationMap=false;
static bool navigationMapActive() noexcept { return testNavigationMap; }
static bool stationServicesActive() noexcept { return testServicesFocus; }
#else
bool dockedActive() noexcept;
bool srvActive() noexcept;
bool cockpitActive() noexcept;
bool footActive() noexcept;
bool sideActive() noexcept;
bool navigationMapActive() noexcept;
bool stationServicesActive() noexcept;
#endif
namespace {
// DX12 produces HDR. The original swap chain presents the verified post chain.
struct Output {
 bool nativeServices=false;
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
 bool start(IDXGISwapChain* chain){
  DXGI_SWAP_CHAIN_DESC sc{};GPU(chain->GetDesc(&sc));
  if(!sceneSupported(sc))return false;
  ComPtr<ID3D11Device> a;GPU(chain->GetDevice(IID_PPV_ARGS(&a)));
  frameWidth=sc.BufferDesc.Width;frameHeight=sc.BufferDesc.Height;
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
// Require a release before accepting the first F6 press.
thread_local MapRoute choice;
thread_local bool held=true;
thread_local feed::LightModes lightModes;
thread_local bool aaEnabled=true;
thread_local unsigned cockpitAO=0;
thread_local SettingsHud hud;
thread_local bool showStatus=false;
// Read once per presentation thread. Only a changed preference triggers disk I/O.
struct Preferences {
 wchar_t path[MAX_PATH]{};
 bool pendingDX12=false;
 unsigned saved=0;
 ULONGLONG retryAt=0;
 static unsigned current() noexcept {
  return (unsigned(!choice.manualDX11)<<3)|unsigned(aaEnabled)|(unsigned(lightModes.reduced)<<1)|(unsigned(showStatus)<<2)|(cockpitAO<<5)|(unsigned(lightModes.ambient)<<4)|(hud.nvBits()<<7);
 }
 Preferences() noexcept {
#ifdef PRESENTER_TEST
  DWORD n=GetEnvironmentVariableW(L"EDPT_TEST_INI",path,MAX_PATH);
  if(!n||n>=MAX_PATH){path[0]=0;return;}
#else
  DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",path,MAX_PATH);
  if(!n||n+sizeof(L"\\EDPT.ini")/sizeof(wchar_t)>MAX_PATH){path[0]=0;return;}
  wcscat_s(path,L"\\EDPT.ini");
#endif
  auto read=[this](const wchar_t* key,bool fallback){
   wchar_t value[4]{};
   GetPrivateProfileStringW(L"Display",key,L"",value,4,path);
   return !wcscmp(value,L"1")?true:!wcscmp(value,L"0")?false:fallback;
  };
  pendingDX12=read(L"DX12",false);
  choice.manualDX11=!pendingDX12;
  aaEnabled=read(L"AntiAliasing",true);
  lightModes.reduced=read(L"ReducedShadows",true);
  showStatus=read(L"StatusBars",false);
  cockpitAO=GetPrivateProfileIntW(L"Display",L"CockpitAO",0,path);
  if(cockpitAO>2)cockpitAO=0;
  lightModes.ambient=read(L"AmbientLight",true);
  hud.nvMode=GetPrivateProfileIntW(L"Display",L"NvidiaMode",0,path);
  if(hud.nvMode>4)hud.nvMode=0;
  hud.nvRR=read(L"NvidiaRR",false);
  hud.nvFG=read(L"NvidiaFG",false);
  hud.nvReflex=read(L"NvidiaReflex",false);
  saved=current();
 }
 void saveChanges() noexcept {
  const unsigned now=current();
  if(now==saved||!path[0]||GetTickCount64()<retryAt)return;
  wchar_t values[256]{};
  swprintf_s(values,L"AntiAliasing=%d%cReducedShadows=%d%cStatusBars=%d%cCockpitAO=%d%cAmbientLight=%d%cNvidiaMode=%u%cNvidiaRR=%d%cNvidiaFG=%d%cNvidiaReflex=%d%cDX12=%d%c",
             int(aaEnabled),0,int(lightModes.reduced),0,int(showStatus),0,int(cockpitAO),0,int(lightModes.ambient),0,
             hud.nvMode,0,int(hud.nvRR),0,int(hud.nvFG),0,int(hud.nvReflex),0,int(!choice.manualDX11),0);
  if(WritePrivateProfileSectionW(L"Display",values,path)){
   saved=now;
   retryAt=0;
  }else retryAt=GetTickCount64()+1000;
 }
};
thread_local bool busy=false,failedDX12=false;
}
Router* sceneFixture() noexcept{
 if(!output)return nullptr;
 auto& router=output->active()->route;
 router.servicesFocus=stationServicesActive;
 return &router;
}
void sceneStop(const void* chain) noexcept{
 if(busy)return;
 if(output&&output->source==chain){
  busy=true;output.reset();busy=false;
 }
}
#include "bug_report.inl"
bool scenePresent(IDXGISwapChain* source,UINT interval,UINT flags,HRESULT& result) noexcept{
 if(!source||busy||(flags&DXGI_PRESENT_TEST))return false;
 if(output&&output->source!=source)return false;
 struct Guard{Guard(){busy=true;}~Guard(){busy=false;}} guard;
 try{
  DXGI_SWAP_CHAIN_DESC sc{};
  result=S_OK;
  if(FAILED(source->GetDesc(&sc))||!sc.OutputWindow)return !choice.manualDX11;
  static thread_local Preferences prefs;
  bool menuToggle=hud.input(GetForegroundWindow()==sc.OutputWindow,aaEnabled,lightModes,cockpitAO,showStatus);
  // One snapshot shared with the context thread, also after loading EDPT.ini.
  if(nvPublished.load(std::memory_order_relaxed)!=hud.nvBits())
   nvPublished.store(hud.nvBits(),std::memory_order_relaxed);

  bool f6=(GetAsyncKeyState(VK_F6)&0x8000)!=0;
  bool toggle=f6&&!held&&GetForegroundWindow()==sc.OutputWindow&&(GetAsyncKeyState(VK_CONTROL)&0x8000);
  held=f6;
  toggle=toggle||menuToggle;
  result=S_OK;
  const bool map=navigationMapActive();
  const bool services=stationServicesActive();
  if(output&&(!services||toggle))output->nativeServices=false;
  // Keep startup screens native until the first scene. A manual toggle always wins.
  if(toggle || (feed::startupSceneReady && !map && !services))prefs.pendingDX12=false;
  const bool native=choice.native(map,toggle)||prefs.pendingDX12||(output&&output->nativeServices);
  prefs.saveChanges();
  static thread_local bool held11=false;
  bool key11=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_F11)&0x8000);
  if(key11&&!held11&&GetForegroundWindow()==sc.OutputWindow)
  {
   bugReport(source,sc,sceneFixture(),native,map);
   if(!native&&output){
    auto& rt=sceneFixture()->r;
    fgLog.arm(source);
    rt.renderer.frames.start(rt.queue.Get());
    rt.aoTimes.start(rt.c.Get());
   }
  }
  fgLog.begin(source);
  held11=key11;
  if(toggle)failedDX12=false;
  if(!native&&failedDX12){Sleep(1);return true;}
  if(output){
   auto& r=*sceneFixture();
  if(r.compareNative!=native){
  // Present the last frame of the old route. Switch only at this frame boundary.
    r.r.allowFG=false;r.r.fg.pause();r.reset();r.r.grid.gate={};r.compareNative=native;
    return !native;
   }
  }
  auto drawHud=[&](){hud.draw(source,!choice.manualDX11,native,aaEnabled,lightModes,cockpitAO,showStatus);};
  if(native){if(auto* fixture=sceneFixture())fixture->r.fg.pause();drawHud();return false;}
  if(output&&(sc.BufferDesc.Width!=frameWidth||sc.BufferDesc.Height!=frameHeight))output.reset();
  if(!output){
   startScene(output,source,choice);
   if(!output){failedDX12=true;}
   return true;
  }
  auto& route=*sceneFixture();
  route.r.fgChain=source;
  route.r.allowFG=nvidiaFG()&&!hud.open&&nvPresentSlot.chain==source&&nvPresentSlot.invoke;
  const bool filtered=route.r.filtered;route.r.aa=aaEnabled;
  const unsigned displayed=route.r.lightBits;
  route.r.lightBits=lightModes.bits();
  route.r.aoTimes.poll(route.r.c.Get(),route.r.cockpit.mode,route.r.onFoot);
  route.r.onFoot=!services && footActive();
  route.r.panels.sideFocus=!services&&!route.r.onFoot&&sideActive();
  const bool ship=!services&&!route.r.onFoot&&cockpitActive();
  route.r.panels.shipView=ship||(!services&&!route.r.onFoot&&srvActive());
  route.r.cockpit.mode=cockpitAO;
  route.r.cockpit.enabled=!services&&(cockpitAO==2||(cockpitAO==1&&ship));


  ComPtr<ID3D11Texture2D> back;
  bool valid=route.state==Router::overlay && route.post.step==11 &&
    SUCCEEDED(source->GetBuffer(0,IID_PPV_ARGS(&back))) && back==route.post.last;
  feed::reflexSceneDepth=valid && route.depth.Get()!=nullptr && !services && !map;
  // V192 status strip, after game post-processing, only on verified DX12 frames.
  if(valid&&showStatus){
   ComPtr<ID3D11Device> device;back->GetDevice(&device);
   ComPtr<ID3D11RenderTargetView> view;
   if(SUCCEEDED(device->CreateRenderTargetView(back.Get(),nullptr,&view))){
    D3D11_RECT rect{12,12,44,20};
    const float live[4]={.01f,1.f,.04f,1};
    route.r.c->ClearView(view.Get(),live,&rect,1);
    const float amber[4]={1.f,.42f,0,1},cyan[4]={0,.8f,1.f,1};
    D3D11_RECT reduced{48,12,60,20},ambient{64,12,76,20};
    if(displayed&16)route.r.c->ClearView(view.Get(),amber,&reduced,1);
    if(filtered){const float purple[4]={.75f,.15f,1,1};D3D11_RECT mark{80,12,92,20};route.r.c->ClearView(view.Get(),purple,&mark,1);}
    if(displayed&32)route.r.c->ClearView(view.Get(),cyan,&ambient,1);
    if(route.r.cockpitApplied){
     const float gold[4]={1,.8f,.1f,1};D3D11_RECT mark{96,12,108,20};
     route.r.c->ClearView(view.Get(),gold,&mark,1);
     if(route.r.wideApplied){mark.left+=16;mark.right+=16;route.r.c->ClearView(view.Get(),gold,&mark,1);}
    }
   }
  }
  // A showroom may never run the flight post chain. Forward the game's
  // intact frame and retry DX12 next frame. After a destructive menu
  // clear, discard that frame and keep subsequent service frames native.
  const bool showroom=!valid&&(services||dockedActive());
  const bool cleared=route.serviceClear;
  route.reset();
  if(showroom){
   if(!cleared)return false;
   output->nativeServices=services;
   route.compareNative=services;
  }
  if(!valid){route.r.fg.pause();route.r.renderer.nv.history=false;output->active()->runtime.c->Flush();Sleep(1);return true;}
  auto& nv=route.r.renderer.nv;
  if(nvidiaFG()&&nv.running&&!hud.open){
   auto& fg=route.r.fg;
   route.r.filterPass=true;
   fg.present(source,route.r.c.Get());
   route.r.filterPass=false;
   nvMessage=fg.status;

  }else route.r.fg.pause();
  drawHud();
  // Let the observer present the verified result once on the game's swapchain.
  return false;
 }catch(...){output.reset();result=S_OK;
  failedDX12=!choice.manualDX11;
  return failedDX12;}
}
}

unsigned nvidiaMode() noexcept {return nvPublished.load(std::memory_order_relaxed)&7u;}
bool nvidiaRR() noexcept {return (nvPublished.load(std::memory_order_relaxed)&8u)!=0;}
bool nvidiaFG() noexcept {return (nvPublished.load(std::memory_order_relaxed)&16u)!=0;}

bool nvidiaReflex() noexcept {return (nvPublished.load(std::memory_order_relaxed)&32u)!=0;}
