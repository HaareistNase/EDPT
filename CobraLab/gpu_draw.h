#pragma once
#include "triangle_material.h"
#include <fstream>
#include "gpu_times.h"
#if defined(COBRA_FEED_STARTUP) || defined(COBRA_FEED_EMBED)
#include "feed_generated/station.h"
#include "feed_generated/foot.h"
#include "feed_generated/trace1.h"
#include "feed_generated/trace2.h"
#include "feed_generated/trace3.h"
#include "feed_generated/trace4.h"
#include "feed_generated/trace5.h"
#include "feed_generated/trace6.h"
#include "feed_generated/trace7.h"
#endif
namespace feed {

 struct FrameSlots {
  static constexpr UINT slots=3;
  struct Slot {UINT64 ready=0;} slot[slots];
  UINT current=0;
 };
struct Renderer {
 FrameTimes frames;
 static constexpr UINT rowsPerBlock=32,block=rowsPerBlock*4096*3;
 UINT rebuilt=0;
 UINT64 stride=0,workStride=0;
 bool dirty[EDPT_MAX_ROWS/rowsPerBlock+1]{};

 ComPtr<ID3D12Device5> device;
 ComPtr<ID3D12Resource> positions,blas,tlas,scratch,instance,hdr;
 ComPtr<ID3D12RootSignature> root;
 ComPtr<ID3D12PipelineState> pipeline,footPipeline,probe[7];
 ID3D12PipelineState* pipelineFor(UINT layers) const noexcept {
  // Runtime::trace assigns bit 8 from the current on-foot state.
  return (layers & 256u) && footPipeline ? footPipeline.Get() : pipeline.Get();
 }
 ComPtr<ID3D12DescriptorHeap> heap;
 D3D12_RAYTRACING_GEOMETRY_DESC geo{};
 D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC bottom{},top{};
 D3D12_PLACED_SUBRESOURCE_FOOTPRINT positionFootprint{};
 UINT maxVertices=0,dispatchWidth=0,dispatchHeight=0;
 ComPtr<ID3D12Resource> buffer(UINT64 size,D3D12_RESOURCE_STATES state,bool writable=false,bool cpu=false){
  D3D12_HEAP_PROPERTIES h{};h.Type=cpu?D3D12_HEAP_TYPE_UPLOAD:D3D12_HEAP_TYPE_DEFAULT;
  D3D12_RESOURCE_DESC b{};b.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;b.Width=size;b.Height=b.DepthOrArraySize=b.MipLevels=b.SampleDesc.Count=1;
  b.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;if(writable)b.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  ComPtr<ID3D12Resource> result;
  GPU(device->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&b,state,nullptr,IID_PPV_ARGS(&result)));
  return result;
 }
 void init(ID3D12Device5* d,Stream& stream,Shared& albedo,Shared& hud,Shared& preFlare,Shared& glare,Shared& sky,Shared& cones,Shared& planet,Shared& headBefore,Shared& headAfter,Shared& ridge,Lighting& lights,bool lit,TriangleMaterials& tri){
  dispatchWidth=(frameWidth+7)/8;dispatchHeight=(frameHeight+7)/8;
  device=d;maxVertices=stream.capacity/3*3;
  const auto geometryDesc=stream.geometry.resource->GetDesc();
  d->GetCopyableFootprints(&geometryDesc,0,1,0,&positionFootprint,nullptr,nullptr,nullptr);
  positions=buffer(UINT64(stream.capacity)*16,D3D12_RESOURCE_STATE_COPY_DEST);
  geo.Type=D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;geo.Flags=D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
  geo.Triangles.VertexFormat=DXGI_FORMAT_R32G32B32_FLOAT;geo.Triangles.VertexCount=maxVertices;
  geo.Triangles.VertexBuffer={positions->GetGPUVirtualAddress(),16};
  bottom.Inputs.Type=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;bottom.Inputs.NumDescs=1;
  bottom.Inputs.pGeometryDescs=&geo;bottom.Inputs.Flags=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
  top.Inputs.Type=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;top.Inputs.NumDescs=1;
  D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO a{},b{};

  const UINT n=(maxVertices+block-1)/block;
  geo.Triangles.VertexCount=block;
  D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO part{};
  d->GetRaytracingAccelerationStructurePrebuildInfo(&bottom.Inputs,&part);
  geo.Triangles.VertexCount=maxVertices;
  if(!part.ResultDataMaxSizeInBytes||maxVertices/3>=1u<<24)throw std::runtime_error("BLAS bounds");
  stride=(part.ResultDataMaxSizeInBytes+255)&~255ull;
  workStride=(part.ScratchDataSizeInBytes+255)&~255ull;
  a.ResultDataMaxSizeInBytes=n*stride;
  a.ScratchDataSizeInBytes=n*workStride;
  top.Inputs.NumDescs=n;
  d->GetRaytracingAccelerationStructurePrebuildInfo(&top.Inputs,&b);
  blas=buffer(a.ResultDataMaxSizeInBytes,D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,true);
  tlas=buffer(b.ResultDataMaxSizeInBytes,D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,true);
  // Allocate non-overlapping scratch space for BLAS and TLAS in the same heap.
  const UINT64 bottomBytes=(a.ScratchDataSizeInBytes+255ull)&~255ull;
  scratch=buffer(bottomBytes+b.ScratchDataSizeInBytes,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,true);
  instance=buffer(64ull*n,D3D12_RESOURCE_STATE_GENERIC_READ,false,true);
  D3D12_RAYTRACING_INSTANCE_DESC inst{};inst.InstanceMask=255;
  for(int j=0;j<3;j++)inst.Transform[j][j]=1;
  inst.AccelerationStructure=blas->GetGPUVirtualAddress();
  void* ptr;GPU(instance->Map(0,nullptr,&ptr));for(UINT j=0;j<n;++j){
   inst.InstanceID=j*(block/3);
   inst.AccelerationStructure=blas->GetGPUVirtualAddress()+stride*j;
   memcpy((BYTE*)ptr+64*j,&inst,64);
  }instance->Unmap(0,nullptr);
  top.Inputs.InstanceDescs=instance->GetGPUVirtualAddress();
  top.DestAccelerationStructureData=tlas->GetGPUVirtualAddress();
  bottom.DestAccelerationStructureData=blas->GetGPUVirtualAddress();
  bottom.ScratchAccelerationStructureData=scratch->GetGPUVirtualAddress();
  top.ScratchAccelerationStructureData=bottom.ScratchAccelerationStructureData+bottomBytes;
  D3D12_HEAP_PROPERTIES h{};h.Type=D3D12_HEAP_TYPE_DEFAULT;
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,19,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
  GPU(d->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));
  // stationShader (LIT) does not reference t12. Preserve its descriptor slot.
  auto cpu=heap->GetCPUDescriptorHandleForHeapStart();
  for(auto p:{albedo.resource.Get(),lit?tri.uv.resource.Get():hud.resource.Get(),lights.maps[0].resource.Get(),lights.maps[1].resource.Get(),lights.maps[2].resource.Get(),lights.maps[3].resource.Get(),lit?tri.atlas.resource.Get():hud.resource.Get(),lit?sky.resource.Get():hud.resource.Get(),lit?tri.index.resource.Get():hud.resource.Get(),lit?tri.layerAtlas.resource.Get():hud.resource.Get(),lit?tri.detailBC4.resource.Get():hud.resource.Get()}){
   d->CreateShaderResourceView(p,nullptr,cpu);cpu.ptr+=d->GetDescriptorHandleIncrementSize(hd.Type);
  }
  if(lit){
   if(!hdr)throw std::logic_error("shared HDR unavailable");
   auto step=d->GetDescriptorHandleIncrementSize(hd.Type);
   d->CreateUnorderedAccessView(hdr.Get(),nullptr,nullptr,cpu);cpu.ptr+=step;
   d->CreateShaderResourceView(preFlare.resource.Get(),nullptr,cpu);cpu.ptr+=step;
   d->CreateShaderResourceView(glare.resource.Get(),nullptr,cpu);cpu.ptr+=step;
   d->CreateShaderResourceView(cones.resource.Get(),nullptr,cpu);cpu.ptr+=step;
   d->CreateShaderResourceView(planet.resource.Get(),nullptr,cpu);cpu.ptr+=step;
   d->CreateShaderResourceView(headBefore.resource.Get(),nullptr,cpu);cpu.ptr+=step;
   d->CreateShaderResourceView(headAfter.resource.Get(),nullptr,cpu);cpu.ptr+=step;
   d->CreateShaderResourceView(ridge.resource.Get(),nullptr,cpu);cpu.ptr+=step;
  }else throw std::logic_error("full scene required");
  D3D12_DESCRIPTOR_RANGE ranges[]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,10,1,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,12,0,10},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,0,0,11},{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,7,15,0,12}};
  D3D12_ROOT_PARAMETER params[4]{};
  params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
  params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;params[1].DescriptorTable={4,ranges};
  params[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
  params[2].Descriptor.ShaderRegister=11;
  D3D12_STATIC_SAMPLER_DESC samp{};
  samp.Filter=D3D12_FILTER_ANISOTROPIC;samp.MaxAnisotropy=16;
  samp.AddressU=samp.AddressV=samp.AddressW=D3D12_TEXTURE_ADDRESS_MODE_WRAP;
  samp.MaxLOD=12;samp.ComparisonFunc=D3D12_COMPARISON_FUNC_NEVER;
  D3D12_STATIC_SAMPLER_DESC samplers[]={samp,samp};
  auto& clamp=samplers[1];clamp.ShaderRegister=1;
  clamp.Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;
  clamp.AddressU=clamp.AddressV=clamp.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  params[3].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;params[3].Constants={0,0,1};
  D3D12_ROOT_SIGNATURE_DESC rd{4,params,2,samplers};ComPtr<ID3DBlob> blob;
  GPU(D3D12SerializeRootSignature(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&blob,nullptr));
  GPU(d->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)));
