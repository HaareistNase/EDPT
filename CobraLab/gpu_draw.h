#pragma once
#include "gpu_feed.h"
#include <fstream>
#include "gpu_times.h"
#include "gpu_rr.h"
#include <map>
#if defined(COBRA_FEED_STARTUP) || defined(COBRA_FEED_EMBED)
#include "feed_generated/station.h"
#include "feed_generated/solar.h"
#include "feed_generated/glow.h"
#include "feed_generated/filterGI.h"
#include "feed_generated/finish.h"

#include "feed_generated/compose.h"
#endif
namespace feed {
struct Renderer {
 FrameTimes times;
 RayReconstruction rr;
 ComPtr<ID3D12PipelineState> compose;
 ComPtr<ID3D12Resource> oldVertices,ranges;
 std::vector<Stream::Span> preceding;
 void match(const Stream& stream){
  rr.data.history=0;
  if(stream.spans.size()>65536){preceding.clear();return;}
  std::map<Stream::DrawKey,UINT> offsets,counts;
  for(auto& d:preceding)if(!offsets.emplace(d.key,d.start).second)offsets[d.key]=UINT_MAX;
  for(auto& d:stream.spans)counts[d.key]++;
  unsigned matched=0;
  void* mapped;GPU(ranges->Map(0,nullptr,&mapped));auto ptr=static_cast<UINT*>(mapped);
  for(auto& d:stream.spans){
   auto it=offsets.find(d.key);
   *ptr++=d.start;
   UINT index=counts[d.key]==1 && it!=offsets.end()?it->second:UINT_MAX;
   if(index!=UINT_MAX)matched++;
   *ptr++=index;
  }
  ranges->Unmap(0,nullptr);
  if(matched)rr.data.history=UINT(stream.spans.size());
  preceding=stream.spans;
 }
 ComPtr<ID3D12Device5> device;
 ComPtr<ID3D12Resource> positions,blas,tlas,scratch,instance,output;
 ComPtr<ID3D12RootSignature> root;
 ComPtr<ID3D12PipelineState> pipeline,solar,glow,filterGI,finish;
 ComPtr<ID3D12Resource> hdr;
 ComPtr<ID3D12DescriptorHeap> heap;
 D3D12_RAYTRACING_GEOMETRY_DESC geo{};
 D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC bottom{},top{};
 UINT maxVertices=0;
 ComPtr<ID3D12Resource> buffer(UINT64 size,D3D12_RESOURCE_STATES state,bool writable=false,bool cpu=false){
  D3D12_HEAP_PROPERTIES h{};h.Type=cpu?D3D12_HEAP_TYPE_UPLOAD:D3D12_HEAP_TYPE_DEFAULT;
  D3D12_RESOURCE_DESC b{};b.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;b.Width=size;b.Height=b.DepthOrArraySize=b.MipLevels=b.SampleDesc.Count=1;
  b.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;if(writable)b.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  ComPtr<ID3D12Resource> result;
  GPU(device->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&b,state,nullptr,IID_PPV_ARGS(&result)));
  return result;
 }
 void init(ID3D12Device5* d,Stream& stream,Shared& albedo,Shared& hud,Shared& glare,Shared& sky,Lighting& lights,bool lit){
  device=d;maxVertices=stream.capacity/3*3;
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
  scratch=buffer(std::max(a.ScratchDataSizeInBytes,b.ScratchDataSizeInBytes),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,true);
  instance=buffer(64,D3D12_RESOURCE_STATE_GENERIC_READ,false,true);
  D3D12_RAYTRACING_INSTANCE_DESC inst{};inst.InstanceMask=255;
  for(int j=0;j<3;j++)inst.Transform[j][j]=1;
  inst.AccelerationStructure=blas->GetGPUVirtualAddress();
  void* ptr;GPU(instance->Map(0,nullptr,&ptr));memcpy(ptr,&inst,64);instance->Unmap(0,nullptr);
  top.Inputs.InstanceDescs=instance->GetGPUVirtualAddress();
  top.DestAccelerationStructureData=tlas->GetGPUVirtualAddress();
  bottom.DestAccelerationStructureData=blas->GetGPUVirtualAddress();
  top.ScratchAccelerationStructureData=bottom.ScratchAccelerationStructureData=scratch->GetGPUVirtualAddress();
  D3D12_HEAP_PROPERTIES h{};h.Type=D3D12_HEAP_TYPE_DEFAULT;
  auto desc=albedo.resource->GetDesc();desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;desc.Layout=D3D12_TEXTURE_LAYOUT_UNKNOWN;
  GPU(d->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&output)));
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,18,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
  GPU(d->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));
  auto cpu=heap->GetCPUDescriptorHandleForHeapStart();
  for(auto p:{albedo.resource.Get(),hud.resource.Get(),lights.maps[0].resource.Get(),lights.maps[1].resource.Get(),lights.maps[2].resource.Get(),lights.maps[3].resource.Get(),lit?glare.resource.Get():hud.resource.Get(),lit?sky.resource.Get():hud.resource.Get()}){
   d->CreateShaderResourceView(p,nullptr,cpu);cpu.ptr+=d->GetDescriptorHandleIncrementSize(hd.Type);
  }
  d->CreateUnorderedAccessView(output.Get(),nullptr,nullptr,cpu);
  if(lit){
   rr.init(d);
   if(rr.data.enabled){
    oldVertices=buffer(UINT64(stream.capacity)*16,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    ranges=buffer(65536*8,D3D12_RESOURCE_STATE_GENERIC_READ,false,true);
    stream.tracking=true;
   }
   constexpr UINT bytes=8*(3840*2160+4*960*540+6)+12*3840*2160;
   hdr=buffer(bytes,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,true);
   D3D12_UNORDERED_ACCESS_VIEW_DESC view{};view.ViewDimension=D3D12_UAV_DIMENSION_BUFFER;
   view.Format=DXGI_FORMAT_R32_TYPELESS;view.Buffer.NumElements=bytes/4;view.Buffer.Flags=D3D12_BUFFER_UAV_FLAG_RAW;
   cpu.ptr+=d->GetDescriptorHandleIncrementSize(hd.Type);
   d->CreateUnorderedAccessView(hdr.Get(),nullptr,&view,cpu);
   for(auto& t:rr.tex){
    cpu.ptr+=d->GetDescriptorHandleIncrementSize(hd.Type);
    D3D12_UNORDERED_ACCESS_VIEW_DESC nullView{};
    nullView.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;nullView.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
    d->CreateUnorderedAccessView(t.Get(),nullptr,t?nullptr:&nullView,cpu);
   }
  }
  D3D12_DESCRIPTOR_RANGE ranges[]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,8,1,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,10,0,0,8}};
  D3D12_ROOT_PARAMETER params[5]{};params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
  params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;params[1].DescriptorTable={2,ranges};
  params[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;params[2].Constants={0,0,6};
  for(UINT j=3;j<5;j++){params[j].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;params[j].Descriptor.ShaderRegister=j+6;}
  D3D12_ROOT_SIGNATURE_DESC rd{5,params};ComPtr<ID3DBlob> blob;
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
  if(lit){
#if defined(COBRA_FEED_STARTUP) || defined(COBRA_FEED_EMBED)
   pd.CS={solarShader,sizeof(solarShader)};
   GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&solar)));
   pd.CS={glowShader,sizeof(glowShader)};
   GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&glow)));
   pd.CS={filterGIShader,sizeof(filterGIShader)};
   GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&filterGI)));
   pd.CS={finishShader,sizeof(finishShader)};
