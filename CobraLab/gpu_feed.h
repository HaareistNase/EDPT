#include "geometry_limits.h"
#include "light_layout.h"
#pragma once
#include <d3d11_4.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <array>
#include <vector>
#include <iostream>
#include <stdexcept>
#include "feed_generated/same.h"
#include "static_links.h"
namespace feed {
// One live Output per render thread. ResizeBuffers destroys it before reinitialization.
inline thread_local UINT frameWidth=3840,frameHeight=2160;
using Microsoft::WRL::ComPtr;
inline thread_local HRESULT lastFailure=S_OK;
inline thread_local int failureLine=0;
inline void check(HRESULT hr,int line){
 if(FAILED(hr)){lastFailure=hr;failureLine=line;throw std::runtime_error("GPU call");}
}
#define GPU(x) feed::check((x),__LINE__)
struct Shared {
 ComPtr<ID3D11Texture2D> texture;
 ComPtr<ID3D12Resource> resource;
 void init(ID3D11Device* a, ID3D12Device* b,UINT w,UINT h,DXGI_FORMAT format,UINT flags){
  D3D11_TEXTURE2D_DESC desc{};
  desc.Width=w;desc.Height=h;desc.Format=format;desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
  desc.MiscFlags=D3D11_RESOURCE_MISC_SHARED_NTHANDLE|D3D11_RESOURCE_MISC_SHARED;
  desc.BindFlags=flags;
  GPU(a->CreateTexture2D(&desc,nullptr,&texture));
  ComPtr<IDXGIResource1> dx;GPU(texture.As(&dx));
  HANDLE handle=nullptr;
  GPU(dx->CreateSharedHandle(nullptr,DXGI_SHARED_RESOURCE_READ|DXGI_SHARED_RESOURCE_WRITE,nullptr,&handle));
  HRESULT status=b->OpenSharedHandle(handle,IID_PPV_ARGS(&resource));CloseHandle(handle);GPU(status);
 }
};
struct Lighting {
 std::array<Shared,4> maps;
 void init(ID3D11Device* a,ID3D12Device* b){
  DXGI_FORMAT formats[]={DXGI_FORMAT_R10G10B10A2_UNORM,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_R11G11B10_FLOAT,DXGI_FORMAT_R32G32B32A32_UINT};
  for(int j=0;j<4;j++)maps[j].init(a,b,j==3?1024:frameWidth,j==3?LIGHT_ROWS:frameHeight,formats[j],(j==3?D3D11_BIND_UNORDERED_ACCESS:0)|D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET);
 }
};
struct Timeline {
 ComPtr<ID3D11Fence> first;
 ComPtr<ID3D12Fence> second;
 void init(ID3D11Device5* a,ID3D12Device* b){
  GPU(b->CreateFence(0,D3D12_FENCE_FLAG_SHARED,IID_PPV_ARGS(&second)));
  HANDLE handle=nullptr;GPU(b->CreateSharedHandle(second.Get(),nullptr,GENERIC_ALL,nullptr,&handle));
  auto hr=a->OpenSharedFence(handle,IID_PPV_ARGS(&first));CloseHandle(handle);GPU(hr);
 }
};
struct Stream {

