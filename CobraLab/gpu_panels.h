#pragma once
#include "gpu_feed.h"
namespace feed {
struct Panels {
 ComPtr<ID3D11ComputeShader> extract;
 ComPtr<ID3D11UnorderedAccessView> dest,glareDest;
 std::array<ComPtr<ID3D11Texture2D>,5> surfaces;
 std::array<ComPtr<ID3D11ShaderResourceView>,5> views;
 bool effects=false;
 unsigned next=0;
 void init(ID3D11Device* d,Shared& hud,Shared& glare,Shared& sky,ID3DBlob* code){
  GPU(d->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&extract));
  GPU(d->CreateUnorderedAccessView(glare.texture.Get(),nullptr,&glareDest));
  GPU(d->CreateUnorderedAccessView(hud.texture.Get(),nullptr,&dest));
  D3D11_TEXTURE2D_DESC desc{};desc.Width=3840;desc.Height=2160;
  desc.Format=DXGI_FORMAT_R11G11B10_FLOAT;desc.SampleDesc.Count=desc.MipLevels=desc.ArraySize=1;
  desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  for(int i=0;i<5;i++){
   if(i==4)surfaces[i]=sky.texture;
   else GPU(d->CreateTexture2D(&desc,nullptr,&surfaces[i]));
   GPU(d->CreateShaderResourceView(surfaces[i].Get(),nullptr,&views[i]));
  }
 }
 // Capture only the change made by late blended UI on the swap target.
 ComPtr<ID3D11Texture2D> candidate,late[2];
 ComPtr<ID3D11ShaderResourceView> lateView[2];
 bool lateReady=false,opaqueMenu=false,sideFocus=false,docked=false;
 void begin(){next=0;effects=false;candidate.Reset();lateReady=false;}
 void captureLate(ID3D11DeviceContext* c,ID3D11Texture2D* target){
  if(!target||candidate.Get()==target)return;
  ComPtr<ID3D11BlendState> blend;
  c->OMGetBlendState(&blend,nullptr,nullptr);
  if(!blend)return;
  D3D11_BLEND_DESC bs{};blend->GetDesc(&bs);
  if(!bs.RenderTarget[0].BlendEnable)return;
  D3D11_TEXTURE2D_DESC desc{};target->GetDesc(&desc);
  if(desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM&&desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM)return;
  ComPtr<ID3D11Device> d;c->GetDevice(&d);
  desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;desc.MiscFlags=0;
  for(int j=0;j<2;j++){
   D3D11_TEXTURE2D_DESC old{};
   if(late[j])late[j]->GetDesc(&old);
   if(old.Format!=desc.Format||!lateView[j]){
    lateView[j].Reset();late[j].Reset();
    GPU(d->CreateTexture2D(&desc,nullptr,&late[j]));
    GPU(d->CreateShaderResourceView(late[j].Get(),nullptr,&lateView[j]));
   }
  }
  candidate=target;c->CopyResource(late[0].Get(),target);
 }
 void finishLate(ID3D11DeviceContext* c,ID3D11Texture2D* target){
  lateReady=target&&candidate.Get()==target;
  if(lateReady)c->CopyResource(late[1].Get(),target);
  candidate.Reset();
 }
 bool snapshot(ID3D11DeviceContext* ctx,UINT stage,ID3D11Texture2D* source){
  if(!source||stage!=next||stage>=4){next=5;return false;}
  D3D11_TEXTURE2D_DESC desc{};source->GetDesc(&desc);
  if(desc.Width!=3840||desc.Height!=2160||desc.Format!=DXGI_FORMAT_R11G11B10_FLOAT||
     desc.SampleDesc.Count!=1||desc.ArraySize!=1||desc.MipLevels!=1){next=5;return false;}
  ctx->CopyResource(surfaces[next++].Get(),source);return true;
 }
 bool publish(ID3D11DeviceContext* ctx){
  if(next!=4)return false;
  ID3D11ShaderResourceView* sources[10]{};
  // Reuse a view as a presence flag for the isolated compute pass.
  if(docked)sources[9]=views[0].Get();
  if(sideFocus)sources[8]=views[0].Get();
  if(opaqueMenu)sources[7]=views[0].Get();
  if(lateReady){sources[5]=lateView[0].Get();sources[6]=lateView[1].Get();}
  for(int i=0;i<5;i++)sources[i]=views[i].Get();
  if(!effects)ctx->CopyResource(surfaces[4].Get(),surfaces[0].Get());
  ctx->CSSetShader(extract.Get(),nullptr,0);
  ID3D11UnorderedAccessView* outputs[]={dest.Get(),glareDest.Get()};
  ctx->CSSetShaderResources(1,10,sources);ctx->CSSetUnorderedAccessViews(1,2,outputs,nullptr);
  ctx->Dispatch(480,270,1);
  ID3D11ShaderResourceView* empty[10]{};ID3D11UnorderedAccessView* none[2]{};
  ctx->CSSetShaderResources(1,10,empty);ctx->CSSetUnorderedAccessViews(1,2,none,nullptr);
  ctx->CSSetShader(nullptr,nullptr,0);
  next=0;return true;
 }
};
}
