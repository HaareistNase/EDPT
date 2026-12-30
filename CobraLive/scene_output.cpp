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
 bool start(IDXGISwapChain* chain){
  DXGI_SWAP_CHAIN_DESC sc{};GPU(chain->GetDesc(&sc));
  if(!sc.Windowed||!sc.OutputWindow||sc.BufferDesc.Width<32||sc.BufferDesc.Height<32)return false;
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
// Start in DX11. Require a release before accepting the first F6 press.
thread_local bool nativeSelected=true,held=true;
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

   if(output){auto& r=*sceneFixture();r.reset();r.r.grid.gate={};r.compareNative=nativeSelected;}
  }
  if(nativeSelected){return false;}
  if(output&&(sc.BufferDesc.Width!=frameWidth||sc.BufferDesc.Height!=frameHeight))output.reset();
  if(source==unavailable){Sleep(10);return true;}
  if(!output){
   auto next=std::make_unique<Output>();
   if(!next->start(source)){unavailable=source;return true;}
   output=std::move(next);return true;
  }
  auto& route=*sceneFixture();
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
   }
  }
  route.reset();
  if(!valid){output->active()->runtime.c->Flush();Sleep(1);return true;}
  // Let the observer present the verified result once on the game's swapchain.
  return false;
 }catch(...){output.reset();unavailable=source;result=E_FAIL;return true;}
}
}
