#include <nvsdk_ngx.h>
#include <nvsdk_ngx_helpers_d3d.h>
#include <nvsdk_ngx_helpers_dlssd_d3d.h>
#define NG(x) do {auto rc=(x);if(NVSDK_NGX_FAILED(rc)){fprintf(stderr,"NGX line %d failed %x\n",__LINE__,rc);return 1;}}while(0)
struct Neural {
 NVSDK_NGX_Handle* h=nullptr;
 NVSDK_NGX_Parameter* params=nullptr;
 ID3D12Resource* tex[8]{};
 bool rr=getenv("EDPT_SR")==nullptr;
 static constexpr UINT w=2560,ht=1440,area=w*ht;
 UINT bpp[8]={8,4,4,8,8,8,4,8};
 DXGI_FORMAT fmt[8]={DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R16G16_FLOAT,DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R16G16B16A16_FLOAT};
 int init(ID3D12Device*d,ID3D12GraphicsCommandList*l){
  wchar_t dir[1024];GetCurrentDirectoryW(1024,dir);
  NG(NVSDK_NGX_D3D12_Init_with_ProjectID("52a62a81-34d3-4277-91f7-a765d626cd02",NVSDK_NGX_ENGINE_TYPE_CUSTOM,"10.3",dir,d));
  NG(NVSDK_NGX_D3D12_GetCapabilityParameters(&params));
  int avail=0;NG(params->Get(rr?NVSDK_NGX_Parameter_SuperSamplingDenoising_Available:NVSDK_NGX_Parameter_SuperSampling_Available,&avail));
  if(!avail)return 1;
  for(int i=0;i<8;i++){
   D3D12_RESOURCE_DESC t{};t.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;t.Width=(i==7?3840:w);t.Height=(i==7?2160:ht);
   t.DepthOrArraySize=t.MipLevels=t.SampleDesc.Count=1;t.Format=fmt[i];
   t.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
   D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;hp.CreationNodeMask=hp.VisibleNodeMask=1;
   OK(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&t,i==7?D3D12_RESOURCE_STATE_UNORDERED_ACCESS:D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&tex[i])));
  }
  int flags=NVSDK_NGX_DLSS_Feature_Flags_IsHDR|NVSDK_NGX_DLSS_Feature_Flags_MVLowRes|NVSDK_NGX_DLSS_Feature_Flags_DepthInverted;
  if(rr){
   NVSDK_NGX_DLSSD_Create_Params c{};c.InWidth=w;c.InHeight=ht;c.InTargetWidth=3840;c.InTargetHeight=2160;
   c.InRoughnessMode=NVSDK_NGX_DLSS_Roughness_Mode_Packed;c.InUseHWDepth=NVSDK_NGX_DLSS_Depth_Type_HW;
   c.InPerfQualityValue=NVSDK_NGX_PerfQuality_Value_MaxQuality;c.InFeatureCreateFlags=flags;
   NG(NGX_D3D12_CREATE_DLSSD_EXT(l,1,1,&h,params,&c));
  }else{
   NVSDK_NGX_DLSS_Create_Params c{};c.Feature.InWidth=w;c.Feature.InHeight=ht;c.Feature.InTargetWidth=3840;c.Feature.InTargetHeight=2160;
   c.Feature.InPerfQualityValue=NVSDK_NGX_PerfQuality_Value_MaxQuality;c.InFeatureCreateFlags=flags;
   NG(NGX_D3D12_CREATE_DLSS_EXT(l,1,1,&h,params,&c));
  }
  fprintf(stderr,"NGX %s created 2560x1440 -> 3840x2160\n",rr?"RR":"SR");return 0;
 }
 int eval(ID3D12GraphicsCommandList*l,ID3D12Resource*buf,float*cam,UINT seq,bool finalSample){
  auto transition=[&](ID3D12Resource* res,D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to){
   D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition={res,0,from,to};l->ResourceBarrier(1,&b);
  };
  auto ua=D3D12_RESOURCE_STATE_UNORDERED_ACCESS,cs=D3D12_RESOURCE_STATE_COPY_SOURCE,cd=D3D12_RESOURCE_STATE_COPY_DEST,sr=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
  auto copy=[&](int i,UINT offset){
   D3D12_TEXTURE_COPY_LOCATION a{},b{};a.pResource=buf;a.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
   UINT cw=i==7?3840:w,ch=i==7?2160:ht;a.PlacedFootprint.Offset=offset;a.PlacedFootprint.Footprint={fmt[i],cw,ch,1,cw*bpp[i]};
   b.pResource=tex[i];b.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
   if(i==7)l->CopyTextureRegion(&a,0,0,0,&b,nullptr);else l->CopyTextureRegion(&b,0,0,0,&a,nullptr);
  };
  transition(buf,ua,cs);
  UINT off=16*area;
  for(int i=0;i<(rr?7:3);i++){
   transition(tex[i],sr,cd);copy(i,off);transition(tex[i],cd,sr);off+=area*bpp[i];
  }
  float view[16]{},proj[16]{},eye[3],inv[3]{};
  for(int j=0;j<3;j++)eye[j]=(cam[8+j]-cam[12+j])/cam[11];
  for(int i=0;i<3;i++){
   float* v=cam+(i==2?12:i*4);
   inv[i]=1.f/sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
   for(int j=0;j<3;j++){view[4*j+i]=v[j]*inv[i];view[12+i]-=eye[j]*view[4*j+i];}
  }
  view[15]=1;proj[0]=inv[0];proj[5]=inv[1];proj[11]=1;proj[14]=1/cam[11];
  auto halton=[](UINT x,UINT b){float a=0,f=1;while(x){f/=b;a+=f*(x%b);x/=b;}return a-.5f;};
  float jx=halton(seq%18+1,2),jy=halton(seq%18+1,3);
  if(rr){
   NVSDK_NGX_D3D12_DLSSD_Eval_Params e{};e.pInColor=tex[0];e.pInOutput=tex[7];e.pInDepth=tex[1];e.pInMotionVectors=tex[2];
   e.pInDiffuseAlbedo=tex[3];e.pInSpecularAlbedo=tex[4];e.pInNormals=tex[5];e.pInSpecularHitDistance=tex[6];
   e.pInWorldToViewMatrix=view;e.pInViewToClipMatrix=proj;e.InReset=!seq;e.InJitterOffsetX=jx;e.InJitterOffsetY=jy;e.InRenderSubrectDimensions={w,ht};
   NG(NGX_D3D12_EVALUATE_DLSSD_EXT(l,h,params,&e));
  }else{
   NVSDK_NGX_D3D12_DLSS_Eval_Params e{};e.Feature.pInColor=tex[0];e.Feature.pInOutput=tex[7];e.pInDepth=tex[1];e.pInMotionVectors=tex[2];
   e.InReset=!seq;e.InJitterOffsetX=jx;e.InJitterOffsetY=jy;e.InRenderSubrectDimensions={w,ht};
   NG(NGX_D3D12_EVALUATE_DLSS_EXT(l,h,params,&e));
  }
  if(!finalSample){
   transition(buf,cs,ua);
   D3D12_RESOURCE_BARRIER b{};
   b.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
   b.UAV.pResource=tex[7];
   l->ResourceBarrier(1,&b);
   return 0;
  }
  transition(buf,cs,cd);transition(tex[7],ua,cs);copy(7,64*area);transition(tex[7],cs,ua);transition(buf,cd,ua);
  return 0;
 }
 void close(ID3D12Device*d){
  NVSDK_NGX_D3D12_ReleaseFeature(h);NVSDK_NGX_D3D12_DestroyParameters(params);NVSDK_NGX_D3D12_Shutdown1(d);
  for(auto t:tex)t->Release();
 }
};