#if defined(COBRA_FEED_STARTUP) || defined(COBRA_FEED_EMBED)
  D3D12_COMPUTE_PIPELINE_STATE_DESC pd{root.Get(),{stationShader,sizeof(stationShader)}};
#else
  std::ifstream file(lit?"gpu_lit.bin":"gpu_draw.bin",std::ios::binary);
  std::vector<char> code((std::istreambuf_iterator<char>(file)),{});
  D3D12_COMPUTE_PIPELINE_STATE_DESC pd{root.Get(),{code.data(),code.size()}};
#endif
  GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&pipeline)));
#if defined(COBRA_FEED_STARTUP) || defined(COBRA_FEED_EMBED)
  D3D12_FEATURE_DATA_D3D12_OPTIONS1 caps{};
  if(SUCCEEDED(d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS1,&caps,sizeof(caps))) && caps.WaveOps){
   pd.CS={footShader,sizeof(footShader)};
   if(FAILED(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&footPipeline))))footPipeline.Reset();
   pd.CS={trace1Shader,sizeof(trace1Shader)}; if(FAILED(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&probe[0]))))probe[0].Reset();
   pd.CS={trace2Shader,sizeof(trace2Shader)}; if(FAILED(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&probe[1]))))probe[1].Reset();
   pd.CS={trace3Shader,sizeof(trace3Shader)}; if(FAILED(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&probe[2]))))probe[2].Reset();
   pd.CS={trace4Shader,sizeof(trace4Shader)}; if(FAILED(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&probe[3]))))probe[3].Reset();
   pd.CS={trace5Shader,sizeof(trace5Shader)}; if(FAILED(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&probe[4]))))probe[4].Reset();
   pd.CS={trace6Shader,sizeof(trace6Shader)}; if(FAILED(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&probe[5]))))probe[5].Reset();
   pd.CS={trace7Shader,sizeof(trace7Shader)}; if(FAILED(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&probe[6]))))probe[6].Reset();
  }
