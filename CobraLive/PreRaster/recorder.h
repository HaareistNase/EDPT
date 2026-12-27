#pragma once
#include <windows.h>
#include <d3d11.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <renderdoc_app.h>
namespace cobra_record {
namespace fs=std::filesystem;
struct Recorder {
 RENDERDOC_API_1_4_0* api=nullptr;
 fs::path root;
 UINT before=0;
 uint64_t frame=0;
 ID3D11Device* device=nullptr;
 HWND window=nullptr;
 bool pending=false,armed=false;
 void log(const char* status,const std::string& path={})const{
  std::ofstream out(root/"capture.tsv",std::ios::app);
  out<<GetCurrentProcessId()<<'\t'<<frame<<'\t'<<status<<'\t'<<path<<'\n';
  OutputDebugStringA(status);
 }
 bool init(const fs::path& dir){
  if(pending)return false;
  armed=false;
  if(!dir.is_absolute())return false;
  root=dir;fs::create_directories(root);
  auto mod=GetModuleHandleW(L"renderdoc.dll");
  auto get=mod?reinterpret_cast<pRENDERDOC_GetAPI>(GetProcAddress(mod,"RENDERDOC_GetAPI")):nullptr;
  if(!get||get(eRENDERDOC_API_Version_1_4_0,(void**)&api)!=1||!api){log("NO_CAPTURE_API");return false;}
  if(api->IsFrameCapturing()){log("BUSY");return false;}
  // Require this from device creation. Enabling it at Present would miss older lists.
  if(!api->GetCaptureOptionU32(eRENDERDOC_Option_CaptureAllCmdLists)){log("COMMAND_LISTS_DISABLED");return false;}
  log("ARMED");armed=true;return true;
 }
 bool begin(ID3D11Device* d,HWND w,uint64_t serial){
  if(!armed||!api||!d||pending)return false;
  frame=serial;
  if(api->IsFrameCapturing()){log("BUSY");return false;}
  if(fs::space(root).available<(4ull<<30)){log("LOW_DISK");return false;}
  auto prefix=(root/("station_"+std::to_string(GetCurrentProcessId())+"_"+std::to_string(frame)+"_"+std::to_string(GetTickCount64()))).u8string();
  api->SetCaptureFilePathTemplate(reinterpret_cast<const char*>(prefix.c_str()));
  before=api->GetNumCaptures();
  api->StartFrameCapture(d,w);
  if(!api->IsFrameCapturing()){log("START_FAILED");return false;}
  device=d;window=w;pending=true;log("STARTED");return true;
 }
 bool finish(ID3D11Device* d,HWND w){
  if(!pending||d!=device||w!=window)return false;
  pending=false;
  bool saved=api->EndFrameCapture(d,w)!=0;
  if(!saved||api->GetNumCaptures()!=before+1){log("END_FAILED");return false;}
  char path[32768]{};uint32_t len=sizeof path;uint64_t time=0;
  if(!api->GetCapture(before,path,&len,&time)||!len||len>=sizeof path){log("NO_FILE");return false;}
  auto file=fs::u8path(path);
  if(!fs::is_regular_file(file)||fs::file_size(file)<64){log("EMPTY_FILE");return false;}
  log("SAVED_UNVERIFIED",path);return true;
 }
};
}
#include <dxgi.h>
#include <wrl/client.h>
namespace cobra_record {
struct Boundary {
 Recorder recorder;
 std::mutex guard;
 bool down=false;
 void tick(IDXGISwapChain* chain,uint64_t serial,UINT flags,bool pressed){
  if(!chain||(flags&DXGI_PRESENT_TEST))return;
  std::lock_guard lock(guard);
  DXGI_SWAP_CHAIN_DESC desc{};
  Microsoft::WRL::ComPtr<ID3D11Device> d;
  if(FAILED(chain->GetDesc(&desc))||FAILED(chain->GetDevice(IID_PPV_ARGS(&d))))return;
  if(recorder.pending){
   if(d.Get()!=recorder.device||desc.OutputWindow!=recorder.window)return;
   recorder.finish(d.Get(),desc.OutputWindow);
  }
  if(pressed&&!down)recorder.begin(d.Get(),desc.OutputWindow,serial);
  down=pressed;
 }
};
inline void present(IDXGISwapChain* chain,uint64_t frame,UINT flags) noexcept{
 try{
  static Boundary b;
  static const bool enabled=[](){
   wchar_t dir[32768]{};
   DWORD n=GetEnvironmentVariableW(L"EDPT_PRERASTER_DIR",dir,32768);
   return n&&n<32768&&b.recorder.init(dir);
  }();
  if(!enabled||!chain||(flags&DXGI_PRESENT_TEST))return;
  DXGI_SWAP_CHAIN_DESC desc{};if(FAILED(chain->GetDesc(&desc)))return;
  b.tick(chain,frame,flags,GetForegroundWindow()==desc.OutputWindow&&(GetAsyncKeyState(VK_F10)&0x8000));
 }catch(...){OutputDebugStringA("EDPT pre-raster capture error");}
}
}
