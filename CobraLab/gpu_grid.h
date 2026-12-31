#pragma once
#include "gpu_feed.h"
#include "portal_gate.h"
namespace feed {
struct Grid {
 struct Lamp {float v[8];};
 ComPtr<ID3D11Buffer> packed;
 ComPtr<ID3D11ShaderResourceView> source;
 ComPtr<ID3D11UnorderedAccessView> decoded;
 ComPtr<ID3D11ComputeShader> unpack;
 UINT count=0, failedBatch=0;
 const wchar_t* failure=nullptr;
 UINT spots=0,points=0,tubes=0;
 bool approach=false;
 PortalGate gate;
 ComPtr<ID3D11Buffer> buffer,params;
 ComPtr<ID3D11ShaderResourceView> view;
 ComPtr<ID3D11UnorderedAccessView> out;
 ComPtr<ID3D11ComputeShader> cs;
 void init(ID3D11Device* d,Lighting& lights,ID3DBlob* code,ID3DBlob* decoder){
  D3D11_BUFFER_DESC b{};b.ByteWidth=LIGHT_SLOTS*64;b.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
  b.StructureByteStride=16;b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
  GPU(d->CreateBuffer(&b,nullptr,&buffer));GPU(d->CreateShaderResourceView(buffer.Get(),nullptr,&view));
  GPU(d->CreateUnorderedAccessView(buffer.Get(),nullptr,&decoded));
  b={};b.ByteWidth=LIGHT_LIMIT*112;b.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  GPU(d->CreateBuffer(&b,nullptr,&packed));
  D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_R32G32B32A32_UINT;
  srv.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;srv.Buffer.NumElements=LIGHT_LIMIT*7;
  GPU(d->CreateShaderResourceView(packed.Get(),&srv,&source));
  GPU(d->CreateComputeShader(decoder->GetBufferPointer(),decoder->GetBufferSize(),nullptr,&unpack));
  b={};b.ByteWidth=16;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  GPU(d->CreateBuffer(&b,nullptr,&params));
  GPU(d->CreateUnorderedAccessView(lights.maps[3].texture.Get(),nullptr,&out));
  GPU(d->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&cs));
 }
 bool capture(ID3D11DeviceContext4* c,ID3DDeviceContextState* isolated,UINT n,UINT first,UINT spot=0,bool area=false){
  auto fail=[&](const wchar_t* reason){failure=reason;failedBatch=n;return false;};
  if(!n||n>LIGHT_LIMIT-count)return fail(L"capacity");
  ComPtr<ID3D11Buffer> vb,cb;
  UINT stride,offset,base,length;
  if(spot&&!area){
   ComPtr<ID3D11ShaderResourceView> srv;c->VSGetShaderResources(0,1,&srv);
   if(!srv)return fail(L"srv");
   D3D11_SHADER_RESOURCE_VIEW_DESC desc{};srv->GetDesc(&desc);
   if(desc.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER||desc.Buffer.NumElements<n)return fail(L"view");
   ComPtr<ID3D11Resource> res;srv->GetResource(&res);
   if(FAILED(res.As(&vb)))return fail(L"buffer");
   D3D11_BUFFER_DESC layout{};vb->GetDesc(&layout);
   if(layout.StructureByteStride!=spot)return fail(L"structured-stride");
   stride=spot;offset=desc.Buffer.FirstElement*stride;
   // SV_InstanceID starts at zero for each structured light batch.
   first=0;
  }else c->IAGetVertexBuffers(1,1,&vb,&stride,&offset);
  c->VSGetConstantBuffers1(2,1,&cb,&base,&length);
  if(!vb||!cb||stride!=(spot?spot:32)||offset%4||length<47)return fail(L"binding-layout");
  D3D11_BUFFER_DESC v,b;vb->GetDesc(&v);cb->GetDesc(&b);
  UINT64 start=offset+UINT64(first)*stride;
  if(start+stride*n>v.ByteWidth||(UINT64(base)+47)*16>b.ByteWidth)return fail(L"range");
  D3D11_BOX box{UINT(start),0,0,UINT(start)+stride*n,1,1};
  c->CopySubresourceRegion(packed.Get(),0,0,0,0,vb.Get(),0,&box);
  ComPtr<ID3DDeviceContextState> prev;c->SwapDeviceContextState(isolated,&prev);
  UINT range[4]={count+1,n,spot/16,area?1u:0u};
  c->UpdateSubresource(params.Get(),0,nullptr,range,0,0);
  c->CSSetConstantBuffers(0,1,params.GetAddressOf());
  c->CSSetConstantBuffers1(2,1,cb.GetAddressOf(),&base,&length);
  c->CSSetShaderResources(0,1,source.GetAddressOf());
  c->CSSetUnorderedAccessViews(0,1,decoded.GetAddressOf(),nullptr);
  c->CSSetShader(unpack.Get(),nullptr,0);c->Dispatch((n+63)/64,1,1);
  c->ClearState();c->SwapDeviceContextState(prev.Get(),nullptr);
  if(area&&spot==32)tubes+=n;
  count+=n;return true;
 }
 void publish(ID3D11DeviceContext* c,bool ambient){
  bool inside=gate.update(spots,points);
  approach=!inside && spots && tubes;
  UINT size[4]={count,UINT(inside),UINT(approach),UINT(ambient)};

  c->UpdateSubresource(params.Get(),0,nullptr,size,0,0);
  c->CSSetShader(cs.Get(),nullptr,0);c->CSSetConstantBuffers(1,1,params.GetAddressOf());
  c->CSSetShaderResources(5,1,view.GetAddressOf());c->CSSetUnorderedAccessViews(2,1,out.GetAddressOf(),nullptr);
  c->Dispatch(8,5,36);
  ID3D11UnorderedAccessView* empty=nullptr;c->CSSetUnorderedAccessViews(2,1,&empty,nullptr);
 }
};
}
