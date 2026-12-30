#pragma once
#include <map>
#include "nvsdk_ngx.h"
#include "nvsdk_ngx_helpers.h"
#include "nvsdk_ngx_helpers_d3d.h"
#pragma comment(lib,"advapi32.lib")
#pragma comment(lib,"nvsdk_ngx_d.lib")
namespace feed {
struct Quality {
 struct Config {UINT layers,w,h,history; float x,y;} config{};
 ComPtr<ID3D12Resource> input[3],previous,table[FrameTimes::slots];
 std::vector<Stream::Span> preceding;
 NVSDK_NGX_Handle* handle=nullptr;
 NVSDK_NGX_Parameter* params=nullptr;
 ID3D12Device* owner=nullptr;
 bool requested=false,failed=false;
 UINT frame=0;
 std::wstring dir;
 void status(const wchar_t* state){
  wchar_t msg[256];swprintf_s(msg,L"DLSS Quality %s (%ux%u -> %ux%u)",state,config.w,config.h,frameWidth,frameHeight);
  OutputDebugStringW(msg);
  FILE* f=nullptr;
  if(!_wfopen_s(&f,(dir+L"\\EDPT-DLSS.log").c_str(),L"a")){
   fwprintf(f,L"%ls\n",msg);fclose(f);
  }
 }
 bool fail(const wchar_t* s){failed=true;requested=false;status(s);return false;}
 void reset(){frame=0;preceding.clear();config.history=0;}
 ~Quality(){
  if(handle)NVSDK_NGX_D3D12_ReleaseFeature(handle);
  if(params)NVSDK_NGX_D3D12_DestroyParameters(params);
  if(owner)NVSDK_NGX_D3D12_Shutdown1(owner);
 }
 bool init(ID3D12Device* d){
  wchar_t file[32768]{};GetModuleFileNameW(nullptr,file,32768);
  dir=file;dir.resize(dir.find_last_of(L"\\/"));
  if(GetFileAttributesW((dir+L"\\nvngx_dlss.dll").c_str())==INVALID_FILE_ATTRIBUTES)return fail(L"missing nvngx_dlss.dll, native");
  if(NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_Init_with_ProjectID("52a62a81-34d3-4277-91f7-a765d626cd02",NVSDK_NGX_ENGINE_TYPE_CUSTOM,"10.3",dir.c_str(),d))){return fail(L"NGX initialization failed");}
  owner=d;int available=0;UINT a,b,c,e;float sharpness;
  constexpr auto quality=NVSDK_NGX_PerfQuality_Value_MaxQuality;
  if(NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_GetCapabilityParameters(&params))||
     NVSDK_NGX_FAILED(params->Get(NVSDK_NGX_Parameter_SuperSampling_Available,&available))||!available||
     NVSDK_NGX_FAILED(NGX_DLSS_GET_OPTIMAL_SETTINGS(params,frameWidth,frameHeight,quality,&config.w,&config.h,&a,&b,&c,&e,&sharpness))||
     !config.w||!config.h||config.w>=frameWidth||config.h>=frameHeight)return fail(L"unavailable, native");
  DXGI_FORMAT formats[]={DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R16G16_FLOAT};
  for(UINT i=0;i<3;i++){
   D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
   D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
   desc.Width=config.w;desc.Height=config.h;desc.DepthOrArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
   desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;desc.Format=formats[i];
   if(FAILED(d->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&input[i]))))return fail(L"allocation failed, native");
  }
  return true;
 }
 bool create(ID3D12GraphicsCommandList* l){
  if(handle)return true;
  NVSDK_NGX_DLSS_Create_Params c{};
  c.Feature.InWidth=config.w;c.Feature.InHeight=config.h;
  c.Feature.InTargetWidth=frameWidth;c.Feature.InTargetHeight=frameHeight;
  c.Feature.InPerfQualityValue=NVSDK_NGX_PerfQuality_Value_MaxQuality;
  c.InFeatureCreateFlags=NVSDK_NGX_DLSS_Feature_Flags_IsHDR|NVSDK_NGX_DLSS_Feature_Flags_MVLowRes|
   NVSDK_NGX_DLSS_Feature_Flags_DepthInverted|NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
  if(NVSDK_NGX_FAILED(NGX_D3D12_CREATE_DLSS_EXT(l,1,1,&handle,params,&c)))return fail(L"creation failed, native");
  return true;
 }
 void match(const Stream& stream,UINT slot){
  config.history=0;
  auto halton=[](UINT n,UINT b){float v=0,f=1;while(n){f/=b;v+=f*(n%b);n/=b;}return v-.5f;};
  UINT phase=frame%18+1;config.x=halton(phase,2);config.y=halton(phase,3);
  if(stream.spans.size()>65536){preceding.clear();return;}
  std::map<Stream::DrawKey,UINT> offsets,counts;
  for(auto& d:preceding)if(!offsets.emplace(d.key,d.start).second)offsets[d.key]=UINT_MAX;
  for(auto& d:stream.spans)counts[d.key]++;
  void* mapped;GPU(table[slot]->Map(0,nullptr,&mapped));auto ptr=static_cast<UINT*>(mapped);
  for(auto& d:stream.spans){
   auto it=offsets.find(d.key);
   *ptr++=d.start;
   UINT index=counts[d.key]==1&&it!=offsets.end()?it->second:UINT_MAX;
   *ptr++=index;
   if(index!=UINT_MAX)config.history=UINT(stream.spans.size());
  }
  table[slot]->Unmap(0,nullptr);preceding=stream.spans;
 }
 bool evaluate(ID3D12GraphicsCommandList* l,ID3D12Resource* output){
  NVSDK_NGX_D3D12_DLSS_Eval_Params e{};
  e.Feature.pInColor=input[0].Get();e.Feature.pInOutput=output;
  e.pInDepth=input[1].Get();e.pInMotionVectors=input[2].Get();
  e.InMVScaleX=e.InMVScaleY=1;e.InReset=!frame||!config.history;
  e.InJitterOffsetX=config.x;e.InJitterOffsetY=config.y;
  e.InRenderSubrectDimensions={config.w,config.h};
  if(NVSDK_NGX_FAILED(NGX_D3D12_EVALUATE_DLSS_EXT(l,handle,params,&e)))return fail(L"evaluation failed, native");
  if(!frame++)status(L"active");
  return true;
 }
};
}
