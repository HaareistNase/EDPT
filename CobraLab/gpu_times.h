#pragma once
#include "gpu_feed.h"
namespace feed {
// Resolve on the same queue and consume only after the existing frame fence.
struct FrameTimes {
 static constexpr UINT slots=2, count=8;
 struct Slot {
  ComPtr<ID3D12QueryHeap> heap;
  ComPtr<ID3D12Resource> readback;
  UINT64 ready=0;
 };
 Slot slot[slots];
 UINT current=0;
 UINT64 submitted=0,sampleFrame=0,invalid=0;
 double detail=0,total=0;
 UINT64 frequency=0;
 double direct=0,indirect=0,finish=0;
 double copy=0,build=0,shade=0,output=0,wait=0,present=0;
 void init(ID3D12Device* d,ID3D12CommandQueue* q){
  GPU(q->GetTimestampFrequency(&frequency));
  if(!frequency)throw std::runtime_error("invalid timestamp frequency");
  D3D12_QUERY_HEAP_DESC h{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,count,0};
  D3D12_HEAP_PROPERTIES props{};props.Type=D3D12_HEAP_TYPE_READBACK;
  D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
  desc.Width=count*sizeof(UINT64);desc.Height=desc.DepthOrArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
  desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  for(auto& x:slot){
   GPU(d->CreateQueryHeap(&h,IID_PPV_ARGS(&x.heap)));
   GPU(d->CreateCommittedResource(&props,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&x.readback)));
  }
 }
 void stamp(ID3D12GraphicsCommandList* l,UINT index){
  auto& heap=slot[current].heap;
  l->EndQuery(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,index);
  if(index==4)l->ResolveQueryData(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,count,slot[current].readback.Get(),0);
 }
 // Called only after this slot's even fence value has completed.
 void collect(UINT index){
  auto& x=slot[index];
  if(!x.ready)return;
  auto& readback=x.readback;
  D3D12_RANGE bytes{0,count*sizeof(UINT64)},none{0,0};void* data;
  GPU(readback->Map(0,&bytes,&data));
  UINT64 t[count];memcpy(t,data,sizeof(t));readback->Unmap(0,&none);
  const UINT64 frame=x.ready/2;
  x.ready=0;
  // 7 starts the entire list, 0 follows material mip copies.
  // 5,6,3 are consecutive markers after a single dispatch.
  if(t[7]>t[0]||t[0]>t[1]||t[1]>t[2]||t[2]>t[5]||t[5]>t[6]||t[6]>t[3]||t[3]>t[4]){
   ++invalid;return;
  }
  sampleFrame=frame;
  double unit=1000./frequency;
  detail=(t[0]-t[7])*unit;total=(t[4]-t[7])*unit;
  copy=(t[1]-t[0])*unit;build=(t[2]-t[1])*unit;
  direct=(t[5]-t[2])*unit;indirect=(t[6]-t[5])*unit;finish=(t[3]-t[6])*unit;
  shade=(t[3]-t[2])*unit;output=(t[4]-t[3])*unit;
 }
};
}