 static constexpr UINT width=4096;
 ComPtr<ID3D11Buffer> positions,uvStream,idStream;
 ComPtr<ID3D11ShaderResourceView> uvSource,idSource;
 ComPtr<ID3D11ShaderResourceView> source;
 ComPtr<ID3D11UnorderedAccessView> dest;
 ComPtr<ID3D11ComputeShader> convert;
 Shared geometry;
 const char* reason=nullptr;UINT64 request=0;
 UINT capacity=0,count=0;
 // 4096 x EDPT_MAX_ROWS vertices, 3 vertices per triangle, 64 triangles per bit.
 using UVMask=std::array<UINT,EDPT_MASK_VECTORS*4>;
 ComPtr<ID3D11Buffer> uvMask;
 static UVMask makeMask(const StaticLinks* ranges,UINT vertices){
  UVMask words{};
  if(!ranges||!ranges->committed||vertices>width*EDPT_MAX_ROWS)return words;
  // Static links have y=0 or ~0. Neither accepts() nor the material
  // shader reads their UVs. Recompute from this frame, including changes
  // in the position, order or lengths of the contiguous runs.
  for(const auto& r:ranges->current){
   if(r.first>vertices/3||r.count>vertices/3-r.first)continue;
   UINT a=(r.first+63)/64,b=(r.first+r.count)/64;
   while(a<b&&(a&31)){words[a/32]|=1u<<(a&31);++a;}
   while(a+32<=b){words[a/32]=~0u;a+=32;}
   while(a<b){words[a/32]|=1u<<(a&31);++a;}
  }
  return words;
 }
 // Compare converted float bit patterns, including signed zeros. Tail
 // padding can only force an extra rebuild; it cannot conceal a changed vertex.
 ComPtr<ID3D11ComputeShader> checked;
 ComPtr<ID3D11Buffer> change,staging;
 ComPtr<ID3D11UnorderedAccessView> flag;
 void initComparison(ID3D11Device* dev,UINT rows){
  D3D11_FEATURE_DATA_FORMAT_SUPPORT2 fmt{DXGI_FORMAT_R32G32B32A32_FLOAT};
  if(FAILED(dev->CheckFeatureSupport(D3D11_FEATURE_FORMAT_SUPPORT2,&fmt,sizeof(fmt)))||
     !(fmt.OutFormatSupport2&D3D11_FORMAT_SUPPORT2_UAV_TYPED_LOAD))return;
  D3D11_BUFFER_DESC b{4*((rows+2)/3),D3D11_USAGE_DEFAULT,D3D11_BIND_UNORDERED_ACCESS};
  if(FAILED(dev->CreateBuffer(&b,nullptr,&change)))return;
  D3D11_UNORDERED_ACCESS_VIEW_DESC u{};
  u.Format=DXGI_FORMAT_R32_UINT;u.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;u.Buffer.NumElements=b.ByteWidth/4;
  if(FAILED(dev->CreateUnorderedAccessView(change.Get(),&u,&flag)))return;
  b.BindFlags=0;b.Usage=D3D11_USAGE_STAGING;b.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  if(FAILED(dev->CreateBuffer(&b,nullptr,&staging)))return;
  dev->CreateComputeShader(sameShader,sizeof(sameShader),nullptr,&checked);
 }
 UINT dirtyRow[4096]{};
 UINT witness=0,dirtyBins=0;
 bool identical(ID3D11DeviceContext* ctx,UINT& dirty,bool wait=false){
  D3D11_MAPPED_SUBRESOURCE map{};
  if(FAILED(ctx->Map(staging.Get(),0,D3D11_MAP_READ,wait?0:D3D11_MAP_FLAG_DO_NOT_WAIT,&map)))return false;
  dirty=witness=dirtyBins=0;
  for(UINT i=0;i<(count/3+width-1)/width;++i){
   UINT x=static_cast<const UINT*>(map.pData)[i];
   dirtyRow[i]=x;
   if(x){dirtyBins|=1u<<UINT(UINT64(i)*32/((count/3+width-1)/width));if(!dirty)witness=i*width+x;++dirty;}
  }
  const bool same=dirty==0;
  ctx->Unmap(staging.Get(),0);return same;
 }
 void init(ID3D11Device* dev,ID3D12Device* dx,UINT rows,ID3DBlob* cs){
  if(!rows||rows>EDPT_MAX_ROWS)throw std::invalid_argument("stream size");
  initComparison(dev,rows);
  D3D11_BUFFER_DESC maskDesc{sizeof(UVMask),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
  GPU(dev->CreateBuffer(&maskDesc,nullptr,&uvMask));
  capacity=width*rows;
  D3D11_BUFFER_DESC b{};b.ByteWidth=capacity*16;b.BindFlags=D3D11_BIND_STREAM_OUTPUT|D3D11_BIND_SHADER_RESOURCE;
  GPU(dev->CreateBuffer(&b,nullptr,&positions));
  D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
  srv.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;srv.Buffer.NumElements=capacity;
  GPU(dev->CreateShaderResourceView(positions.Get(),&srv,&source));
  b.ByteWidth=capacity*8;
  GPU(dev->CreateBuffer(&b,nullptr,&uvStream));
  srv.Format=DXGI_FORMAT_R32G32_FLOAT;
  GPU(dev->CreateShaderResourceView(uvStream.Get(),&srv,&uvSource));
  // Keep the batching SRV non-null. No LIT coverage job reads vertex IDs.
  b.ByteWidth=16;
  GPU(dev->CreateBuffer(&b,nullptr,&idStream));
  srv.Format=DXGI_FORMAT_R32G32B32A32_UINT;srv.Buffer.NumElements=1;
  GPU(dev->CreateShaderResourceView(idStream.Get(),&srv,&idSource));
  geometry.init(dev,dx,width,rows,DXGI_FORMAT_R32G32B32A32_FLOAT,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
  GPU(dev->CreateUnorderedAccessView(geometry.texture.Get(),nullptr,&dest));
  GPU(dev->CreateComputeShader(cs->GetBufferPointer(),cs->GetBufferSize(),nullptr,&convert));
 }
 static ComPtr<ID3D11GeometryShader> passthrough(ID3D11Device* d,const void* bytes,size_t size,UINT uv=0){
  D3D11_SO_DECLARATION_ENTRY entry[]={{0,"SV_Position",0,0,4,0},{0,"__USER_VERTEX_M_TEXCOORD",0,0,2,1},{0,"__USER_MATERIALMODULATION_DATAID",0,0,3,2},{0,"__USER_VERTEX_M_TEXCOORD",2,0,2,2}};
  if(uv==11)uv=0;
  UINT declarations=1+uv;
  if(uv>=5){
   declarations=3;
   if(uv==5)entry[2]={0,"__USER_GLASSCOLOURTINTRANGE",0,0,4,2};
   if(uv==6)entry[2].ComponentCount=2;
   if(uv==7)entry[2].ComponentCount=4;
   if(uv==8)entry[2]={0,"__USER_TEXT_COLOUR",0,0,4,2};
   if(uv==9)entry[2]={0,"__USER_ICON_BASECOLOUR",0,0,4,2};
   if(uv==10){
    entry[1]={0,"TEXCOORD",4,0,2,1};
    entry[2]={0,"TEXCOORD",4,2,2,2};
   }
   uv=2;
  }else if(uv>=3){
   declarations=uv;
   // Secondary coordinates occupy the two unused material-ID lanes.
   entry[2]={0,"__USER_VERTEX_M_TEXCOORD",0,2,2,2};
   uv=2;
  }
  UINT stride[]={16,8,16};
  ComPtr<ID3D11GeometryShader> gs;
  GPU(d->CreateGeometryShaderWithStreamOutput(bytes,size,entry,declarations,stride,1+uv,0,nullptr,&gs));
  return gs;
 }
 // Only direct triangle lists with no existing SO, tessellation or geometry stage.
 template<class Draw> bool observe(ID3D11DeviceContext* ctx,ID3D11GeometryShader* gs,UINT vertices,UINT instances,Draw draw,UINT uv=0){
  D3D11_PRIMITIVE_TOPOLOGY topology;ctx->IAGetPrimitiveTopology(&topology);
  ComPtr<ID3D11GeometryShader> old;ctx->GSGetShader(&old,nullptr,nullptr);
  ID3D11Buffer* buffers[4]{};ctx->SOGetTargets(4,buffers);
  bool busy=false;for(auto p:buffers)if(p){p->Release();busy=true;}
  if(uv!=0&&uv!=1&&uv!=11){reason="unexpectedStream";draw();return false;}
  if(!gs||busy||old||topology!=D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST||!vertices||vertices%3||!instances||vertices>(capacity-count)/instances){
   reason=!gs?"shader":busy?"streamBusy":old?"existingGS":topology!=D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST?"topology":
     !vertices||vertices%3||!instances?"counts":"capacity";
   request=UINT64(vertices)*instances;
   draw();return false;
  }
  UINT offsets[]={count*16,count*8,count*16}; ID3D11Buffer* outputs[]={positions.Get(),uvStream.Get(),idStream.Get()};
  ctx->GSSetShader(gs,nullptr,0);
  ctx->SOSetTargets(uv==11?1:uv>=3?3:1+uv,outputs,offsets);
  draw();
  ctx->SOSetTargets(0,nullptr,nullptr);ctx->GSSetShader(nullptr,nullptr,0);
  count+=vertices*instances;return true;
 }
 // Call on an isolated compute context after all geometry and before signalling.
 void publish(ID3D11DeviceContext* ctx,bool compare=false,const StaticLinks* ranges=nullptr){
  auto mask=makeMask(ranges,count);
  ctx->UpdateSubresource(uvMask.Get(),0,nullptr,mask.data(),0,0);
  ctx->CSSetConstantBuffers(4,1,uvMask.GetAddressOf());
  if(compare){
   UINT zero[4]{};ctx->ClearUnorderedAccessViewUint(flag.Get(),zero);
   ctx->CSSetUnorderedAccessViews(1,1,flag.GetAddressOf(),nullptr);
  }
  ctx->CSSetShader(compare?checked.Get():convert.Get(),nullptr,0);
  ctx->CSSetShaderResources(12,1,uvSource.GetAddressOf());
  ctx->CSSetShaderResources(0,1,source.GetAddressOf());
  ctx->CSSetUnorderedAccessViews(0,1,dest.GetAddressOf(),nullptr);
  ctx->Dispatch(width/64,(count/3+width-1)/width,1);
  ID3D11ShaderResourceView* empty=nullptr;ID3D11UnorderedAccessView* none=nullptr;
  ctx->CSSetShaderResources(12,1,&empty);ctx->CSSetShaderResources(0,1,&empty);ctx->CSSetUnorderedAccessViews(0,1,&none,nullptr);
  if(compare){
   ctx->CSSetUnorderedAccessViews(1,1,&none,nullptr);
   ctx->CopyResource(staging.Get(),change.Get());
  }
  ID3D11Buffer* clear=nullptr;ctx->CSSetConstantBuffers(4,1,&clear);
  ctx->CSSetShader(nullptr,nullptr,0);
 }
};
}