#endif
 }
 void record(ID3D12GraphicsCommandList4* l,const Stream& s,UINT layers,bool reuse=false,bool partial=false){
  if(!s.count||s.count%3||s.count>maxVertices)throw std::invalid_argument("invalid geometry");
  auto transition=[&](ID3D12Resource* res,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){
   D3D12_RESOURCE_BARRIER x{};x.Transition={res,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,a,b};l->ResourceBarrier(1,&x);
  };
  D3D12_TEXTURE_COPY_LOCATION dst{},src{};dst.pResource=positions.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  src.pResource=s.geometry.resource.Get();dst.PlacedFootprint=positionFootprint;
  D3D12_BOX box{0,0,0,Stream::width,(s.count+Stream::width-1)/Stream::width,1};
  frames.stamp(l,0);
  if(!reuse)l->CopyTextureRegion(&dst,0,0,0,&src,&box);
  transition(positions.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  geo.Triangles.VertexCount=s.count;
  D3D12_RESOURCE_BARRIER fence{};fence.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
  l->ResourceBarrier(1,&fence);
  frames.stamp(l,1);
  const UINT chunk=block;
  top.Inputs.NumDescs=(s.count+chunk-1)/chunk;
  rebuilt=0;
  if(!reuse)for(UINT j=0;j<top.Inputs.NumDescs;++j){
   if(partial&&!dirty[j])continue;
   auto g=geo;
   g.Triangles.VertexCount=std::min(chunk,s.count-j*chunk);
   g.Triangles.VertexBuffer.StartAddress+=UINT64(j)*chunk*16;
   auto b=bottom;
   b.Inputs.pGeometryDescs=&g;
   b.DestAccelerationStructureData+=j*stride;
   b.ScratchAccelerationStructureData+=j*workStride;
   l->BuildRaytracingAccelerationStructure(&b,0,nullptr);
   ++rebuilt;
  }
  if(!reuse){
  fence.UAV.pResource=blas.Get();
  l->ResourceBarrier(1,&fence);
  fence.UAV.pResource=tlas.Get();
  l->BuildRaytracingAccelerationStructure(&top,0,nullptr);l->ResourceBarrier(1,&fence);
  }
  frames.stamp(l,2);
  l->SetComputeRootSignature(root.Get());
  l->SetPipelineState(pipelineFor(layers));
  l->SetDescriptorHeaps(1,heap.GetAddressOf());
  l->SetComputeRoot32BitConstant(3,layers,0);
  l->SetComputeRootShaderResourceView(0,tlas->GetGPUVirtualAddress());
  l->SetComputeRootDescriptorTable(1,heap->GetGPUDescriptorHandleForHeapStart());
  l->SetComputeRootShaderResourceView(2,positions->GetGPUVirtualAddress());
  transition(hdr.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  auto& capture=frames.slot[frames.current];
  bool check=false;
  if(capture.pending){
   // RGB budgets 1/4096, 1/1024, 1/256, distance-weighted 1/256,
   // second blocker, wave blocker, budget + second blocker, reference.
   UINT i=(frames.capacity-1-frames.remaining)%8;
   auto* test=i<7?probe[i].Get():pipelineFor(layers);
   if(test && (layers&256u) && footPipeline){
    capture.row.mode=i+1;
    // Slot zero owns the readback pair. Stride 9 cycles through all 8 tests.
    check=frames.pair && frames.current==0 && (frames.capacity-1-frames.remaining)%9<3;
    if(check)capture.row.diff=-2;
    l->SetPipelineState(test);
    l->Dispatch(dispatchWidth,dispatchHeight,1);
    fence.UAV.pResource=hdr.Get();l->ResourceBarrier(1,&fence);
    l->SetPipelineState(pipelineFor(layers));
   }
   frames.stamp(l,3);
   if(check){
    transition(hdr.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
    frames.snapshot(l,hdr.Get(),0);
    transition(hdr.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
   }
  }
  l->Dispatch(dispatchWidth,dispatchHeight,1);
  transition(hdr.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COMMON);
  frames.stamp(l,4);
  if(check){
   transition(hdr.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_SOURCE);
   frames.snapshot(l,hdr.Get(),1);
   transition(hdr.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_COMMON);
  }
  transition(positions.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
 }
};
}