#else
   std::ifstream gi("gpu_glow.bin",std::ios::binary),post("gpu_finish.bin",std::ios::binary);
   std::vector<char> g((std::istreambuf_iterator<char>(gi)),{}),f((std::istreambuf_iterator<char>(post)),{});
   std::ifstream star("gpu_solar.bin",std::ios::binary);
   std::vector<char> sc((std::istreambuf_iterator<char>(star)),{});
   pd.CS={sc.data(),sc.size()};
   GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&solar)));
   pd.CS={g.data(),g.size()};
   GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&glow)));
   std::ifstream denoise("gpu_filterGI.bin",std::ios::binary);
   std::vector<char> filtered((std::istreambuf_iterator<char>(denoise)),{});
   pd.CS={filtered.data(),filtered.size()};
   GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&filterGI)));
   pd.CS={f.data(),f.size()};
#endif
   GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&finish)));
   if(rr.data.enabled){
#if defined(COBRA_FEED_STARTUP) || defined(COBRA_FEED_EMBED)


    pd.CS={composeShader,sizeof(composeShader)};
#else
    std::ifstream cf("gpu_compose.bin",std::ios::binary);
    std::vector<char> cb((std::istreambuf_iterator<char>(cf)),{});


    pd.CS={cb.data(),cb.size()};
#endif
    GPU(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&compose)));
   }
  }
 }
 void record(ID3D12GraphicsCommandList4* l,const Stream& s,ID3D12Resource* target){
  if(!s.count||s.count%3||s.count>maxVertices)throw std::invalid_argument("invalid geometry");
  auto transition=[&](ID3D12Resource* res,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){
   D3D12_RESOURCE_BARRIER x{};x.Transition={res,0,a,b};l->ResourceBarrier(1,&x);
  };
  times.stamp(l,0);
  D3D12_TEXTURE_COPY_LOCATION dst{},src{};dst.pResource=positions.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  src.pResource=s.geometry.resource.Get();auto desc=src.pResource->GetDesc();
  device->GetCopyableFootprints(&desc,0,1,0,&dst.PlacedFootprint,nullptr,nullptr,nullptr);
  D3D12_BOX box{0,0,0,Stream::width,(s.count+Stream::width-1)/Stream::width,1};
  l->CopyTextureRegion(&dst,0,0,0,&src,&box);
  transition(positions.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  times.stamp(l,1);
  geo.Triangles.VertexCount=s.count;
  D3D12_RESOURCE_BARRIER fence{};fence.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
  l->ResourceBarrier(1,&fence);
  l->BuildRaytracingAccelerationStructure(&bottom,0,nullptr);l->ResourceBarrier(1,&fence);
  l->BuildRaytracingAccelerationStructure(&top,0,nullptr);l->ResourceBarrier(1,&fence);
  times.stamp(l,2);
  rr.begin(l);
  auto& config=rr.data;
  if(config.enabled)match(s);
  auto bind=[&](){
  l->SetComputeRootSignature(root.Get());
  l->SetComputeRootShaderResourceView(3,(oldVertices?oldVertices:positions)->GetGPUVirtualAddress());
  l->SetComputeRootShaderResourceView(4,(ranges?ranges:positions)->GetGPUVirtualAddress());
  l->SetComputeRoot32BitConstants(2,6,&config,0);l->SetPipelineState(pipeline.Get());
  l->SetDescriptorHeaps(1,heap.GetAddressOf());l->SetComputeRootShaderResourceView(0,tlas->GetGPUVirtualAddress());
  l->SetComputeRootDescriptorTable(1,heap->GetGPUDescriptorHandleForHeapStart());
  };bind();
  if(hdr){
   l->SetPipelineState(solar.Get());l->Dispatch(1,1,1);
   l->ResourceBarrier(1,&fence);l->SetPipelineState(pipeline.Get());
  }
  l->Dispatch((config.w+7)/8,(config.h+7)/8,1);
  times.stamp(l,5);
  if(hdr){
   l->ResourceBarrier(1,&fence);l->SetPipelineState(glow.Get());l->Dispatch((config.w+31)/32,(config.h+31)/32,1);
  }
  if(hdr){
   l->ResourceBarrier(1,&fence);l->SetPipelineState(filterGI.Get());l->Dispatch(120,68,1);
  }
  times.stamp(l,6);
  if(hdr){
   l->ResourceBarrier(1,&fence);l->SetPipelineState(finish.Get());l->Dispatch((config.w+7)/8,(config.h+7)/8,1);
  }
  if(config.enabled){
   auto ua=D3D12_RESOURCE_STATE_UNORDERED_ACCESS,sr=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
   auto& t=rr.tex;
   for(int i=0;i<8;i++)if(i!=3)transition(t[i].Get(),ua,sr);
   bool success=rr.evaluate(l);
   for(int i=0;i<8;i++)if(i!=3)transition(t[i].Get(),sr,ua);
   l->ResourceBarrier(1,&fence);bind();l->SetPipelineState(compose.Get());l->Dispatch(480,270,1);
   if(!success){config=RayReconstruction::Constants{};rr.status(L"RR evaluation failed. Native");}
  }
  times.stamp(l,3);
  if(config.enabled){
   positions.Swap(oldVertices);
   geo.Triangles.VertexBuffer.StartAddress=positions->GetGPUVirtualAddress();
  }
  transition(positions.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
  transition(output.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
  transition(target,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_COPY_DEST);
  l->CopyResource(target,output.Get());
  transition(target,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PRESENT);
  transition(output.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  times.stamp(l,4);
 }
};
}
