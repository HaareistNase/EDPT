#include "../CobraLab/light_modes.h"
#include "scene_output.h"
#include "src/scene_switch.h"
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
static UINT effectFlags() noexcept { return 0; }
static bool navigationMapActive() noexcept { return false; }
static bool stationServicesActive() noexcept { return testServicesFocus; }
#else
bool dockedActive() noexcept;
bool sideActive() noexcept;
UINT effectFlags() noexcept;
bool navigationMapActive() noexcept;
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
  if(active())active()->runtime.probe.boundary(false,true);
  presenter.bridge().waitGpuIdle();

 }
};
thread_local std::unique_ptr<Output> output;
// Start in DX11. Require a release before accepting the first F6 press.
thread_local MapRoute choice;
thread_local bool held=true;
thread_local feed::LightModes lightModes;
thread_local bool showStatus=true,statusHeld=false;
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
bool scenePresent(IDXGISwapChain* source,UINT interval,UINT flags,HRESULT& result) noexcept{
 if(!source||busy||(flags&DXGI_PRESENT_TEST))return false;
 if(output&&output->source!=source)return false;
 struct Guard{Guard(){busy=true;}~Guard(){busy=false;}} guard;
 try{
  DXGI_SWAP_CHAIN_DESC sc{};
  result=S_OK;
  if(FAILED(source->GetDesc(&sc))||!sc.OutputWindow)return !choice.manualDX11;
  lightModes.update((GetAsyncKeyState(VK_CONTROL)&0x8000)!=0,
                    (GetAsyncKeyState(VK_F8)&0x8000)!=0,(GetAsyncKeyState(VK_F10)&0x8000)!=0,
                    GetForegroundWindow()==sc.OutputWindow);
  bool statusDown=(GetAsyncKeyState(VK_F9)&0x8000)&&(GetAsyncKeyState(VK_CONTROL)&0x8000);
  if(statusDown&&!statusHeld&&GetForegroundWindow()==sc.OutputWindow)showStatus=!showStatus;
  statusHeld=statusDown;
  bool f6=(GetAsyncKeyState(VK_F6)&0x8000)!=0;
  bool toggle=f6&&!held&&GetForegroundWindow()==sc.OutputWindow&&(GetAsyncKeyState(VK_CONTROL)&0x8000);
  held=f6;
  result=S_OK;
  const bool native=choice.native(navigationMapActive(),toggle);
  if(toggle)failedDX12=false;
  if(!native&&failedDX12){Sleep(1);return true;}
  static thread_local bool held11=false;
  bool key11=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_F11)&0x8000);
  bool arm11=key11&&!held11&&GetForegroundWindow()==sc.OutputWindow;
  held11=key11;
  auto profile=[&](Runtime& rt,bool valid){
   rt.probe.boundary(valid);
   auto& ts=rt.renderer.times;
   if(arm11&&!ts.remaining&&!ts.pending()&&rt.probe.arm(rt.c.Get(),native)){
    if(!native)ts.start(rt.queue.Get());
   }
  };
  if(output){
   auto& r=*sceneFixture();
   if(native==r.compareNative&&native)profile(r.r,true);
  if(r.compareNative!=native){
    r.r.probe.boundary(false,true);r.r.renderer.times.remaining=0;
  // Present the last frame of the old route. Switch only at this frame boundary.
    r.effects=EffectProbe{};r.reset();r.r.grid.gate={};r.compareNative=native;
    return !native;
   }
  }
  if(native)return false;
  if(output&&(sc.BufferDesc.Width!=frameWidth||sc.BufferDesc.Height!=frameHeight))output.reset();
  if(!output){
   startScene(output,source,choice);
   if(!output){failedDX12=true;OutputDebugStringA("EDPT DX12 startup failed; no automatic fallback.\n");}
   return true;
  }
  auto& route=*sceneFixture();
  const unsigned displayed=route.r.lightBits;
  route.r.lightBits=lightModes.bits();

  ComPtr<ID3D11Texture2D> back;
  bool valid=route.state==Router::overlay && route.post.step==11 &&
    SUCCEEDED(source->GetBuffer(0,IID_PPV_ARGS(&back))) && back==route.post.last;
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
    if(displayed&32)route.r.c->ClearView(view.Get(),cyan,&ambient,1);
   }
  }
  profile(route.r,valid);
  auto& probe=route.effects;
  static thread_local bool probeHeld=false;
  bool key=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_F7)&0x8000);
  bool arm=key&&!probeHeld&&GetForegroundWindow()==sc.OutputWindow;
  probeHeld=key;
  if(arm||probe.until){
   probe.finish(valid);
   auto now=GetTickCount64();auto bits=effectFlags();
   if(arm && (GetAsyncKeyState(VK_SHIFT)&0x8000))probe.armBurst(now,bits);
   else if(arm)probe.arm(now,bits);
   probe.tick(now,bits);
  }
  route.reset();
  if(!valid){output->active()->runtime.c->Flush();Sleep(1);return true;}
  // Let the observer present the verified result once on the game's swapchain.
  return false;
 }catch(...){output.reset();result=S_OK;
  failedDX12=!choice.manualDX11;
  if(failedDX12)OutputDebugStringA("EDPT DX12 exception; no automatic fallback.\n");
  return failedDX12;}
}
}





