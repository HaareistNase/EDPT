#pragma once
#include "gpu_feed.h"
#include <cstdio>
namespace feed {
struct FrameTimes {
 static constexpr UINT slots=3, capacity=600;
 struct Row { UINT64 at,t[4]; long long qpc; UINT vertices,lights,bits,checks=0,witness=0,bins=0,rebuilt=0,blocks=0; int retired=-1,current=-1; };
 struct Slot { UINT64 ready=0; bool pending=false; Row row{}; } slot[slots];
 UINT current=0,remaining=0,used=0;
 UINT64 hz=0;
 ComPtr<ID3D12QueryHeap> heap;
 ComPtr<ID3D12Resource> buffer;
 Row rows[capacity]{};
 bool pending()const{for(auto& s:slot)if(s.pending)return true;return false;}
 void start(ID3D12CommandQueue* queue,UINT frames=capacity){
  if(remaining||pending()||!frames||frames>capacity)return;
  if(!buffer){
   ComPtr<ID3D12Device> d;
   if(FAILED(queue->GetDevice(IID_PPV_ARGS(&d)))||FAILED(queue->GetTimestampFrequency(&hz))||!hz)return;
   D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,slots*4,0};
   heap.Reset();
   if(FAILED(d->CreateQueryHeap(&q,IID_PPV_ARGS(&heap))))return;
   D3D12_HEAP_PROPERTIES h{D3D12_HEAP_TYPE_READBACK};
   D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=slots*32;
   r.Height=r.DepthOrArraySize=r.MipLevels=r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
   if(FAILED(d->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&buffer))))return;
  }
  used=0;remaining=frames;
 }
 void begin(UINT vertices,UINT lights,UINT bits,long long qpc=0){
  if(!remaining)return;
  auto& s=slot[current];s.pending=true;s.row={GetTickCount64(),{},qpc,vertices,lights,bits};--remaining;
 }
 void stamp(ID3D12GraphicsCommandList* l,UINT n){
  if(!slot[current].pending)return;
  l->EndQuery(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,current*4+n);
  if(n==3)l->ResolveQueryData(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,current*4,4,buffer.Get(),current*32);
 }
 void collect(UINT i){
  auto& s=slot[i];if(!s.pending)return;
  s.pending=false;
  D3D12_RANGE read{i*32,i*32+32},none{};
  void* data=nullptr;
  if(SUCCEEDED(buffer->Map(0,&read,&data))){
   memcpy(s.row.t,static_cast<BYTE*>(data)+read.Begin,32);
   buffer->Unmap(0,&none);rows[used++]=s.row;
  }
  if(remaining||pending())return;
  wchar_t file[1024]{};
  DWORD len=GetModuleFileNameW(nullptr,file,1024);if(!len||len>=1024)return;
  auto p=wcsrchr(file,L'\\');if(!p||p-file>990)return;
  wcscpy_s(p+1,1024-(p+1-file),L"EDPT-adaptive059.tsv");
  FILE* f=nullptr;if(_wfopen_s(&f,file,L"ab"))return;
  fprintf(f,"qpc\ttick_ms\tvertices\tlights\tflags\tcopy_ms\tas_ms\ttrace_ms\tstart_ticks\thz\tchecks\tretired_rows\tcurrent_rows\twitness\tbins\trebuilt\tblocks\n");
  for(UINT j=0;j<used;j++){
   auto& r=rows[j];auto t=r.t;double k=1000./hz;
   if(t[0]<=t[1]&&t[1]<=t[2]&&t[2]<=t[3])
    fprintf(f,"%lld\t%llu\t%u\t%u\t%u\t%.6f\t%.6f\t%.6f\t%llu\t%llu\t%u\t%d\t%d\t%u\t%08x\t%u\t%u\n",r.qpc,r.at,r.vertices,r.lights,r.bits,(t[1]-t[0])*k,(t[2]-t[1])*k,(t[3]-t[2])*k,t[0],hz,r.checks,r.retired,r.current,r.witness,r.bins,r.rebuilt,r.blocks);
  }
  fclose(f);
 }
};
}
