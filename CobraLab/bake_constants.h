#pragma once
#include "gpu_feed.h"
#include <cstring>
namespace feed {
// b1: 14 uint4 values. D3D11.1 range bindings require 16-constant alignment.
// Only used on the immediate context with the private bake state active.
struct BakeConstants {
 using Data=std::array<UINT,56>;
 static_assert(sizeof(Data)==224);
 static constexpr UINT stride=256, bytes=65536;
 ComPtr<ID3D11Buffer> original,ring;
 UINT cursor=0;
 bool enabled=false;
 void init(ID3D11Device* device){
  D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(Data);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  GPU(device->CreateBuffer(&b,nullptr,&original));
  D3D11_FEATURE_DATA_D3D11_OPTIONS caps{};
  if(FAILED(device->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS,&caps,sizeof(caps)))||
     !caps.ConstantBufferOffsetting||!caps.MapNoOverwriteOnDynamicConstantBuffer)return;
  b.ByteWidth=bytes;b.Usage=D3D11_USAGE_DYNAMIC;b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
  enabled=SUCCEEDED(device->CreateBuffer(&b,nullptr,&ring));
 }
 void upload(ID3D11DeviceContext1* c,const Data& data){
  if(enabled){
   D3D11_MAPPED_SUBRESOURCE mapped{};
   // Discard renames the entire page before any previously submitted range
   // could be overwritten. No assumptions about frame boundaries or fences.
   if(SUCCEEDED(c->Map(ring.Get(),0,cursor?D3D11_MAP_WRITE_NO_OVERWRITE:D3D11_MAP_WRITE_DISCARD,0,&mapped))){
    std::memcpy(static_cast<BYTE*>(mapped.pData)+cursor,data.data(),sizeof(Data));
    c->Unmap(ring.Get(),0);
    const UINT first=cursor/16,count=stride/16;
    c->CSSetConstantBuffers1(1,1,ring.GetAddressOf(),&first,&count);
    cursor=(cursor+stride)%bytes;
    return;
   }
   enabled=false;
  }
  c->CSSetConstantBuffers(1,1,original.GetAddressOf());
  c->UpdateSubresource(original.Get(),0,nullptr,data.data(),0,0);
 }
};
}
