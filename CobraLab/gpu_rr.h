#pragma once
#pragma comment(lib,"advapi32.lib")
#include "nvsdk_ngx.h"
#include "nvsdk_ngx_helpers_dlssd_d3d.h"
#pragma comment(lib,"nvsdk_ngx_d.lib")
namespace feed {
struct RayReconstruction {
 struct Constants { UINT w=3840,h=2160; float x=0,y=0; UINT enabled=0,history=0; } data;
 ComPtr<ID3D12Resource> tex[8];
 NVSDK_NGX_Handle* handle=nullptr;
 NVSDK_NGX_Parameter* params=nullptr;
 ID3D12Device* owner=nullptr;

 UINT frame=0;
 std::wstring dir;
 void status(const wchar_t* state){
  OutputDebugStringW(state);
  FILE* f=nullptr;
  if(!_wfopen_s(&f,(dir+L"\\EDPT-RR.log").c_str(),L"w")){
   fwprintf(f,L"%ls %ux%u -> 3840x2160\n",state,data.w,data.h);fclose(f);
  }
 }
 ~RayReconstruction(){
  if(handle)NVSDK_NGX_D3D12_ReleaseFeature(handle);
  if(params)NVSDK_NGX_D3D12_DestroyParameters(params);
  if(owner)NVSDK_NGX_D3D12_Shutdown1(owner);
 }
 void init(ID3D12Device* d){
  wchar_t file[32768]{};
  GetModuleFileNameW(nullptr,file,32768);
  dir=file;dir.resize(dir.find_last_of(L"\\/"));
  constexpr UINT w=3840,h=2160;
  if(GetFileAttributesW((dir+L"\\nvngx_dlssd.dll").c_str())==INVALID_FILE_ATTRIBUTES){status(L"Missing nvngx_dlssd.dll. Native");return;}
  if(NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_Init_with_ProjectID("52a62a81-34d3-4277-91f7-a765d626cd02",NVSDK_NGX_ENGINE_TYPE_CUSTOM,"10.3",dir.c_str(),d))){status(L"NGX init failed. Native");return;}
  owner=d; int available=0;
  if(NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_GetCapabilityParameters(&params))||
     NVSDK_NGX_FAILED(params->Get(NVSDK_NGX_Parameter_SuperSamplingDenoising_Available,&available))||!available){status(L"RR unavailable. Native");return;}
  DXGI_FORMAT formats[]={DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R16G16_FLOAT,DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R32_FLOAT};
  for(int i=0;i<8;i++){
   D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;heap.CreationNodeMask=heap.VisibleNodeMask=1;
   D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
   desc.Width=i==3?3840:w;desc.Height=i==3?2160:h;
   desc.DepthOrArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
   desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;desc.Format=formats[i];
   if(FAILED(d->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&tex[i])))){
    status(L"Allocation failed. Native");return;
   }
  }
  data.w=w;data.h=h;data.enabled=1;
 }
 void begin(ID3D12GraphicsCommandList* l){
  if(!data.enabled)return;
  if(!handle){
   NVSDK_NGX_DLSSD_Create_Params c{};
   c.InWidth=c.InTargetWidth=3840;c.InHeight=c.InTargetHeight=2160;
   c.InPerfQualityValue=NVSDK_NGX_PerfQuality_Value_DLAA;
   c.InRoughnessMode=NVSDK_NGX_DLSS_Roughness_Mode_Packed;
   c.InUseHWDepth=NVSDK_NGX_DLSS_Depth_Type_HW;
   c.InFeatureCreateFlags=NVSDK_NGX_DLSS_Feature_Flags_IsHDR|NVSDK_NGX_DLSS_Feature_Flags_MVLowRes|NVSDK_NGX_DLSS_Feature_Flags_DepthInverted;
   if(NVSDK_NGX_FAILED(NGX_D3D12_CREATE_DLSSD_EXT(l,1,1,&handle,params,&c))){
    data=Constants{};status(L"RR create failed. Native");return;
   }
  }
 }
 bool evaluate(ID3D12GraphicsCommandList* l){
  NVSDK_NGX_D3D12_DLSSD_Eval_Params e{};
  e.pInColor=tex[0].Get();e.pInOutput=tex[3].Get();
  e.pInDiffuseAlbedo=tex[4].Get();e.pInSpecularAlbedo=tex[5].Get();
  e.pInNormals=tex[6].Get();e.pInSpecularHitDistance=tex[7].Get();
  // Captured geometry and normals are already in view space.
  float view[16]{},proj[16]{};
  view[0]=view[5]=view[10]=view[15]=1;
  proj[0]=1870.615f/1920;proj[5]=1870.615f/1080;proj[11]=1;proj[14]=.01f;
  e.pInWorldToViewMatrix=view;e.pInViewToClipMatrix=proj;
  e.pInDepth=tex[1].Get();e.pInMotionVectors=tex[2].Get();
  e.InMVScaleX=e.InMVScaleY=1;e.InReset=!frame||!data.history;
  e.InJitterOffsetX=data.x;e.InJitterOffsetY=data.y;
  e.InRenderSubrectDimensions={data.w,data.h};
  if(NVSDK_NGX_FAILED(NGX_D3D12_EVALUATE_DLSSD_EXT(l,handle,params,&e))){data.enabled=2;return false;}
  if(!frame++)status(L"Ray Reconstruction active");
  return true;
 }
};
}
