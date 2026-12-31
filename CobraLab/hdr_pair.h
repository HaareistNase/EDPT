#pragma once
#include "gpu_feed.h"
#include <cstring>
namespace feed {
// One pair at a time. Only identical packed HDR pixels count as a match.
// The two copies stay local and are read only after the owning slot fence.
struct HdrPair {
 ComPtr<ID3D12Resource> staging;
 D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
 UINT64 stride=0;
 int owner=-1;
 UINT row=0;
 long long key=0;
 bool init(ID3D12Device* d,ID3D12Resource* image){
  if(owner!=-1)return false;
  if(staging)return true;
  auto desc=image->GetDesc();
  if(desc.Format!=DXGI_FORMAT_R11G11B10_FLOAT||desc.SampleDesc.Count!=1)return false;
  UINT64 bytes=0;
  d->GetCopyableFootprints(&desc,0,1,0,&layout,nullptr,nullptr,&bytes);
  stride=(bytes+511ull)&~511ull;
  D3D12_HEAP_PROPERTIES h{};h.Type=D3D12_HEAP_TYPE_READBACK;
  D3D12_RESOURCE_DESC b{};b.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;b.Width=2*stride;
  b.Height=b.DepthOrArraySize=b.MipLevels=b.SampleDesc.Count=1;b.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  return SUCCEEDED(d->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&b,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&staging)));
 }
 void copy(ID3D12GraphicsCommandList* l,ID3D12Resource* image,UINT side){
  D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  b.Transition={image,0,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_SOURCE};
  l->ResourceBarrier(1,&b);
  D3D12_TEXTURE_COPY_LOCATION dst{},src{};
  dst.pResource=staging.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  dst.PlacedFootprint=layout;dst.PlacedFootprint.Offset=side*stride;
  src.pResource=image;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  l->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
  std::swap(b.Transition.StateBefore,b.Transition.StateAfter);l->ResourceBarrier(1,&b);
 }
 int compare(){
  owner=-1;
  D3D12_RANGE read{0,2*stride},none{};
  void* data=nullptr;
  if(FAILED(staging->Map(0,&read,&data)))return -2;
  int diff=0;
  for(UINT y=0;y<layout.Footprint.Height;y++){
   auto a=static_cast<BYTE*>(data)+size_t(y)*layout.Footprint.RowPitch;
   auto b=a+stride;
   if(memcmp(a,b,4*layout.Footprint.Width))
    for(UINT x=0;x<layout.Footprint.Width;x++)diff+=memcmp(a+4*x,b+4*x,4)!=0;
  }
  staging->Unmap(0,&none);return diff;
 }
};
}
