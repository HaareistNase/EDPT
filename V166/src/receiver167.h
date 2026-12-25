#pragma once
#include <wrl/client.h>
#include "return167.h"
struct Receiver167 {
 Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
 Microsoft::WRL::ComPtr<ID3D11Fence> fence;
 DWORD pid=0,handle=0;
 UINT64 lastSignal172=0;
 bool pending172() const {
  return fence && lastSignal172 && fence->GetCompletedValue()<lastSignal172;
 }
 bool copy(ID3D11Device* dev,ID3D11DeviceContext4* dc,ID3D11Texture2D* local,Return167& frame,UINT64 token){
  if(!dc||!local||frame.version!=167||!frame.pid||!frame.texture||!frame.fence||
     frame.token!=token||!(frame.ready&1)||frame.ready<=frame.consumed)return false;
  if(pid!=frame.pid||handle!=frame.texture||!texture||!fence){
   Microsoft::WRL::ComPtr<ID3D11Device5> d;
   if(FAILED(dev->QueryInterface(IID_PPV_ARGS(&d))))return false;
   HANDLE proc=OpenProcess(PROCESS_DUP_HANDLE,FALSE,frame.pid);
   if(!proc)return false;
   HANDLE t=nullptr,f=nullptr;
   bool ok=DuplicateHandle(proc,ULongToHandle(frame.texture),GetCurrentProcess(),&t,0,FALSE,DUPLICATE_SAME_ACCESS)
        && DuplicateHandle(proc,ULongToHandle(frame.fence),GetCurrentProcess(),&f,0,FALSE,DUPLICATE_SAME_ACCESS);
   CloseHandle(proc);
   Microsoft::WRL::ComPtr<ID3D11Texture2D> next;
   Microsoft::WRL::ComPtr<ID3D11Fence> sync;
   ok=ok&&SUCCEEDED(d->OpenSharedResource1(t,IID_PPV_ARGS(&next)))&&SUCCEEDED(d->OpenSharedFence(f,IID_PPV_ARGS(&sync)));
   if(t)CloseHandle(t);
   if(f)CloseHandle(f);
   if(!ok)return false;
   D3D11_TEXTURE2D_DESC desc{};next->GetDesc(&desc);
   if(desc.Width!=3840||desc.Height!=2160||desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM||
      desc.MipLevels!=1||desc.ArraySize!=1||desc.SampleDesc.Count!=1)return false;
   texture=next;fence=sync;pid=frame.pid;handle=frame.texture;
  }
  if(FAILED(dc->Wait(fence.Get(),frame.ready)))return false;
  dc->CopyResource(local,texture.Get());
  if(FAILED(dc->Signal(fence.Get(),frame.ready+1)))return false;
  dc->Flush();
  lastSignal172=frame.ready+1;
  frame.consumed=lastSignal172;
  return true;
 }
};
