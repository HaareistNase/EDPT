#include "scene_output.h"
#include "src/log.h"
#include "src/d3d12_presenter.h"
#include "../CobraLab/gpu_startup.h"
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
// One DX12 composition surface for the existing client area. DX11 retains
// ownership of loading screens and of its original swap chain.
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
 ComPtr<IDCompositionDevice> compositor;
 ComPtr<IDCompositionTarget> target;
 ComPtr<IDCompositionVisual> visual;
 bool attached=false,services=false;
 HWND gameWindow=nullptr;
 unsigned frames=0,selected=0;
 std::chrono::steady_clock::time_point last{};
 // Compare narrow strips at the left of the central menu buttons.
 // No key logging, image storage or blocking GPU reads.
 ComPtr<ID3D11Texture2D> menuRead;
 unsigned sampled=0;
 void sampleMenu(){
  auto& run=active()->runtime;
  if(!menuRead){
   D3D11_TEXTURE2D_DESC desc{};
   desc.Width=32;desc.Height=420;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
   desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
   desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
   ComPtr<ID3D11Device> device;run.c->GetDevice(&device);
   if(FAILED(device->CreateTexture2D(&desc,nullptr,&menuRead)))return;
  }
  if(sampled){
   D3D11_MAPPED_SUBRESOURCE read{};
   if(FAILED(run.c->Map(menuRead.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&read)))return;
   unsigned sums[4]{};
   for(unsigned k=0;k<4;k++)for(unsigned y=0;y<24;y++){
    auto row=(const BYTE*)read.pData+(k*87+y)*read.RowPitch;
    for(unsigned x=0;x<32;x++)sums[k]+=row[4*x];
   }
   run.c->Unmap(menuRead.Get(),0);
   wchar_t msg[144];
   swprintf_s(msg,L"Cobra HUD frame=%u menuR=%u,%u,%u,%u",sampled,sums[0]/768,sums[1]/768,sums[2]/768,sums[3]/768);
   EdpeLog(msg);
  }
  D3D11_BOX area{1680,1550,0,1712,1970,1};
  run.c->CopySubresourceRegion(menuRead.Get(),0,0,0,0,run.hud.texture.Get(),0,&area);
  sampled=frames+1;
 }
 void report(bool dx12){
  ++frames;selected+=dx12;
  auto& stats=active()->runtime.renderer.times;
  auto now=std::chrono::steady_clock::now();
  double interval=frames<=1?0:std::chrono::duration<double,std::milli>(now-last).count();
  last=now;
  bool slow=interval>50||stats.wait+stats.present>50||stats.shade+stats.build>50;
  if(frames!=1&&frames%(slow?5:120)&&attached==dx12)return;
  auto& r=active()->route;
  wchar_t line[256];
  swprintf_s(line,L"Cobra scene frames=%u selected=%u path=%s state=%u triangles=%u lights=%u HUD=%u effects=%u panel=%u flare=%u tail=%u late=%u overlay8=%u rejectLine=%u",
    frames,selected,dx12?L"DX12":L"native",unsigned(r.state),(dx12||r.r.active)?r.r.stream.count/3:0,
    (dx12||r.r.active)?r.r.grid.count:0,dx12?4:(r.r.active?r.r.panels.next:0),
    unsigned((dx12||r.r.active)&&r.r.panels.effects),unsigned(r.panel),unsigned(r.flare),r.tail,r.lateDraws,unsigned(dx12&&r.r.panels.lateReady),
    unsigned(r.rejection.line()));
  EdpeLog(line);
  if(dx12){
   swprintf_s(line,L"Cobra ms GPU(previous) copy=%.3f AS=%.3f rays=%.3f output=%.3f CPU wait=%.3f present=%.3f interval=%.3f",
    stats.copy,stats.build,stats.shade,stats.output,stats.wait,stats.present,interval);
   EdpeLog(line);
  }
 }
 bool start(IDXGISwapChain* chain){
  DXGI_SWAP_CHAIN_DESC sc{};GPU(chain->GetDesc(&sc));
  if(!sc.Windowed||!sc.OutputWindow||sc.BufferDesc.Width!=3840||sc.BufferDesc.Height!=2160)return false;
  ComPtr<ID3D11Device> a;GPU(chain->GetDevice(IID_PPV_ARGS(&a)));
  if(!presenter.initialize(a.Get(),sc.OutputWindow,3840,2160,DXGI_FORMAT_R8G8B8A8_UNORM,2,0,false))return false;
#ifndef COBRA_FEED_STARTUP
  session=std::make_unique<Startup>(presenter.bridge());
#endif
  if(!active())return false;
  ComPtr<IDXGIFactory2> factory;GPU(CreateDXGIFactory2(0,IID_PPV_ARGS(&factory)));
  DXGI_SWAP_CHAIN_DESC1 desc{};desc.Width=3840;desc.Height=2160;
  desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BufferCount=2;desc.SampleDesc.Count=1;
  desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.AlphaMode=DXGI_ALPHA_MODE_IGNORE;
  desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;desc.Scaling=DXGI_SCALING_STRETCH;
  ComPtr<IDXGISwapChain1> sc1;ComPtr<IDXGISwapChain4> sc4;
  GPU(factory->CreateSwapChainForComposition(presenter.bridge().commandQueue(),&desc,nullptr,&sc1));
  GPU(sc1.As(&sc4));
  if(!presenter.attachWrappedSwapChain(sc4.Detach()))return false;
  GPU(DCompositionCreateDevice(nullptr,IID_PPV_ARGS(&compositor)));
  GPU(compositor->CreateTargetForHwnd(sc.OutputWindow,TRUE,&target));
  GPU(compositor->CreateVisual(&visual));GPU(visual->SetContent(sc1.Get()));
  gameWindow=sc.OutputWindow;source=chain;return true;
 }
 void show(bool on){
  if(attached==on)return;
  GPU(target->SetRoot(on?visual.Get():nullptr));GPU(compositor->Commit());attached=on;
 }
 ~Output(){
  presenter.bridge().waitGpuIdle();
  if(attached){target->SetRoot(nullptr);compositor->Commit();}
 }
};
thread_local std::unique_ptr<Output> output;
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
 if(!source||busy||source==unavailable||(flags&DXGI_PRESENT_TEST))return false;
 if(output&&output->source!=source)return false;
 struct Guard{Guard(){busy=true;}~Guard(){busy=false;}} guard;
 try{
  if(!output){
   auto next=std::make_unique<Output>();
   if(!next->start(source)){unavailable=source;return false;}
   output=std::move(next);EdpeLog(L"Cobra scene initialized, awaiting complete frame");return false;
  }
  auto& route=*sceneFixture();
  const bool wasNative=route.compareNative;
  if(route.comparisonKey(GetForegroundWindow()==output->gameWindow,
      (GetAsyncKeyState(VK_CONTROL)&0x8000)!=0,(GetAsyncKeyState(VK_F6)&0x8000)!=0)){
   EdpeLog(route.compareNative?L"Cobra comparison CTRL+F6 original DX11":L"Cobra comparison CTRL+F6 DX12 requested");
  }
  // The frame already submitted in native mode has no DX12 material buffers.
  // Full-screen station services are composited after the captured cockpit HUD.
  const bool services=stationServicesActive();
  route.r.panels.opaqueMenu=services;
  route.r.panels.sideFocus=sideActive();
  route.r.panels.docked=dockedActive();
  if(output->services!=services){
   output->services=services;
   EdpeLog(services?L"Cobra Starport Services GUI focus=5":L"Cobra Starport Services closed");
  }
  if(wasNative||route.compareNative){
   output->report(false);route.reset();output->show(false);return false;
  }
  if(!route.ready()||(flags&DXGI_PRESENT_DO_NOT_WAIT)){
   output->report(false);route.reset();output->show(false);return false;
  }
  if(route.r.panels.candidate){
   ComPtr<ID3D11Texture2D> buffer;
   source->GetBuffer(0,IID_PPV_ARGS(&buffer));
   route.r.panels.finishLate(route.r.c.Get(),buffer.Get());
  }
  result=output->presenter.presentFeed(route.r,interval,flags&~DXGI_PRESENT_ALLOW_TEARING);
  if(SUCCEEDED(result)&&output->frames%20==0)output->sampleMenu();
  output->report(SUCCEEDED(result));route.reset();
  if(FAILED(result)){output.reset();unavailable=source;return false;}
  output->show(true);
  return true;
 }catch(...){EdpeLog(L"Cobra scene disabled after output exception");output.reset();unavailable=source;return false;}
}
}
