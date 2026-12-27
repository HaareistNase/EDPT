#pragma once
#include "gpu_events.h"
#include "feed_generated/convert.h"
#include "feed_generated/isolate.h"
#include "feed_generated/cluster.h"
#include "feed_generated/unpack.h"
namespace feed {
struct Startup {
 Runtime runtime;
 Router route{runtime};
 Events scope{route};
 DWORD thread=GetCurrentThreadId();
 bool owns(ID3D11DeviceContext4* c)const{return thread==GetCurrentThreadId()&&c==runtime.c.Get();}
 template<size_t N> static ComPtr<ID3DBlob> blob(const BYTE (&src)[N]){
  ComPtr<ID3DBlob> b;GPU(D3DCreateBlob(N,&b));memcpy(b->GetBufferPointer(),src,N);return b;
 }
 explicit Startup(edpe::D3D11D3D12Bridge& bridge){
  ComPtr<ID3D11Device5> a;ComPtr<ID3D12Device5> d;ComPtr<ID3D11DeviceContext4> c;
  GPU(bridge.d3d11Device()->QueryInterface(IID_PPV_ARGS(&a)));
  GPU(bridge.d3d12Device()->QueryInterface(IID_PPV_ARGS(&d)));
  ComPtr<ID3D11DeviceContext> ctx;a->GetImmediateContext(&ctx);GPU(ctx.As(&c));
  runtime.init(a.Get(),c.Get(),d.Get(),bridge.commandQueue(),blob(convertShader).Get(),blob(isolateShader).Get(),blob(clusterShader).Get(),blob(unpackShader).Get());
 }
};
}
