#pragma once
#include "src/return167.h"
#include <windows.h>
#include <wrl/client.h>
#include <cstdint>
#include <cstdio>
struct BridgeInfo73 { DWORD pid; LUID luid; uint64_t texture,fence; UINT width,height; };
class Bridge73 {
 Microsoft::WRL::ComPtr<ID3D12Resource> tex;
 Microsoft::WRL::ComPtr<ID3D12Fence> fence;
 HANDLE mapping=nullptr,th=nullptr,fh=nullptr;
 BridgeInfo73* info=nullptr;
 UINT w=0,h=0; UINT64 serial=0; bool pending=false,enabled=false;
public:
 ~Bridge73(){if(info)UnmapViewOfFile(info);if(mapping)CloseHandle(mapping);if(th)CloseHandle(th);if(fh)CloseHandle(fh);}
 bool init(ID3D12Device* d,LUID luid,UINT width,UINT height,bool test,Return167* frame=nullptr){
  w=width;h=height;if((w*4)%256)return false;
  D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;hp.CreationNodeMask=hp.VisibleNodeMask=1;
  D3D12_RESOURCE_DESC td{};td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;td.Width=w;td.Height=h;td.DepthOrArraySize=td.MipLevels=1;td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;td.SampleDesc.Count=1;td.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET|D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS;
  if(FAILED(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_SHARED,&td,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&tex)))||FAILED(d->CreateSharedHandle(tex.Get(),nullptr,GENERIC_ALL,nullptr,&th))||FAILED(d->CreateFence(0,D3D12_FENCE_FLAG_SHARED,IID_PPV_ARGS(&fence)))||FAILED(d->CreateSharedHandle(fence.Get(),nullptr,GENERIC_ALL,nullptr,&fh)))return false;
  if(frame){
   *frame={GetCurrentProcessId(),HandleToULong(th),HandleToULong(fh),167};
   return enabled=true;
  }
  mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(BridgeInfo73),(test?L"Local\\DOT.V96.Test":L"Local\\EDPT.DXR.Bridge.V73"));
  if(!mapping||GetLastError()==ERROR_ALREADY_EXISTS)return false;
  info=static_cast<BridgeInfo73*>(MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,sizeof(BridgeInfo73)));if(!info)return false;
  info->luid=luid;info->texture=reinterpret_cast<uint64_t>(th);info->fence=reinterpret_cast<uint64_t>(fh);info->width=w;info->height=h;
  InterlockedExchange(reinterpret_cast<volatile LONG*>(&info->pid),GetCurrentProcessId());return enabled=true;
 }
 UINT64 published() const { return serial; }
 UINT64 acknowledged() const { return enabled?fence->GetCompletedValue()/2:0; }
 bool available(Return167& frame,HANDLE event){
  if(!enabled)return false;
  // Dropped responses have no consumer. Only wait for an explicitly enqueued copy.
  if(frame.consumed==2*serial && fence->GetCompletedValue()<frame.consumed){
   if(FAILED(fence->SetEventOnCompletion(frame.consumed,event))||WaitForSingleObject(event,3000)!=WAIT_OBJECT_0)return false;
  }
  return fence->GetCompletedValue()!=UINT64_MAX;
 }
 void record(ID3D12GraphicsCommandList* l,ID3D12Resource* out,UINT offset,bool live=false){
  if(!enabled)return;
  auto completed=fence->GetCompletedValue();
  if(!live&&completed!=2*serial)return; // idle consumer
  D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition={tex.Get(),0,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_DEST};l->ResourceBarrier(1,&b);
  D3D12_TEXTURE_COPY_LOCATION src{};src.pResource=out;src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;src.PlacedFootprint.Offset=offset;src.PlacedFootprint.Footprint={DXGI_FORMAT_R8G8B8A8_UNORM,w,h,1,w*4};
  D3D12_TEXTURE_COPY_LOCATION dst{};dst.pResource=tex.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  l->CopyTextureRegion(&dst,0,0,0,&src,nullptr);b.Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_DEST;b.Transition.StateAfter=D3D12_RESOURCE_STATE_COMMON;l->ResourceBarrier(1,&b);pending=true;
 }
 void publish(ID3D12CommandQueue* q){if(!pending)return;pending=false;if(FAILED(q->Signal(fence.Get(),2*serial+1))){enabled=false;return;}++serial; }
};
