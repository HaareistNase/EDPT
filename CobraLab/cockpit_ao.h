#pragma once
#include "feed_generated/cockpitAO.h"
#include "feed_generated/wideAO.h"
namespace feed {
// Blend only into the private material copy. Never touch Elite's depth,
// colour, HUD, or emissive buffer. Missing views leave the old AO intact.
struct CockpitAO {
 ComPtr<ID3D11PixelShader> ps,wide;
 ComPtr<ID3D11BlendState> blend;
 ComPtr<ID3D11RenderTargetView> target,ridge;
 ComPtr<ID3D11ShaderResourceView> depth,stencil;
 unsigned mode=0;
 bool enabled=false,attempted=false;
 bool prepare(ID3D11Texture2D* ds,ID3D11Texture2D* material,ID3D11Texture2D* mask){
  ComPtr<ID3D11Device> d;ds->GetDevice(&d);
  if(!attempted){
   attempted=true;
   D3D11_BLEND_DESC desc{};
   desc.IndependentBlendEnable=TRUE;
   desc.RenderTarget[1].RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED;
   auto& rt=desc.RenderTarget[0];rt.BlendEnable=TRUE;
   rt.SrcBlend=rt.SrcBlendAlpha=rt.DestBlend=rt.DestBlendAlpha=D3D11_BLEND_ONE;
   rt.BlendOp=rt.BlendOpAlpha=D3D11_BLEND_OP_MIN;
   rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALPHA;
   if(FAILED(d->CreatePixelShader(cockpitShader,sizeof(cockpitShader),nullptr,&ps))||
      FAILED(d->CreatePixelShader(wideShader,sizeof(wideShader),nullptr,&wide))||
      FAILED(d->CreateBlendState(&desc,&blend))||
      FAILED(d->CreateRenderTargetView(mask,nullptr,&ridge))||
      FAILED(d->CreateRenderTargetView(material,nullptr,&target)))return false;
  }
  if(!target)return false;
  if(depth&&stencil){
   ComPtr<ID3D11Resource> src;depth->GetResource(&src);
   if(src.Get()==ds)return true;
  }
  D3D11_TEXTURE2D_DESC t;ds->GetDesc(&t);
  if(t.Format!=DXGI_FORMAT_R32G8X24_TYPELESS||!(t.BindFlags&D3D11_BIND_SHADER_RESOURCE))return false;
  D3D11_SHADER_RESOURCE_VIEW_DESC v{};
  v.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;v.Texture2D.MipLevels=1;
  v.Format=DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
  if(FAILED(d->CreateShaderResourceView(ds,&v,depth.ReleaseAndGetAddressOf())))return false;
  v.Format=DXGI_FORMAT_X32_TYPELESS_G8X24_UINT;
  return SUCCEEDED(d->CreateShaderResourceView(ds,&v,stencil.ReleaseAndGetAddressOf()));
 }
 void draw(ID3D11DeviceContext* c,ID3D11VertexShader* vs,ID3D11Buffer* size,ID3D11ShaderResourceView* lamps,UINT w,UINT h,bool allSurfaces){
  ID3D11ShaderResourceView* views[]={depth.Get(),stencil.Get(),lamps};
  D3D11_VIEWPORT vp{0,0,float(w),float(h),0,1};
  c->RSSetViewports(1,&vp);
  const float zero[4]={};
  c->ClearRenderTargetView(ridge.Get(),zero);
  ID3D11RenderTargetView* targets[]={target.Get(),ridge.Get()};
  c->OMSetRenderTargets(2,targets,nullptr);
  c->OMSetBlendState(blend.Get(),nullptr,~0u);
  c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  c->VSSetShader(vs,nullptr,0);
  c->PSSetShader(allSurfaces?wide.Get():ps.Get(),nullptr,0);
  c->PSSetShaderResources(0,3,views);
  c->PSSetConstantBuffers(0,1,&size);
  c->Draw(3,0);
 }
};
}
