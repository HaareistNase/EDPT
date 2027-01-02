#pragma once
#include <chrono>
#include <string>
#include "nvsdk_ngx.h"
#include "nvsdk_ngx_helpers.h"
#include "nvsdk_ngx_helpers_d3d.h"
#include "nvsdk_ngx_helpers_dlssd_d3d.h"
#pragma comment(lib,"advapi32.lib")
#pragma comment(lib,"nvsdk_ngx_d.lib")

namespace feed {
// The renderer owns the device, command list and barriers. Keep this object
// alive until the last command referencing the feature has retired.
struct NvEval {
 UINT w=0,h=0,targetW=0,targetH=0;
 bool rr=false,attempted=false,failed=false,started=false;
 float focal2160=1870.615f;
 const char* status="NGX off";
 NVSDK_NGX_PerfQuality_Value quality=NVSDK_NGX_PerfQuality_Value_DLAA;
 NVSDK_NGX_Handle* handle=nullptr;
 NVSDK_NGX_Parameter* params=nullptr;
 ID3D12Device* owner=nullptr;
 using Clock=std::chrono::steady_clock;
 Clock::time_point last{};
 NvEval()=default;
 NvEval(const NvEval&)=delete;
 NvEval& operator=(const NvEval&)=delete;
 ~NvEval(){
  if(handle)NVSDK_NGX_D3D12_ReleaseFeature(handle);
  if(params)NVSDK_NGX_D3D12_DestroyParameters(params);
  if(owner)NVSDK_NGX_D3D12_Shutdown1(owner);
 }
 bool fail(const char* message){
  status=message;
  failed=true;
  OutputDebugStringA(message);
  return false;
 }
 bool init(ID3D12Device* d,UINT mode,bool useRR){
  if(attempted)return false;
  attempted=true;
  if(!d||!mode||mode>4||!frameWidth||!frameHeight)return fail("NGX invalid configuration");
  rr=useRR;
  targetW=frameWidth;targetH=frameHeight;
  if(mode==2)quality=NVSDK_NGX_PerfQuality_Value_MaxQuality;
  if(mode==3)quality=NVSDK_NGX_PerfQuality_Value_Balanced;
  if(mode==4)quality=NVSDK_NGX_PerfQuality_Value_MaxPerf;
  wchar_t file[32768]{};
  DWORD n=GetModuleFileNameW(nullptr,file,32768);
  if(!n||n>=32768)return fail("NGX application path unavailable");
  std::wstring dir(file,n);
  dir=dir.substr(0,dir.find_last_of(L"\\/"));
  if(GetFileAttributesW((dir+(rr?L"\\nvngx_dlssd.dll":L"\\nvngx_dlss.dll")).c_str())==INVALID_FILE_ATTRIBUTES)
   return fail(rr?"Missing nvngx_dlssd.dll":"Missing nvngx_dlss.dll");
  if(NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_Init_with_ProjectID("52a62a81-34d3-4277-91f7-a765d626cd02",
      NVSDK_NGX_ENGINE_TYPE_CUSTOM,"10.3",dir.c_str(),d)))return fail("NGX initialization failed");
  owner=d;
  int available=0;
  const char* capability=rr?NVSDK_NGX_Parameter_SuperSamplingDenoising_Available:NVSDK_NGX_Parameter_SuperSampling_Available;
  if(NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_GetCapabilityParameters(&params))||!params||
     NVSDK_NGX_FAILED(params->Get(capability,&available))||!available)
   return fail(rr?"Ray Reconstruction unavailable":"DLSS unavailable");
  w=targetW;h=targetH;
  if(mode!=1){
   UINT maxW=0,maxH=0,minW=0,minH=0;
   float sharpness=0;
   auto settings=rr?NGX_DLSSD_GET_OPTIMAL_SETTINGS:NGX_DLSS_GET_OPTIMAL_SETTINGS;
   if(NVSDK_NGX_FAILED(settings(params,targetW,targetH,quality,&w,&h,&maxW,&maxH,&minW,&minH,&sharpness))||
      !w||!h||w>targetW||h>targetH)return fail("NGX invalid render size");
  }
  status="NGX ready";
  return true;
 }
 bool create(ID3D12GraphicsCommandList* l){
  const int flags=NVSDK_NGX_DLSS_Feature_Flags_IsHDR|NVSDK_NGX_DLSS_Feature_Flags_MVLowRes|
   NVSDK_NGX_DLSS_Feature_Flags_DepthInverted|NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
  if(rr){
   NVSDK_NGX_DLSSD_Create_Params c{};
   c.InWidth=w;c.InHeight=h;c.InTargetWidth=targetW;c.InTargetHeight=targetH;
   c.InPerfQualityValue=quality;c.InFeatureCreateFlags=flags;
   c.InRoughnessMode=NVSDK_NGX_DLSS_Roughness_Mode_Packed;
   c.InUseHWDepth=NVSDK_NGX_DLSS_Depth_Type_HW;
   if(NVSDK_NGX_FAILED(NGX_D3D12_CREATE_DLSSD_EXT(l,1,1,&handle,params,&c))||!handle)
    return fail("RR creation failed");
  }else{
   NVSDK_NGX_DLSS_Create_Params c{};
   c.Feature.InWidth=w;c.Feature.InHeight=h;
   c.Feature.InTargetWidth=targetW;c.Feature.InTargetHeight=targetH;
   c.Feature.InPerfQualityValue=quality;c.InFeatureCreateFlags=flags;
   if(NVSDK_NGX_FAILED(NGX_D3D12_CREATE_DLSS_EXT(l,1,1,&handle,params,&c))||!handle)
    return fail("DLSS creation failed");
  }
  return true;
 }
 bool eval(ID3D12GraphicsCommandList* l,ID3D12Resource** inputs,ID3D12Resource* out,float jitterX,float jitterY,bool reset){
  if(failed||!owner||!l||!inputs||!out)return false;
  for(UINT i=0;i<(rr?7u:3u);++i)if(!inputs[i])return fail("NGX missing input");
  if(!handle&&!create(l))return false;
  auto now=Clock::now();
  float dt=std::chrono::duration<float,std::milli>(now-last).count();
  reset=reset||!started||dt>250.f;
  auto common=[&](auto& e){
   e.pInDepth=inputs[1];e.pInMotionVectors=inputs[2];
   e.InMVScaleX=e.InMVScaleY=1.f;
   e.InReset=reset;e.InFrameTimeDeltaInMsec=reset?0.f:dt;
   e.InJitterOffsetX=jitterX;e.InJitterOffsetY=jitterY;
   e.InRenderSubrectDimensions={w,h};
  };
  if(rr){
   NVSDK_NGX_D3D12_DLSSD_Eval_Params e{};
   common(e);
   e.pInColor=inputs[0];e.pInOutput=out;
   e.pInDiffuseAlbedo=inputs[3];e.pInSpecularAlbedo=inputs[4];
   e.pInNormals=inputs[5];e.pInSpecularHitDistance=inputs[6];
   // Guides are camera-relative (+Z forward). Use the unjittered
   // infinite reverse-Z projection matching gpu_draw.hlsl, depth .025/z.
   float view[16]{},projection[16]{};
   view[0]=view[5]=view[10]=view[15]=1.f;
   projection[5]=focal2160/1080.f;
   projection[0]=projection[5]*targetH/targetW;
   projection[11]=1.f;projection[14]=.025f;
   e.pInWorldToViewMatrix=view;e.pInViewToClipMatrix=projection;
   if(NVSDK_NGX_FAILED(NGX_D3D12_EVALUATE_DLSSD_EXT(l,handle,params,&e)))return fail("RR evaluation failed");
  }else{
   NVSDK_NGX_D3D12_DLSS_Eval_Params e{};
   common(e);
   e.Feature.pInColor=inputs[0];e.Feature.pInOutput=out;
   if(NVSDK_NGX_FAILED(NGX_D3D12_EVALUATE_DLSS_EXT(l,handle,params,&e)))return fail("DLSS evaluation failed");
  }
  started=true;last=now;
  status=rr?"RR active":quality==NVSDK_NGX_PerfQuality_Value_DLAA?"DLAA active":"DLSS active";
  return true;
 }
};
}
