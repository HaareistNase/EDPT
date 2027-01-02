#define NOMINMAX
#define COBRA_FEED_EMBED
#define PRESENTER_TEST
#include <windows.h>
#include <d3d11_4.h>
#include <dxgi.h>
static bool reportKey=false,pressed=false,filterKey=false;
static bool settingsKeys=false;
bool testAOKey=false;
int menuKey=0;
SHORT testKey(int key){if(menuKey&&key==menuKey)return SHORT(0x8000);return testAOKey&&(key==VK_CONTROL||key==VK_F7)?SHORT(0x8000): settingsKeys&&(key==VK_CONTROL||key==VK_F5||key==VK_F8||key==VK_F9||key==VK_F10)?SHORT(0x8000): reportKey&&(key==VK_CONTROL||key==VK_F11)?SHORT(0x8000):filterKey&&(key==VK_CONTROL||key==VK_F5)?SHORT(0x8000):pressed&&(key==VK_CONTROL||key==VK_F6)?SHORT(0x8000):0;}
#define GetAsyncKeyState testKey
#define GetForegroundWindow GetDesktopWindow
#include "CobraLive/scene_output.cpp"
#undef GetForegroundWindow
#undef GetAsyncKeyState
namespace feed {bool batchWritesTracked(ID3D11DeviceContext*) noexcept {return false;}}
using namespace feed;
// No display mode change. Only emulate the game's chain and input, use the actual devices.
struct Chain:IDXGISwapChain{
 ComPtr<ID3D11Device> device;
 ComPtr<ID3D11Texture2D> back;
 DXGI_SWAP_CHAIN_DESC sc{};
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**) override{return E_NOINTERFACE;}
 ULONG STDMETHODCALLTYPE AddRef() override{return 1;}
 ULONG STDMETHODCALLTYPE Release() override{return 1;}
 HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID,UINT,const void*) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID,const IUnknown*) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID,UINT*,void*) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetParent(REFIID,void**) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetDevice(REFIID id,void** pp) override{return device->QueryInterface(id,pp);}
 HRESULT STDMETHODCALLTYPE Present(UINT,UINT) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetBuffer(UINT,REFIID id,void** pp) override{return back->QueryInterface(id,pp);}
 HRESULT STDMETHODCALLTYPE SetFullscreenState(BOOL,IDXGIOutput*) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetFullscreenState(BOOL* b,IDXGIOutput**) override{*b=!sc.Windowed;return S_OK;}
 HRESULT STDMETHODCALLTYPE GetDesc(DXGI_SWAP_CHAIN_DESC* d) override{*d=sc;return S_OK;}
 HRESULT STDMETHODCALLTYPE ResizeBuffers(UINT,UINT,UINT,DXGI_FORMAT,UINT) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE ResizeTarget(const DXGI_MODE_DESC*) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetContainingOutput(IDXGIOutput**) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetFrameStatistics(DXGI_FRAME_STATISTICS*) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetLastPresentCount(UINT*) override{return E_NOTIMPL;}
};
int main(int argc,char** argv){
 Chain chain;chain.sc.OutputWindow=GetDesktopWindow();chain.sc.Windowed=FALSE;
 chain.sc.BufferDesc.Width=1920;chain.sc.BufferDesc.Height=1080;
 GPU(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&chain.device,nullptr,nullptr));
 D3D11_TEXTURE2D_DESC t{1920,1080,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};
 GPU(chain.device->CreateTexture2D(&t,nullptr,&chain.back));
 HRESULT hr=S_OK;
 auto expect=[&](bool key,bool suppressed){
  pressed=key;
  return scenePresent(&chain,1,0,hr)==suppressed&&SUCCEEDED(hr);
 };
 auto tap=[&](int k,bool suppressed=false){
  menuKey=k;
  bool ok=expect(false,suppressed)&&expect(false,suppressed);
  menuKey=0;
  return expect(false,suppressed)&&ok;
 };
 auto menu=[&](bool suppressed=false){
  filterKey=true;
  bool ok=expect(false,suppressed)&&expect(false,suppressed);
  filterKey=false;
  return expect(false,suppressed)&&ok;
 };
 if(argc==2){
  if(!strcmp(argv[1],"dxon")){
   if(!expect(false,false)||!choice.manualDX11||!menu())return 71;
   menuKey=VK_RETURN;
   return expect(false,true)&&!choice.manualDX11?0:72;
  }
  if(!strcmp(argv[1],"dxoff")){
   if(!expect(false,false)||choice.manualDX11||sceneFixture())return 73;
   feed::startupSceneReady=true;
   if(!expect(false,true)||!sceneFixture()||choice.manualDX11)return 74;
   return expect(true,false)&&choice.manualDX11?0:75;
  }
  if(!expect(false,false))return 23;
  if(!strncmp(argv[1],"ao",2)){
   const unsigned wasOn=argv[1][2]-'0';
   if(cockpitAO!=wasOn)return 39;
   if(!menu()||!hud.open||!tap(VK_DOWN)||!tap(VK_DOWN)||!tap(VK_DOWN)||!tap(VK_RIGHT)||cockpitAO!=(wasOn+1)%3)return 40;
   return 0;
  }
  if(!strcmp(argv[1],"save")){
   if(!aaEnabled||!lightModes.reduced||showStatus||cockpitAO||!lightModes.ambient)return 24;
   settingsKeys=testAOKey=true;
   if(!expect(false,false)||!aaEnabled||!lightModes.reduced||!lightModes.ambient||cockpitAO||showStatus)return 50;
   settingsKeys=testAOKey=false;
   if(!menu()||!hud.open)return 51;
   for(int i=1;i<=5;i++)if(!tap(VK_DOWN)||!tap(VK_RETURN))return 52;
   if(nvidiaMode()||nvidiaRR()||nvidiaFG())return 61;
   if(!tap(VK_DOWN)||!tap(VK_LEFT)||nvidiaMode()!=4||!tap(VK_RIGHT)||nvidiaMode())return 62;
   if(!tap(VK_RIGHT)||nvidiaMode()!=2||!tap(VK_DOWN)||!tap(VK_RETURN)||nvidiaMode()!=1)return 63;
   if(!tap(VK_UP)||!tap(VK_RIGHT)||nvidiaMode()!=2||!tap(VK_RIGHT)||nvidiaMode()!=3)return 67;
   if(!tap(VK_DOWN)||!tap(VK_RETURN)||nvidiaMode()!=1||!tap(VK_RETURN)||nvidiaMode())return 68;
   if(!tap(VK_DOWN)||!tap(VK_RIGHT)||!nvidiaRR()||nvidiaFG()||nvidiaMode())return 64;
   if(!tap(VK_UP)||!tap(VK_RETURN)||nvidiaMode()!=1||!nvidiaRR()||!tap(VK_DOWN))return 69;
   if(!tap(VK_DOWN)||!tap(VK_RETURN)||!nvidiaRR()||!nvidiaFG())return 65;
   if(!tap(VK_DOWN)||!tap(VK_RETURN)||!nvidiaReflex())return 70;
   if(!menu()||hud.open)return 53;
   if(!expect(false,false)||!expect(false,false)||lightModes.ambient||!cockpitAO)return 25;
  }else if(lightModes.ambient||!cockpitAO||!choice.manualDX11)return 26;
  if(nvidiaMode()!=1||!nvidiaRR()||!nvidiaFG()||!nvidiaReflex())return 66;
  return aaEnabled||lightModes.reduced||!showStatus?27:0;
 }
 // Only verified frames should reach Present after selecting DX12.
 if(!expect(false,false)||!menu()||!hud.open||!aaEnabled||hud.pixels.empty())return 49;
 // Read the actual GPU backbuffer, including the menu.
 {
  ComPtr<ID3D11DeviceContext> ctx;chain.device->GetImmediateContext(&ctx);
  D3D11_TEXTURE2D_DESC desc{};chain.back->GetDesc(&desc);
  desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  ComPtr<ID3D11Texture2D> staging;GPU(chain.device->CreateTexture2D(&desc,nullptr,&staging));
  ctx->CopyResource(staging.Get(),chain.back.Get());D3D11_MAPPED_SUBRESOURCE read{};
  GPU(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&read));
  FILE* f=nullptr;fopen_s(&f,"hud.rgba","wb");if(!f)return 54;
  for(int y=0;y<hud.h;y++){
   auto src=(BYTE*)read.pData+(y+(1080-hud.h)/2)*read.RowPitch+80*4;
   if(memcmp(src,hud.pixels.data()+y*hud.w,hud.w*4))return 55;
   fwrite(src,4,hud.w,f);
  }
  fclose(f);ctx->Unmap(staging.Get(),0);
 }
 if(!hud.paint(888,2*SettingsHud::H,false,999,true,false,true,lightModes,2,true)||hud.pixels.size()!=888*2*SettingsHud::H)return 56;
 if(hud.input(false,aaEnabled,lightModes,cockpitAO,showStatus)||hud.open||!menu())return 57;
 if(!tap(VK_UP)||hud.row!=SettingsHud::count-1||!tap(VK_DOWN)||hud.row!=0)return 58;
 menuKey=VK_RETURN;
 if(!expect(false,true)||!sceneFixture()||choice.manualDX11)return 1;
 menuKey=0;
 auto route=sceneFixture();
 for(UINT delay:{1u,3u,7u,7u,0u,1u,0u}){
  route->r.scheduleProbe(delay!=0);
  if(route->r.comparisonDelay!=delay)return 42;
 }
 if(frameWidth!=1920||frameHeight!=1080||route->compareNative)return 2;
 if(!expect(false,true)||route->compareNative)return 3;
 if(!route->r.aa||showStatus)return 22;
 if(!tap(VK_DOWN,true)||!tap(VK_RETURN,true)||route->r.aa||!hud.open)return 15;
 if(!expect(false,true))return 16;
 route->r.filterPass=true;
 int forwarded=0;
 Events::bind(route->r.c.Get());
 Events::unsupported(route->r.c.Get());
 if(!Events::submit(route->r.c.Get(),3,1,0,[&]{++forwarded;})||forwarded!=1||route->state!=Router::waiting)return 17;
 route->r.filterPass=false;
 // Jump frame with a panel and no sky pass. An incomplete frame must still fail.
 {
  auto& rt=route->r;
  route->state=Router::overlay;
  route->surfaces[3]=rt.panels.before;
  rt.active=rt.materials=true;rt.stream.count=3;
  rt.panels.begin();rt.panels.shipView=true;
  if(route->ready())return 37;
  if(!route->captureJumpSky()||!rt.panels.effects||rt.panels.next)return 41;
  rt.panels.begin();
  route->phase(0);
  if(!route->ready()||!rt.panels.effects||rt.panels.next!=4)return 38;
  rt.panels.begin();rt.panels.shipView=false;
  rt.active=rt.materials=false;rt.stream.count=0;route->reset();
 }
 // One report while held, including when a frame is rejected.
 reportKey=true;
 route->reject();
 if(!expect(false,true)||!expect(false,true))return 20;
 reportKey=false;
 if(!expect(false,true))return 21;
 if(!tap(VK_DOWN,true)||!tap(VK_DOWN,true)||!tap(VK_LEFT,true)||cockpitAO!=2)return 32;
 if(!tap(VK_RIGHT,true)||cockpitAO!=0)return 34;
 if(!tap(VK_UP,true)||!tap(VK_UP,true)||hud.row!=1)return 35;
 testDocked=true;
 route->reject();
 if(!expect(false,false)||route->compareNative||choice.manualDX11)return 28;
 testServicesFocus=true;
 route->state=Router::overlay;route->post.step=11;route->post.last=chain.back;
 if(!expect(false,false)||route->compareNative)return 29;
 route->serviceClear=true;route->reject();
 if(!expect(false,true)||!route->compareNative||!expect(false,false))return 30;
 testServicesFocus=testDocked=false;
 if(!expect(false,true)||route->compareNative||choice.manualDX11)return 31;
 // Services -> galaxy -> system -> orrery -> services, then cockpit -> FSS -> cockpit. No key required.
 for(int focus:{5,6,7,8,5,0,9,9,0}){
  testNavigationMap=mapFocus(focus);
  if(testNavigationMap!=(focus>=6&&focus<=9))return 35;
  if(!expect(false,!testNavigationMap)||route->compareNative!=testNavigationMap||choice.manualDX11)return 8;
 }
 // Opening either side panel must keep the DX12 presentation route.
 testCockpit=true;
 for(bool side:{false,true,true,false,true,false}){
  testSideFocus=side;
  if(!expect(false,true)||route->compareNative||choice.manualDX11||route->r.panels.sideFocus!=side||!route->r.panels.cockpitHud())return 36;
 }
 testCockpit=false;
 if(!expect(false,true)||route->r.aa||route->r.panels.cockpitHud())return 9;
 if(!tap(VK_RIGHT,true)||!route->r.aa)return 18;
 route->state=Router::overlay;route->post.step=11;route->post.last=chain.back;
 if(!expect(false,false)||hud.last&16||!hud.open)return 59;
 if(!menu(true)||hud.open)return 60;
 route->state=Router::overlay;route->post.step=11;route->post.last=chain.back;
 if(!expect(false,false)||!expect(true,false)||!route->compareNative)return 4;
 sceneStop(&chain);
 chain.sc.BufferDesc.Width=0;
 if(!expect(false,false)||!expect(true,true)||!expect(false,true)||sceneFixture())return 5;
 reportKey=true;
 if(!expect(false,true)||!expect(false,true))return 22;
 reportKey=false;
 chain.sc.BufferDesc.Width=1920;
 if(!expect(false,true)||sceneFixture()||!expect(true,false)||!expect(false,false))return 6;
 if(!expect(true,true)||!sceneFixture()||sceneFixture()->compareNative)return 7;
 sceneStop(&chain);
 puts("PASS cockpit toggle, docked fallback, simulated exclusive FHD chain, actual DX11/DX12 startup, rejected frames, failed startup held until manual F6, retry");
}
