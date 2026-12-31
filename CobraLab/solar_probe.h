#pragma once
#include "gpu_phase.h"
namespace feed {
// Sparse readback only. No replacement draws, no writes to the scene.
struct SolarProbe {
 static constexpr UINT limit=512, rows=4;
 UINT width=frameWidth;
 struct Entry { Digest vs,ps; UINT vertices,instances,src,dst,op,phase; };
 Entry draws[limit]{};
 ComPtr<ID3D11Texture2D> staging;
 static constexpr UINT compareRows=16,baseRow=limit*rows*2;
 bool compared=false;
 void compareHDR(ID3D11DeviceContext* c,ID3D11Texture2D* hdr,bool after){
  if(!armed||compared)return;
  for(UINT j=0;j<compareRows;++j){
   UINT y=(2*j+1)*frameHeight/(2*compareRows);
   D3D11_BOX box{0,y,0,width,y+1,1};
   c->CopySubresourceRegion(staging.Get(),0,0,baseRow+j+UINT(after)*compareRows,0,hdr,0,&box);
  }
  compared=after;
 }
 UINT count=0;
 bool armed=false,pending=false,overflow=false;
 ULONGLONG next=0,stamp=0;
 void sample(ID3D11DeviceContext* c,ID3D11Texture2D* hdr,UINT offset){
  for(UINT j=0;j<rows;j++){
   constexpr UINT lines[rows]={954,979,1710,1760}; UINT y=lines[j]*frameHeight/2160;
   D3D11_BOX box{0,y,0,width,y+1,1};
   c->CopySubresourceRegion(staging.Get(),0,0,offset+j,0,hdr,0,&box);
  }
 }
 bool begin(ID3D11DeviceContext* c,ID3D11Texture2D* hdr,UINT n,UINT instances,Phase phase){
  if(!armed)return false;
  if(count==limit){overflow=true;return false;}
  D3D11_TEXTURE2D_DESC desc{};hdr->GetDesc(&desc);
  if(desc.Width!=width||desc.Height!=frameHeight||desc.SampleDesc.Count!=1||desc.Format!=DXGI_FORMAT_R11G11B10_FLOAT)return false;
  Entry& e=draws[count];e={};e.vertices=n;e.instances=instances;e.phase=UINT(phase);
  ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;
  c->VSGetShader(&vs,nullptr,nullptr);c->PSGetShader(&ps,nullptr,nullptr);
  UINT bytes=16;
  if(vs)vs->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,e.vs.data());
  bytes=16;if(ps)ps->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,e.ps.data());
  ComPtr<ID3D11BlendState> blend;c->OMGetBlendState(&blend,nullptr,nullptr);
  if(blend){
   D3D11_BLEND_DESC bs{};blend->GetDesc(&bs);auto& b=bs.RenderTarget[0];
   if(b.BlendEnable){e.src=b.SrcBlend;e.dst=b.DestBlend;e.op=b.BlendOp;}
  }
  sample(c,hdr,count*rows*2);return true;
 }
 void end(ID3D11DeviceContext* c,ID3D11Texture2D* hdr){
  sample(c,hdr,count*rows*2+rows);++count;
 }
 template<class Log> void tick(ID3D11DeviceContext* c,Log log,UINT interval=3000){
  if(!c)return;
  ULONGLONG now=GetTickCount64();
  if(armed){armed=false;pending=count!=0||compared;}
  if(pending){
   D3D11_MAPPED_SUBRESOURCE m{};
   HRESULT hr=c->Map(staging.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&m);
   if(hr==DXGI_ERROR_WAS_STILL_DRAWING)return;
   pending=false;
   if(FAILED(hr)){log(L"Path51 HDR map failed");return;}
   wchar_t msg[512];
   swprintf_s(msg,L"Path51 HDR ms=%llu draws=%u overflow=%u",stamp,count,UINT(overflow));log(msg);
   auto row=[&](UINT i){return reinterpret_cast<const UINT*>(static_cast<const BYTE*>(m.pData)+i*m.RowPitch);};
   if(compared){
    // Compare the same scanlines across the DX12 handoff, before later HUD draws.
    // Report exact zeros only. A difference alone does not establish a material error.
    UINT total=0,longest=0,left=0,y=0,original=0;
    for(UINT j=0;j<compareRows;++j){
     auto before=row(baseRow+j),after=row(baseRow+compareRows+j);
     UINT run=0;
     for(UINT x=0;x<width;++x){
      if(!before[x]||after[x]){run=0;continue;}
      ++total;
      if(++run>longest){
       longest=run;left=x+1-run;y=(2*j+1)*frameHeight/(2*compareRows);
       original=before[left+run/2];
      }
     }
    }
    swprintf_s(msg,L"Path51 HDR compare %ux%u rows=%u nonzeroToZero=%u longest=%u x=%u y=%u originalR11G11B10=%08x",
      width,frameHeight,compareRows,total,longest,left,y,original);log(msg);
   }
   for(UINT i=0;i<count;i++){
    auto& e=draws[i];UINT pad=0;UINT changed[rows]{},gap=0,center[rows]{},lo=width,hi=0;
    for(UINT j=0;j<rows;j++){
     UINT r=i*rows*2+j;auto a=row(r),b=row(r+rows);
     for(UINT x=0;x<width;x++){
      if(i&&a[x]!=row(r-rows)[x])++gap;
      if(a[x]==b[x])continue;
      if(j<2&&x>=1600*width/3840&&x<2080*width/3840)++pad;
      ++changed[j];if(x>=(j<2?2135:2060)*width/3840&&x<(j<2?2246:2260)*width/3840)++center[j];
      if(x<lo)lo=x;if(x>hi)hi=x;
     }
    }
    wchar_t v[33],p[33];
    for(UINT k=0;k<16;k++){swprintf_s(v+2*k,3,L"%02x",unsigned(e.vs[k]));swprintf_s(p+2*k,3,L"%02x",unsigned(e.ps[k]));}
    swprintf_s(msg,L"Path51 draw=%u phase=%u VS=%s PS=%s n=%u inst=%u blend=%u/%u/%u y954=%u y979=%u scope=%u/%u x=%u..%u gap=%u bars1710=%u bars1760=%u pad=%u",
     i,e.phase,v,p,e.vertices,e.instances,e.src,e.dst,e.op,changed[0],changed[1],center[0],center[1],lo,hi,gap,center[2],center[3],pad);log(msg);
   }
   c->Unmap(staging.Get(),0);
  }
  if(now<next)return;
  next=now+interval;
  if(!staging){
   ComPtr<ID3D11Device> d;c->GetDevice(&d);
   D3D11_TEXTURE2D_DESC t{};t.Width=width;t.Height=baseRow+2*compareRows;t.MipLevels=t.ArraySize=t.SampleDesc.Count=1;
   t.Format=DXGI_FORMAT_R11G11B10_FLOAT;t.Usage=D3D11_USAGE_STAGING;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
   if(FAILED(d->CreateTexture2D(&t,nullptr,&staging))){log(L"Path51 HDR staging failed");return;}
  }
  stamp=now;count=0;compared=false;overflow=false;armed=true;
 }
};
}

