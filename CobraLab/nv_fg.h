#pragma once
#include <dxgi.h>
#include "fg_log.h"
namespace feed {
// Synchronous scope only. Never recurse through the DXGI observer.
struct NvPresentSlot {
 IDXGISwapChain* chain=nullptr;
 void* ctx=nullptr;
 HRESULT (*invoke)(void*)=nullptr;
};
inline thread_local NvPresentSlot nvPresentSlot{};
}
#ifndef EDPT_FG_BRIDGE_ONLY
#include "gpu_feed.h"
#include <chrono>
#include <cmath>
#include "feed_generated/fgencode.h"
#include "feed_generated/fgrestore.h"
#if !defined(PRESENTER_TEST) || defined(EDPT_TEST_NGXF)
#include "nvsdk_ngx_helpers_dlssg_d3d.h"
#endif
namespace feed {
struct NvFG {
 bool overlayReady=false;
 ComPtr<ID3D11Texture2D> overlays;
 void snapshot(ID3D11DeviceContext4* c,ID3D11Texture2D* source){
  if(submitted&&overlays&&source){c->CopyResource(overlays.Get(),source);overlayReady=true;}
 }
 bool active=false,submitted=false,warm=false,cut=true;
 void pause(){active=submitted=false;cut=true;status="FG paused";}
 const char* status="FG off";
#if defined(PRESENTER_TEST) && !defined(EDPT_TEST_NGXF)
 void submit(IDXGISwapChain*,ID3D11DeviceContext4*,ID3D12CommandQueue*,ID3D12Resource*,ID3D12Resource*,bool,float,ID3D12Resource*) noexcept {}
 void dispatch(ID3D12CommandQueue*) noexcept {}
 void present(IDXGISwapChain*,ID3D11DeviceContext4*) noexcept {}
#else
 using Clock=std::chrono::steady_clock;
 Clock::time_point last{};
 Timeline sync;
 Shared color,generated;
 ComPtr<ID3D11Texture2D> original,composite;
 ComPtr<ID3D11ShaderResourceView> overlayView,midView,realView,reference;
 ComPtr<ID3D11UnorderedAccessView> outView;
 ComPtr<ID3D11ComputeShader> restoreCS;
 ComPtr<ID3DDeviceContextState> privateState;
 void restore(ID3D11DeviceContext4* c){
  ComPtr<ID3DDeviceContextState> saved;
  c->SwapDeviceContextState(privateState.Get(),&saved);
  ID3D11ShaderResourceView* views[]={overlayView.Get(),midView.Get(),realView.Get(),reference.Get()};
  c->CSSetShaderResources(0,4,views);
  auto dst=outView.Get();
  c->CSSetUnorderedAccessViews(0,1,&dst,nullptr);
  c->CSSetShader(restoreCS.Get(),nullptr,0);
  c->Dispatch((frameWidth+7)/8,(frameHeight+7)/8,1);
  c->ClearState();c->SwapDeviceContextState(saved.Get(),nullptr);
 }
 // Immutable command list. Only resubmit once the previous FG fence retired.
 ComPtr<ID3D12CommandAllocator> encodeAlloc;
 ComPtr<ID3D12GraphicsCommandList> encodeList;
 ComPtr<ID3D12DescriptorHeap> encodeHeap;
 ComPtr<ID3D12RootSignature> encodeRoot;
 ComPtr<ID3D12PipelineState> encodePSO;
 ComPtr<ID3D12Resource> hdrInput;
 ID3D12CommandQueue* encodedOn=nullptr;
 void prepareEncode(ID3D12Device* device,ID3D12Resource* target){
  hdrInput=target;
  D3D12_DESCRIPTOR_HEAP_DESC heap{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,2,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,0};
  GPU(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&encodeHeap)));
  auto cpu=encodeHeap->GetCPUDescriptorHandleForHeapStart();
  device->CreateShaderResourceView(target,nullptr,cpu);
  cpu.ptr+=device->GetDescriptorHandleIncrementSize(heap.Type);
  device->CreateUnorderedAccessView(color.resource.Get(),nullptr,nullptr,cpu);
  D3D12_DESCRIPTOR_RANGE ranges[]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,0,0,0},
                                  {D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,0,0,1}};
  D3D12_ROOT_PARAMETER param{};
  param.ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  param.DescriptorTable={2,ranges};
  D3D12_ROOT_SIGNATURE_DESC root{1,&param,0,nullptr,D3D12_ROOT_SIGNATURE_FLAG_NONE};
  ComPtr<ID3DBlob> blob,error;
  GPU(D3D12SerializeRootSignature(&root,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error));
  GPU(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&encodeRoot)));
  D3D12_COMPUTE_PIPELINE_STATE_DESC pso{encodeRoot.Get(),{fgEncode,sizeof(fgEncode)}};
  GPU(device->CreateComputePipelineState(&pso,IID_PPV_ARGS(&encodePSO)));
  GPU(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&encodeAlloc)));
  GPU(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,encodeAlloc.Get(),encodePSO.Get(),IID_PPV_ARGS(&encodeList)));
  D3D12_RESOURCE_BARRIER barriers[2]{};
  barriers[0].Transition={target,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
  barriers[1].Transition={color.resource.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS};
  encodeList->ResourceBarrier(2,barriers);
  auto* descriptors=encodeHeap.Get();
  encodeList->SetDescriptorHeaps(1,&descriptors);
  encodeList->SetComputeRootSignature(encodeRoot.Get());
  encodeList->SetComputeRootDescriptorTable(0,encodeHeap->GetGPUDescriptorHandleForHeapStart());
  encodeList->Dispatch((frameWidth+7)/8,(frameHeight+7)/8,1);
  for(auto& barrier:barriers)std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
  encodeList->ResourceBarrier(2,barriers);
  GPU(encodeList->Close());
 }
 ComPtr<ID3D12CommandAllocator> alloc;
 ComPtr<ID3D12GraphicsCommandList> list;
 ComPtr<ID3D12Resource> disable,readback;
 NVSDK_NGX_Parameter* params=nullptr;
 NVSDK_NGX_Handle* handle=nullptr;
 ComPtr<ID3D12QueryHeap> timer;
 UINT64 hz=0,done=0;
 long long issued=0;
 bool failed=false;
 UINT w=0,h=0;
 NvFG()=default;
 NvFG(const NvFG&)=delete;
 NvFG& operator=(const NvFG&)=delete;
 ~NvFG(){
  // Only teardown may block. Do not release resources still owned by NGX.
  if(done&&sync.second->GetCompletedValue()<done)sync.second->SetEventOnCompletion(done,nullptr);
  if(handle)NVSDK_NGX_D3D12_ReleaseFeature(handle);
  if(params)NVSDK_NGX_D3D12_DestroyParameters(params);
 }
 void fail(const char* reason){status=reason;failed=true;OutputDebugStringA(reason);}
 void init(IDXGISwapChain* sc,ID3D12CommandQueue* queue,UINT width,UINT height,ID3D12Resource* target){
  int supported=0;
  if(NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_GetCapabilityParameters(&params))||!params||
    NVSDK_NGX_FAILED(params->Get(NVSDK_NGX_Parameter_FrameGeneration_Available,&supported))||!supported)
   return fail("FG unavailable");
  ComPtr<ID3D11Device5> a;ComPtr<ID3D12Device> b;
  GPU(sc->GetDevice(IID_PPV_ARGS(&a)));GPU(queue->GetDevice(IID_PPV_ARGS(&b)));
  sync.init(a.Get(),b.Get());
  const UINT flags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET|D3D11_BIND_UNORDERED_ACCESS;
  for(Shared* s:{&color,&generated})s->init(a.Get(),b.Get(),frameWidth,frameHeight,DXGI_FORMAT_R8G8B8A8_UNORM,flags);
  auto level=a->GetFeatureLevel();
  GPU(a->CreateDeviceContextState(0,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&privateState));
  D3D11_TEXTURE2D_DESC t{frameWidth,frameHeight,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
  GPU(a->CreateTexture2D(&t,nullptr,&original));
  t.BindFlags=D3D11_BIND_UNORDERED_ACCESS;GPU(a->CreateTexture2D(&t,nullptr,&composite));
  t.BindFlags=D3D11_BIND_SHADER_RESOURCE;t.Format=DXGI_FORMAT_R11G11B10_FLOAT;
  GPU(a->CreateTexture2D(&t,nullptr,&overlays));
  GPU(a->CreateShaderResourceView(overlays.Get(),nullptr,&overlayView));
  GPU(a->CreateShaderResourceView(generated.texture.Get(),nullptr,&midView));
  GPU(a->CreateShaderResourceView(original.Get(),nullptr,&realView));
  GPU(a->CreateShaderResourceView(color.texture.Get(),nullptr,&reference));
  GPU(a->CreateUnorderedAccessView(composite.Get(),nullptr,&outView));
  prepareEncode(b.Get(),target);
  GPU(a->CreateComputeShader(fgRestore,sizeof(fgRestore),nullptr,&restoreCS));
  D3D12_RESOURCE_DESC desc{};
  desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;desc.Width=4;
  desc.Height=desc.DepthOrArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
  desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
  GPU(b->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&disable)));
  GPU(queue->GetTimestampFrequency(&hz));
  D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,2,0};
  GPU(b->CreateQueryHeap(&q,IID_PPV_ARGS(&timer)));
  desc.Width=24;
  heap.Type=D3D12_HEAP_TYPE_READBACK;desc.Flags=D3D12_RESOURCE_FLAG_NONE;
  GPU(b->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&readback)));
  GPU(b->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&alloc)));
  GPU(b->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,alloc.Get(),nullptr,IID_PPV_ARGS(&list)));
  NVSDK_NGX_DLSSG_Create_Params opt{frameWidth,frameHeight,DXGI_FORMAT_R8G8B8A8_UNORM,width,height,false};
  if(NVSDK_NGX_FAILED(NGX_D3D12_CREATE_DLSSG(list.Get(),1,1,&handle,params,&opt))||!handle)
   return fail("FG creation failed");
  w=width;h=height;
 }
 void submit(IDXGISwapChain* sc,ID3D11DeviceContext4* c,ID3D12CommandQueue* queue,
   ID3D12Resource* depth,ID3D12Resource* motion,bool reset,float focal,ID3D12Resource* target) noexcept {
  overlayReady=false;
  active=submitted=false;
  if(encodedOn)return fail("FG dispatch missing");
  if(done){
   const auto completed=sync.second->GetCompletedValue();
   if(completed==UINT64_MAX)return fail("FG device lost");
   if(completed<done){cut=true;status="FG busy - original";return;}
  }
  if(failed)return;
  auto prev=last;last={};
  if(!depth||!motion||!c||!queue){status="FG off / no guides";return;}

  DXGI_SWAP_CHAIN_DESC chain{};
  if(!sc||FAILED(sc->GetDesc(&chain))||
     !chain.Windowed||chain.BufferCount<2||chain.SampleDesc.Count!=1||
     (chain.SwapEffect!=DXGI_SWAP_EFFECT_FLIP_DISCARD&&chain.SwapEffect!=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL)||
     chain.BufferDesc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM||chain.BufferDesc.Width!=frameWidth||
     chain.BufferDesc.Height!=frameHeight||GetForegroundWindow()!=chain.OutputWindow){
   status="FG needs windowed flip / VSync off";return;
  }
  auto z=depth->GetDesc(),v=motion->GetDesc();
  if(!z.Width||!z.Height||z.Width!=v.Width||z.Height!=v.Height||
    z.Width>frameWidth||z.Height>frameHeight||queue->GetDesc().Type!=D3D12_COMMAND_LIST_TYPE_DIRECT){
   status="FG invalid guides";return;
  }
  const auto now=Clock::now();
  double ms=std::chrono::duration<double,std::milli>(now-prev).count();
  reset=reset||cut||prev==Clock::time_point{}||ms>100||ms<1;
  try {
   if(!target){pause();return;}
   auto desc=target->GetDesc();
   if(desc.Width!=frameWidth||desc.Height!=frameHeight||desc.SampleDesc.Count!=1||
      desc.Format!=DXGI_FORMAT_R11G11B10_FLOAT||desc.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D||
      desc.DepthOrArraySize!=1||desc.MipLevels!=1||(desc.Flags&D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE))
    return fail("FG invalid HDR");
   if(!handle){init(sc,queue,UINT(z.Width),z.Height,target);if(failed)return;reset=true;}
   else{
    if(w!=z.Width||h!=z.Height||hdrInput.Get()!=target)return fail("FG resources changed");
    GPU(alloc->Reset());GPU(list->Reset(alloc.Get(),nullptr));
   }
   issued=FGLog::now();
   list->EndQuery(timer.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
   auto barrier=[&](ID3D12Resource* r,D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to){
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition={r,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,from,to};list->ResourceBarrier(1,&b);
   };
   constexpr auto common=D3D12_RESOURCE_STATE_COMMON,uav=D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
     srv=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,src=D3D12_RESOURCE_STATE_COPY_SOURCE;
   barrier(color.resource.Get(),common,srv);barrier(generated.resource.Get(),common,uav);
   barrier(depth,uav,srv);barrier(motion,uav,srv);
   // Camera-relative projection. All image displacement is provided by flow.
   NVSDK_NGX_DLSSG_Opt_Eval_Params opt{};
   opt.depthInverted=opt.cameraMotionIncluded=true;opt.reset=reset;
   opt.mvecScale[0]=1.f/w;opt.mvecScale[1]=1.f/h;
   opt.cameraFOV=2.f*std::atan(frameHeight/(2.f*focal));
   opt.cameraAspectRatio=float(frameWidth)/frameHeight;
   opt.cameraNear=.025f;opt.cameraFar=1.e7f;
   opt.cameraUp[1]=opt.cameraRight[0]=opt.cameraFwd[2]=1.f;
   auto& m=opt.cameraViewToClip;auto& inv=opt.clipToCameraView;
   m[0][0]=2*focal/frameWidth;m[1][1]=2*focal/frameHeight;m[2][3]=1;m[3][2]=.025f;
   inv[0][0]=1/m[0][0];inv[1][1]=1/m[1][1];inv[2][3]=40;inv[3][2]=1;
   for(int i=0;i<4;i++)opt.clipToLensClip[i][i]=opt.clipToPrevClip[i][i]=opt.prevClipToClip[i][i]=1;
   opt.motionVectorsInvalidValue=-65504.f;
   opt.mvecsSubrectSize=opt.depthSubrectSize={w,h};
   opt.backbufferSubrectSize=opt.outputInterpSubrectSize={frameWidth,frameHeight};
   NVSDK_NGX_D3D12_DLSSG_Eval_Params e{};
   e.pBackbuffer=color.resource.Get();e.pDepth=depth;e.pMVecs=motion;
   e.pOutputInterpFrame=generated.resource.Get();e.pOutputDisableInterpolation=disable.Get();
   auto result=NGX_D3D12_EVALUATE_DLSSG(list.Get(),handle,params,&e,&opt);
#ifdef EDPT_TEST_NGXF
   printf("NGX FG result %08x\n",unsigned(result));
#endif
   if(NVSDK_NGX_FAILED(result))
    return fail("FG evaluation failed");
   barrier(depth,srv,uav);barrier(motion,srv,uav);barrier(color.resource.Get(),srv,common);
   barrier(generated.resource.Get(),uav,common);barrier(disable.Get(),uav,src);
   list->CopyBufferRegion(readback.Get(),0,disable.Get(),0,4);barrier(disable.Get(),src,uav);
   list->EndQuery(timer.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);
   list->ResolveQueryData(timer.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,readback.Get(),8);
   GPU(list->Close());
   // Save only the encoded HDR. The caller releases HDR to DX11 between
   // these lists so game post-processing overlaps interpolation.
   ID3D12CommandList* encode=encodeList.Get();queue->ExecuteCommandLists(1,&encode);
   GPU(queue->Signal(sync.second.Get(),done+1));++done;
   encodedOn=queue;
   warm=reset;last=now;
  }catch(...){fail("FG submission failed");}
 }
 void dispatch(ID3D12CommandQueue* queue) noexcept {
  if(!encodedOn)return;
  auto* owner=encodedOn;encodedOn=nullptr;
  if(failed||owner!=queue)return fail("FG dispatch queue changed");
  ID3D12CommandList* commands=list.Get();queue->ExecuteCommandLists(1,&commands);
  if(FAILED(queue->Signal(sync.second.Get(),done+1)))return fail("FG signal failed");
  ++done;
  submitted=true;cut=false;
 }
 void present(IDXGISwapChain* sc,ID3D11DeviceContext4* c) noexcept {
  auto& a=fgLog.sample;
  if(!submitted||!overlayReady){submitted=false;a.skip=-2;return;}
  submitted=false;
  auto slot=nvPresentSlot;
  if(slot.chain!=sc||!slot.invoke){pause();status="FG needs VSync off";return;}
  try{
   a.budget=FGLog::elapsed(issued);
   const auto completed=sync.second->GetCompletedValue();
   if(completed==UINT64_MAX)return fail("FG device lost");
   if(completed<done){a.skip=2;status="FG late - original";return;}
   // No CPU wait and no previous-frame replay. Read only the current hint.
   void* ptr=nullptr;D3D12_RANGE read{0,24},written{0,0};
   GPU(readback->Map(0,&read,&ptr));
   bool skip=*static_cast<unsigned char*>(ptr)!=0;
   a.hz=hz;
   memcpy(&a.gpuBegin,static_cast<BYTE*>(ptr)+8,8);
   memcpy(&a.gpuEnd,static_cast<BYTE*>(ptr)+16,8);
   readback->Unmap(0,&written);
   a.skip=warm?3:int(skip);
   if(warm||skip){status=warm?"FG reset":"FG skipped by NGX";return;}
   ComPtr<ID3D11Texture2D> back;
   GPU(sc->GetBuffer(0,IID_PPV_ARGS(&back)));
   // Preserve changes after the last post draw, including status indicators.
   c->CopyResource(original.Get(),back.Get());
   restore(c);
   c->CopyResource(back.Get(),composite.Get());
   a.mid=FGLog::now();
   HRESULT hr=slot.invoke(slot.ctx);
   a.midMs=FGLog::elapsed(a.mid);a.generated=hr==S_OK;
   c->CopyResource(back.Get(),original.Get());
   if(hr==DXGI_ERROR_WAS_STILL_DRAWING){a.skip=4;status="FG queue busy";return;}
   if(hr!=S_OK)return fail("FG intermediate Present refused");
   if(a.start)sc->GetLastPresentCount(&a.midId);
   active=true;status="FG early current";
  }catch(...){fail("FG output failed");}
 }
#endif
};
}
#endif
