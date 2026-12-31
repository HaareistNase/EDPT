#pragma once
#include "triangle_material.h"
#include <fstream>
#include "gpu_times.h"
#if defined(COBRA_FEED_STARTUP) || defined(COBRA_FEED_EMBED)
#include "feed_generated/station.h"
#include "feed_generated/station77.h"
#endif
namespace feed {
struct Renderer {
 FrameTimes times;
 ComPtr<ID3D12Resource> detailChain,detailSource;
 ComPtr<ID3D12Device5> device;
 ComPtr<ID3D12Resource> positions,blas,tlas,scratch,instance,hdr;
 ComPtr<ID3D12RootSignature> root;
 ComPtr<ID3D12PipelineState> pipeline,reference77;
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
 void init(ID3D12Device5* d,Stream& stream,Shared& albedo,Shared& hud,Shared& preFlare,Shared& glare,Shared& sky,Shared& cones,Shared& planet,Shared& headBefore,Shared& headAfter,Lighting& lights,bool lit,TriangleMaterials& tri){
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
  d->GetRaytracingAccelerationStructurePrebuildInfo(&bottom.Inputs,&a);
  d->GetRaytracingAccelerationStructurePrebuildInfo(&top.Inputs,&b);
  blas=buffer(a.ResultDataMaxSizeInBytes,D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,true);
  tlas=buffer(b.ResultDataMaxSizeInBytes,D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,true);
  // Allocate non-overlapping scratch space for BLAS and TLAS in the same heap.
  const UINT64 bottomBytes=(a.ScratchDataSizeInBytes+255ull)&~255ull;
  scratch=buffer(bottomBytes+b.ScratchDataSizeInBytes,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,true);
  instance=buffer(64,D3D12_RESOURCE_STATE_GENERIC_READ,false,true);
  D3D12_RAYTRACING_INSTANCE_DESC inst{};inst.InstanceMask=255;
  for(int j=0;j<3;j++)inst.Transform[j][j]=1;
  inst.AccelerationStructure=blas->GetGPUVirtualAddress();
  void* ptr;GPU(instance->Map(0,nullptr,&ptr));memcpy(ptr,&inst,64);instance->Unmap(0,nullptr);
  top.Inputs.InstanceDescs=instance->GetGPUVirtualAddress();
  top.DestAccelerationStructureData=tlas->GetGPUVirtualAddress();
  bottom.DestAccelerationStructureData=blas->GetGPUVirtualAddress();
  bottom.ScratchAccelerationStructureData=scratch->GetGPUVirtualAddress();
  top.ScratchAccelerationStructureData=bottom.ScratchAccelerationStructureData+bottomBytes;
  D3D12_HEAP_PROPERTIES h{};h.Type=D3D12_HEAP_TYPE_DEFAULT;
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,18,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
  GPU(d->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));
  if(lit){
   detailSource=tri.detailBC4.resource;
   D3D12_RESOURCE_DESC detail{};
   detail.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;detail.Width=detail.Height=1024;
   detail.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;detail.MipLevels=11;
   detail.DepthOrArraySize=detail.SampleDesc.Count=1;
   GPU(d->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&detail,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&detailChain)));
  }
  auto cpu=heap->GetCPUDescriptorHandleForHeapStart();
  for(auto p:{albedo.resource.Get(),lit?tri.uv.resource.Get():hud.resource.Get(),lights.maps[0].resource.Get(),lights.maps[1].resource.Get(),lights.maps[2].resource.Get(),lights.maps[3].resource.Get(),lit?tri.atlas.resource.Get():hud.resource.Get(),lit?sky.resource.Get():hud.resource.Get(),lit?tri.index.resource.Get():hud.resource.Get(),lit?tri.layerAtlas.resource.Get():hud.resource.Get(),lit?detailChain.Get():hud.resource.Get()}){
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
  }else throw std::logic_error("full scene required");
  D3D12_DESCRIPTOR_RANGE ranges[]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,10,1,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,12,0,10},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,0,0,11},{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,6,15,0,12}};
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
  pd.CS={station77Shader,sizeof(station77Shader)};
  GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&reference77)));
#endif
 }
 #include "reference66.inl"
 void record(ID3D12GraphicsCommandList4* l,const Stream& s,UINT layers,bool reuse=false,bool baseline=false){
  times.stamp(l,0);
  if(!s.count||s.count%3||s.count>maxVertices)throw std::invalid_argument("invalid geometry");
  auto transition=[&](ID3D12Resource* res,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){
   D3D12_RESOURCE_BARRIER x{};x.Transition={res,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,a,b};l->ResourceBarrier(1,&x);
  };
  D3D12_TEXTURE_COPY_LOCATION dst{},src{};dst.pResource=positions.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  src.pResource=s.geometry.resource.Get();dst.PlacedFootprint=positionFootprint;
  D3D12_BOX box{0,0,0,Stream::width,(s.count+Stream::width-1)/Stream::width,1};
  if(!reuse)l->CopyTextureRegion(&dst,0,0,0,&src,&box);
  transition(positions.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  geo.Triangles.VertexCount=s.count;
  D3D12_RESOURCE_BARRIER fence{};fence.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
  l->ResourceBarrier(1,&fence);
  times.stamp(l,1);
  if(!reuse)l->BuildRaytracingAccelerationStructure(&bottom,0,nullptr);
  // Independent detail levels can copy while the BLAS builds.
  if(detailChain){
   transition(detailChain.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
   D3D12_TEXTURE_COPY_LOCATION from{},to{};
   from.pResource=detailSource.Get();to.pResource=detailChain.Get();
   for(UINT dim=1024;dim;dim>>=1,++to.SubresourceIndex){
    UINT x=2048-2*dim;D3D12_BOX box{x,0,0,x+dim,dim,1};
    l->CopyTextureRegion(&to,0,0,0,&from,&box);
   }
   transition(detailChain.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  }
  if(!reuse){
  fence.UAV.pResource=blas.Get();
  l->ResourceBarrier(1,&fence);
  fence.UAV.pResource=tlas.Get();
  l->BuildRaytracingAccelerationStructure(&top,0,nullptr);l->ResourceBarrier(1,&fence);
  }
  times.stamp(l,2);
  l->SetComputeRootSignature(root.Get());
  l->SetPipelineState(baseline&&reference77?reference77.Get():pipeline.Get());
  l->SetDescriptorHeaps(1,heap.GetAddressOf());
  l->SetComputeRoot32BitConstant(3,layers,0);
  l->SetComputeRootShaderResourceView(0,tlas->GetGPUVirtualAddress());
  l->SetComputeRootDescriptorTable(1,heap->GetGPUDescriptorHandleForHeapStart());
  l->SetComputeRootShaderResourceView(2,positions->GetGPUVirtualAddress());
  transition(hdr.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  l->Dispatch(dispatchWidth,dispatchHeight,1);
  times.stamp(l,3);
  transition(hdr.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COMMON);
  transition(positions.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
 }
};
}

