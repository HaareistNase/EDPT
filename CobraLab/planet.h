#pragma once
#include "feed_generated/planet.h"
#include "feed_generated/ground.h"
#include "feed_generated/terrain.h"
#include "feed_generated/retain.h"
namespace feed {
struct PlanetLayer {
 Shared layer;
 ComPtr<ID3D11UnorderedAccessView> out;
 ComPtr<ID3D11ComputeShader> extract;
 ComPtr<ID3D11ShaderResourceView> prior,scene,stencil;
 bool pending=false,ready=false,diskDraw=false,diskOnly=false;
 void init(ID3D11Device* a,ID3D12Device* d,ID3D11Texture2D* scratch){
  layer.init(a,d,frameWidth,frameHeight+1,DXGI_FORMAT_R16G16B16A16_FLOAT,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
  GPU(a->CreateUnorderedAccessView(layer.texture.Get(),nullptr,&out));
  GPU(a->CreateComputeShader(planetShader,sizeof(planetShader),nullptr,&extract));
  GPU(a->CreateShaderResourceView(scratch,nullptr,&prior));
 }
 ComPtr<ID3D11UnorderedAccessView> historyOut;
 ComPtr<ID3D11ShaderResourceView> historyView;
 ComPtr<ID3D11ComputeShader> retainCS;
 bool retained=false;
 enum Batch {none,writing,closed} batch=none;
 bool terrainReady=false;
 ComPtr<ID3D11Texture2D> gb[2];
 ComPtr<ID3D11ShaderResourceView> gbView[2],finalView,soilView;
 ComPtr<ID3D11ComputeShader> terrainCS,groundCS;
 void begin(){retained=false;diskDraw=diskOnly=pending=ready=terrainReady=false;batch=none;}
 void trackTerrain(ID3D11DeviceContext4* c,ID3D11Texture2D* normals,bool match,ID3DDeviceContextState* isolated){
  if(match&&batch==closed){
   if(!historyOut){
    ComPtr<ID3D11Device> d;c->GetDevice(&d);
    D3D11_TEXTURE2D_DESC desc{frameWidth,frameHeight,1,1,DXGI_FORMAT_R32_UINT,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS};
    ComPtr<ID3D11Texture2D> tex;
    GPU(d->CreateTexture2D(&desc,nullptr,&tex));
    GPU(d->CreateShaderResourceView(tex.Get(),nullptr,&historyView));
    GPU(d->CreateComputeShader(retainShader,sizeof(retainShader),nullptr,&retainCS));
    GPU(d->CreateUnorderedAccessView(tex.Get(),nullptr,&historyOut));
   }
   ComPtr<ID3DDeviceContextState> saved;c->SwapDeviceContextState(isolated,&saved);
   if(!retained){UINT zero[4]{};c->ClearUnorderedAccessViewUint(historyOut.Get(),zero);}
   ID3D11ShaderResourceView* inputs[]={gbView[0].Get(),gbView[1].Get()};
   c->CSSetShaderResources(0,2,inputs);
   c->CSSetUnorderedAccessViews(1,1,historyOut.GetAddressOf(),nullptr);
   c->CSSetShader(retainCS.Get(),nullptr,0);
   c->Dispatch((frameWidth+7)/8,(frameHeight+7)/8,1);
   ID3D11UnorderedAccessView* clear=nullptr;c->CSSetUnorderedAccessViews(1,1,&clear,nullptr);
   ID3D11ShaderResourceView* empty[2]{};c->CSSetShaderResources(0,2,empty);
   c->CSSetShader(nullptr,nullptr,0);c->SwapDeviceContextState(saved.Get(),nullptr);
   retained=true;batch=none;
  }
  if(!((match&&batch==none)||(!match&&batch==writing)))return;
  UINT i=match?0:1;
  if(!gb[i]){
   ComPtr<ID3D11Device> d;c->GetDevice(&d);
   D3D11_TEXTURE2D_DESC desc{frameWidth,frameHeight,1,1,DXGI_FORMAT_R10G10B10A2_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
   GPU(d->CreateTexture2D(&desc,nullptr,&gb[i]));
   GPU(d->CreateShaderResourceView(gb[i].Get(),nullptr,&gbView[i]));
   if(!groundCS)GPU(d->CreateComputeShader(groundShader,sizeof(groundShader),nullptr,&groundCS));
   if(!terrainCS)GPU(d->CreateComputeShader(terrainShader,sizeof(terrainShader),nullptr,&terrainCS));
  }
  c->CopyResource(gb[i].Get(),normals);
  batch=match?writing:closed;
 }
 void finishTerrain(ID3D11DeviceContext4* c,ID3DDeviceContextState* isolated,ID3D11Texture2D* hdr,ID3D11Texture2D* normals,ID3D11Texture2D* soil){
  if(ready||batch!=closed||!view(soil,DXGI_FORMAT_R8G8B8A8_UNORM,soilView)||!view(normals,DXGI_FORMAT_R10G10B10A2_UNORM,finalView)||
     !view(hdr,DXGI_FORMAT_R11G11B10_FLOAT,scene) )return;
  ComPtr<ID3DDeviceContextState> saved;
  c->SwapDeviceContextState(isolated,&saved);
  ID3D11ShaderResourceView* inputs[]={gbView[0].Get(),gbView[1].Get(),finalView.Get(),scene.Get(),soilView.Get(),retained?historyView.Get():nullptr};
  c->CSSetShaderResources(0,6,inputs);
  c->CSSetUnorderedAccessViews(0,1,out.GetAddressOf(),nullptr);
  c->CSSetShader(terrainCS.Get(),nullptr,0);
  c->Dispatch((frameWidth+7)/8,(frameHeight+7)/8,1);
  c->CSSetShader(groundCS.Get(),nullptr,0);c->Dispatch(1,1,1);
  ID3D11UnorderedAccessView* clear=nullptr;c->CSSetUnorderedAccessViews(0,1,&clear,nullptr);
  ID3D11ShaderResourceView* empty[6]{};c->CSSetShaderResources(0,6,empty);
  c->CSSetShader(nullptr,nullptr,0);
  c->SwapDeviceContextState(saved.Get(),nullptr);
  terrainReady=ready=true;
 }
 static bool view(ID3D11Texture2D* t,DXGI_FORMAT fmt,ComPtr<ID3D11ShaderResourceView>& v){
  if(!t)return false;
  ComPtr<ID3D11Resource> res;
  if(v){v->GetResource(&res);if(res.Get()==t)return true;}
  v.Reset();
  D3D11_TEXTURE2D_DESC desc{};t->GetDesc(&desc);
  if(!(desc.BindFlags&D3D11_BIND_SHADER_RESOURCE))return false;
  ComPtr<ID3D11Device> d;t->GetDevice(&d);
  D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
  srv.Format=fmt;srv.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;srv.Texture2D.MipLevels=1;
  return SUCCEEDED(d->CreateShaderResourceView(t,&srv,&v));
 }
 void finish(ID3D11DeviceContext4* c,ID3DDeviceContextState* isolated,ID3D11Texture2D* hdr,ID3D11Texture2D* depth,bool surfaceOnly=false){
  if(!view(hdr,DXGI_FORMAT_R11G11B10_FLOAT,scene)||
     !view(depth,DXGI_FORMAT_X32_TYPELESS_G8X24_UINT,stencil))return;
  ComPtr<ID3DDeviceContextState> saved;
  c->SwapDeviceContextState(isolated,&saved);
  ID3D11ShaderResourceView* inputs[]={surfaceOnly?scene.Get():prior.Get(),scene.Get(),stencil.Get()};
  // Identical inputs suppress the delta mask. Only surface stencil 16/20 survives.
  diskOnly=surfaceOnly;
  c->CSSetShaderResources(0,3,inputs);
  c->CSSetUnorderedAccessViews(0,1,out.GetAddressOf(),nullptr);
  c->CSSetShader(extract.Get(),nullptr,0);
  c->Dispatch((frameWidth+7)/8,(frameHeight+7)/8,1);
  ID3D11UnorderedAccessView* clear=nullptr;
  c->CSSetUnorderedAccessViews(0,1,&clear,nullptr);
  ID3D11ShaderResourceView* empty[3]{};
  c->CSSetShaderResources(0,3,empty);
  c->CSSetShader(nullptr,nullptr,0);
  c->SwapDeviceContextState(saved.Get(),nullptr);
  ready=true;
 }
};
}
