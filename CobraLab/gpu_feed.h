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
namespace feed {
using Microsoft::WRL::ComPtr;
inline void check(HRESULT hr,int line){
 if(FAILED(hr)){std::cerr<<"HRESULT "<<std::hex<<hr<<std::dec<<" line "<<line<<"\n";throw std::runtime_error("GPU call");}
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
  for(int j=0;j<4;j++)maps[j].init(a,b,j==3?1024:3840,j==3?640:2160,formats[j],(j==3?D3D11_BIND_UNORDERED_ACCESS:0)|D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET);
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
 using DrawKey=std::array<uintptr_t,11>;
 struct Span { DrawKey key; UINT start; };
 std::vector<Span> spans;
 bool tracking=false;
 void track(ID3D11DeviceContext* ctx,ID3D11GeometryShader* gs,UINT vertices,UINT instances,UINT first,UINT start,INT baseVertex){
  if(!tracking)return;
  ComPtr<ID3D11Buffer> vb,ib;UINT stride=0,offset=0,io=0;DXGI_FORMAT format{};
  ctx->IAGetVertexBuffers(0,1,&vb,&stride,&offset);ctx->IAGetIndexBuffer(&ib,&format,&io);
  spans.push_back({{uintptr_t(vb.Get()),uintptr_t(ib.Get()),uintptr_t(gs),stride,offset,io,vertices,instances,first,start,UINT(baseVertex)},count});
 }

 static constexpr UINT width=4096;
 ComPtr<ID3D11Buffer> positions;
 ComPtr<ID3D11ShaderResourceView> source;
 ComPtr<ID3D11UnorderedAccessView> dest;
 ComPtr<ID3D11ComputeShader> convert;
 Shared geometry;
 UINT capacity=0,count=0;
 void init(ID3D11Device* dev,ID3D12Device* dx,UINT rows,ID3DBlob* cs){
  if(!rows||rows>16384)throw std::invalid_argument("stream size");
  capacity=width*rows;
  D3D11_BUFFER_DESC b{};b.ByteWidth=capacity*16;b.BindFlags=D3D11_BIND_STREAM_OUTPUT|D3D11_BIND_SHADER_RESOURCE;
  GPU(dev->CreateBuffer(&b,nullptr,&positions));
  D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
  srv.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;srv.Buffer.NumElements=capacity;
  GPU(dev->CreateShaderResourceView(positions.Get(),&srv,&source));
  geometry.init(dev,dx,width,rows,DXGI_FORMAT_R32G32B32A32_FLOAT,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
  GPU(dev->CreateUnorderedAccessView(geometry.texture.Get(),nullptr,&dest));
  GPU(dev->CreateComputeShader(cs->GetBufferPointer(),cs->GetBufferSize(),nullptr,&convert));
 }
 static ComPtr<ID3D11GeometryShader> passthrough(ID3D11Device* d,const void* bytes,size_t size){
  D3D11_SO_DECLARATION_ENTRY entry{0,"SV_Position",0,0,4,0};UINT stride=16;
  ComPtr<ID3D11GeometryShader> gs;
  GPU(d->CreateGeometryShaderWithStreamOutput(bytes,size,&entry,1,&stride,1,0,nullptr,&gs));
  return gs;
 }
 // Only direct triangle lists with no existing SO, tessellation or geometry stage.
 template<class Draw> bool observe(ID3D11DeviceContext* ctx,ID3D11GeometryShader* gs,UINT vertices,UINT instances,Draw draw){
  D3D11_PRIMITIVE_TOPOLOGY topology;ctx->IAGetPrimitiveTopology(&topology);
  ComPtr<ID3D11GeometryShader> old;ctx->GSGetShader(&old,nullptr,nullptr);
  ID3D11Buffer* buffers[4]{};ctx->SOGetTargets(4,buffers);
  bool busy=false;for(auto p:buffers)if(p){p->Release();busy=true;}
  if(!gs||busy||old||topology!=D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST||!vertices||vertices%3||!instances||vertices>(capacity-count)/instances){
   draw();return false;
  }
  UINT offset=count*16;
  ctx->GSSetShader(gs,nullptr,0);
  ctx->SOSetTargets(1,positions.GetAddressOf(),&offset);
  draw();
  ctx->SOSetTargets(0,nullptr,nullptr);ctx->GSSetShader(nullptr,nullptr,0);
  count+=vertices*instances;return true;
 }
 // Call on an isolated compute context after all geometry and before signalling.
 void publish(ID3D11DeviceContext* ctx){
  ctx->CSSetShader(convert.Get(),nullptr,0);
  ctx->CSSetShaderResources(0,1,source.GetAddressOf());
  ctx->CSSetUnorderedAccessViews(0,1,dest.GetAddressOf(),nullptr);
  ctx->Dispatch(width/64,(count/3+width-1)/width,1);
  ID3D11ShaderResourceView* empty=nullptr;ID3D11UnorderedAccessView* none=nullptr;
  ctx->CSSetShaderResources(0,1,&empty);ctx->CSSetUnorderedAccessViews(0,1,&none,nullptr);
  ctx->CSSetShader(nullptr,nullptr,0);
 }
};
}
