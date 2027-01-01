#pragma once
#include "gpu_feed.h"
namespace feed {
struct Panels {
 // Stages 1 and 2 bracket only the additive flare draw.
 ComPtr<ID3D11Texture2D> planetScratch,skyTarget,before,after;
 ComPtr<ID3D11RenderTargetView> skyRT;
 bool effects=false;
 unsigned next=0;
 void init(ID3D11Device* d,Shared& pre,Shared& post,Shared& sky,ID3DBlob*){
  D3D11_TEXTURE2D_DESC desc{};desc.Width=frameWidth;desc.Height=frameHeight;
  desc.Format=DXGI_FORMAT_R11G11B10_FLOAT;desc.SampleDesc.Count=desc.MipLevels=desc.ArraySize=1;
  desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  GPU(d->CreateTexture2D(&desc,nullptr,&planetScratch));
  GPU(d->CreateRenderTargetView(sky.texture.Get(),nullptr,&skyRT));
  skyTarget=sky.texture;before=pre.texture;after=post.texture;
 }
 // Only the identity/readiness check is consumed. There is no late texture reader.
 ComPtr<ID3D11Texture2D> candidate;
 bool lateReady=false,opaqueMenu=false,sideFocus=false,shipView=false,docked=false;
 bool cockpitHud() const { return shipView||sideFocus; }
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
  candidate=target;
 }
 void finishLate(ID3D11DeviceContext*,ID3D11Texture2D* target){
  lateReady=target&&candidate.Get()==target;
  candidate.Reset();
 }
 bool snapshot(ID3D11DeviceContext* ctx,UINT stage,ID3D11Texture2D* source){
  if(!source||stage!=next||stage>=4){next=5;return false;}
  D3D11_TEXTURE2D_DESC desc{};source->GetDesc(&desc);
  if(desc.Width!=frameWidth||desc.Height!=frameHeight||desc.Format!=DXGI_FORMAT_R11G11B10_FLOAT||
     desc.SampleDesc.Count!=1||desc.ArraySize!=1||desc.MipLevels!=1){next=5;return false;}
  // Without a flare the shader skips both samples.
  if(stage==1)ctx->CopyResource(before.Get(),source);
  if(stage==2)ctx->CopyResource(after.Get(),source);
  ++next;return true;
 }
 bool publish(ID3D11DeviceContext* ctx){
  if(next!=4)return false;
  if(!effects){const float black[4]={};ctx->ClearRenderTargetView(skyRT.Get(),black);}
  next=0;return true;
 }
};
}

