#pragma once
#include "gpu_feed.h"
namespace feed {
// Resolve on the same queue and consume only after the existing frame fence.
struct FrameTimes {
 ComPtr<ID3D12QueryHeap> heap;
 ComPtr<ID3D12Resource> readback;
 UINT64 frequency=0;
 double direct=0,indirect=0,finish=0;
 double copy=0,build=0,shade=0,output=0,wait=0,present=0;
 void init(ID3D12Device* d,ID3D12CommandQueue* q){
  GPU(q->GetTimestampFrequency(&frequency));
  D3D12_QUERY_HEAP_DESC h{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,7,0};
  GPU(d->CreateQueryHeap(&h,IID_PPV_ARGS(&heap)));
  D3D12_HEAP_PROPERTIES props{};props.Type=D3D12_HEAP_TYPE_READBACK;
  D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
  desc.Width=56;desc.Height=desc.DepthOrArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
  desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  GPU(d->CreateCommittedResource(&props,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&readback)));
 }
 void stamp(ID3D12GraphicsCommandList* l,UINT index){
  l->EndQuery(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,index);
  if(index==4)l->ResolveQueryData(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,7,readback.Get(),0);
 }
 void collect(){
  D3D12_RANGE bytes{0,56},none{0,0};void* data;
  GPU(readback->Map(0,&bytes,&data));
  UINT64 t[7];memcpy(t,data,sizeof(t));readback->Unmap(0,&none);
  double unit=1000./frequency;
  copy=(t[1]-t[0])*unit;build=(t[2]-t[1])*unit;
  direct=(t[5]-t[2])*unit;indirect=(t[6]-t[5])*unit;finish=(t[3]-t[6])*unit;
  shade=(t[3]-t[2])*unit;output=(t[4]-t[3])*unit;
 }
};
}
