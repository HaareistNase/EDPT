#pragma once
#include "gpu_feed.h"
#include <cstdio>
namespace feed {
struct FrameTimes {
 static constexpr UINT slots=3, capacity=160;
 struct Row { UINT64 at,t[5]; long long qpc; UINT vertices,lights,bits,checks=0,witness=0,bins=0,rebuilt=0,blocks=0,mode=0; int diff=-1; UINT multiple=0,maxSteps=0; int retired=-1,current=-1; };
 struct Slot { UINT64 ready=0; bool pending=false; Row row{}; } slot[slots];
 UINT current=0,remaining=0,used=0;
 UINT64 hz=0;
 ComPtr<ID3D12QueryHeap> heap;
 ComPtr<ID3D12Resource> buffer;
 // Only slot zero uses the pair. retire(0) waits for its fence before reuse.
 ComPtr<ID3D12Resource> pair;
 D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
 UINT64 span=0;
 void snapshot(ID3D12GraphicsCommandList4* l,ID3D12Resource* hdr,UINT index){
  D3D12_TEXTURE_COPY_LOCATION dst{},src{};
  dst.pResource=pair.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  dst.PlacedFootprint=layout;dst.PlacedFootprint.Offset=index*span;
  src.pResource=hdr;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  l->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
 }
 int compare(Row& row){
  D3D12_RANGE read{0,SIZE_T(2*span)},none{};
  void* data=nullptr;
  if(FAILED(pair->Map(0,&read,&data)))return -3;
  auto& shape=layout.Footprint;
  int diff=0;
  for(UINT y=0;y<shape.Height;y++){
   auto a=reinterpret_cast<const UINT*>(static_cast<BYTE*>(data)+SIZE_T(y)*shape.RowPitch);
   auto b=a+span/4;
   if(memcmp(a,b,shape.Width*4))for(UINT x=0;x<shape.Width;x++)if(a[x]!=b[x]){
    ++diff;
    // R11G11B10_FLOAT uses unsigned, monotonically ordered channel encodings.
    auto delta=[](UINT l,UINT r){return l>r?l-r:r-l;};
    UINT steps=std::max(delta(a[x]&2047,b[x]&2047),std::max(delta((a[x]>>11)&2047,(b[x]>>11)&2047),delta(a[x]>>22,b[x]>>22)));
    row.multiple+=steps>1;row.maxSteps=std::max(row.maxSteps,steps);
   }
  }
  pair->Unmap(0,&none);
  return diff;
 }
 Row rows[capacity]{};
 bool pending()const{for(auto& s:slot)if(s.pending)return true;return false;}
 void start(ID3D12CommandQueue* queue,UINT frames=capacity,ID3D12Resource* hdr=nullptr){
  if(remaining||pending()||!frames||frames>capacity)return;
  if(!buffer){
   ComPtr<ID3D12Device> d;
   if(FAILED(queue->GetDevice(IID_PPV_ARGS(&d)))||FAILED(queue->GetTimestampFrequency(&hz))||!hz)return;
   D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,slots*5,0};
   heap.Reset();
   if(FAILED(d->CreateQueryHeap(&q,IID_PPV_ARGS(&heap))))return;
   D3D12_HEAP_PROPERTIES h{D3D12_HEAP_TYPE_READBACK};
   D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=slots*40;
   r.Height=r.DepthOrArraySize=r.MipLevels=r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
   if(FAILED(d->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&buffer))))return;
  }
  if(hdr&&!pair){
   ComPtr<ID3D12Device> d;
   auto desc=hdr->GetDesc();
   if(desc.Format==DXGI_FORMAT_R11G11B10_FLOAT && SUCCEEDED(queue->GetDevice(IID_PPV_ARGS(&d)))){
    d->GetCopyableFootprints(&desc,0,1,0,&layout,nullptr,nullptr,nullptr);
    span=(UINT64(layout.Footprint.RowPitch)*layout.Footprint.Height+511)&~511ull;
    D3D12_HEAP_PROPERTIES h{};h.Type=D3D12_HEAP_TYPE_READBACK;
    auto r=buffer->GetDesc();r.Width=2*span;
    if(FAILED(d->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&pair))))pair.Reset();
   }
  }
  used=0;remaining=frames;
 }
 void begin(UINT vertices,UINT lights,UINT bits,long long qpc=0){
  if(!remaining)return;
  auto& s=slot[current];s.pending=true;s.row={GetTickCount64(),{},qpc,vertices,lights,bits};--remaining;
 }
 void stamp(ID3D12GraphicsCommandList* l,UINT n){
  if(!slot[current].pending)return;
  l->EndQuery(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,current*5+n);
  if(n==4)l->ResolveQueryData(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,current*5,5,buffer.Get(),current*40);
 }
 void collect(UINT i){
  auto& s=slot[i];if(!s.pending)return;
  s.pending=false;
  if(s.row.diff==-2)s.row.diff=compare(s.row);
  D3D12_RANGE read{i*40,i*40+40},none{};
  void* data=nullptr;
  if(SUCCEEDED(buffer->Map(0,&read,&data))){
   memcpy(s.row.t,static_cast<BYTE*>(data)+read.Begin,40);
   buffer->Unmap(0,&none);rows[used++]=s.row;
  }
  if(remaining||pending())return;
  wchar_t file[1024]{};
  DWORD len=GetModuleFileNameW(nullptr,file,1024);if(!len||len>=1024)return;
  auto p=wcsrchr(file,L'\\');if(!p||p-file>990)return;
  wcscpy_s(p+1,1024-(p+1-file),L"EDPT-light060.tsv");
  FILE* f=nullptr;if(_wfopen_s(&f,file,L"ab"))return;
  fprintf(f,"qpc\ttick_ms\tvertices\tlights\tflags\tcopy_ms\tas_ms\ttrace_ms\tstart_ticks\thz\tchecks\tretired_rows\tcurrent_rows\twitness\tbins\trebuilt\tblocks\tmode\tprobe_ms\tdiff_pixels\tmulti_step_pixels\tmax_steps\n");
  for(UINT j=0;j<used;j++){
   auto& r=rows[j];auto t=r.t;double k=1000./hz;
   if(t[0]<=t[1]&&t[1]<=t[2]&&t[2]<=t[3]&&t[3]<=t[4])
    fprintf(f,"%lld\t%llu\t%u\t%u\t%u\t%.6f\t%.6f\t%.6f\t%llu\t%llu\t%u\t%d\t%d\t%u\t%08x\t%u\t%u\t%u\t%.6f\t%d\t%u\t%u\n",r.qpc,r.at,r.vertices,r.lights,r.bits,(t[1]-t[0])*k,(t[2]-t[1])*k,(t[4]-t[3])*k,t[0],hz,r.checks,r.retired,r.current,r.witness,r.bins,r.rebuilt,r.blocks,r.mode,(t[3]-t[2])*k,r.diff,r.multiple,r.maxSteps);
  }
  fclose(f);
 }
};
}
