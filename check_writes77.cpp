#include <thread>
#include <algorithm>
#define NOMINMAX
#define COBRA_FEED_EMBED
#define PATH67_TEST
#include "CobraLab/gpu_runtime.h"
#include "CobraLab/feed_generated/hit67.h"
#include "CobraLab/effect_probe.h"
#include "CobraLab/feed_generated/convert.h"
#include "CobraLab/feed_generated/bake.h"
namespace baseline65 {
#include "CobraLab/feed_generated/bake65.h"
}
#include "CobraLab/feed_generated/cluster.h"
#include "CobraLab/feed_generated/unpack.h"
using namespace feed;
template<size_t N> ComPtr<ID3DBlob> blob(const BYTE (&src)[N]){
 ComPtr<ID3DBlob> b;GPU(D3DCreateBlob(N,&b));memcpy(b->GetBufferPointer(),src,N);return b;
}
#include "CobraLab/gpu_events.h"
#include "CobraLive/src/vtable_hook.h"
using Ctx=ID3D11DeviceContext;
std::atomic<Ctx*> s_primary_hook_ctx{};
constexpr int kMap=14,kUnmap=15,kUpdateSubresource=48,kExecuteCommandList=58;
edpe::VTableHook h;
using MapFn=HRESULT(STDMETHODCALLTYPE*)(Ctx*,ID3D11Resource*,UINT,D3D11_MAP,UINT,D3D11_MAPPED_SUBRESOURCE*);
HRESULT STDMETHODCALLTYPE observedMap(Ctx* c,ID3D11Resource* r,UINT s,D3D11_MAP t,UINT f,D3D11_MAPPED_SUBRESOURCE* m){
 if(t!=D3D11_MAP_READ)Events::beforeWrite(c,r);
 return reinterpret_cast<MapFn>(h.liveStubForSlot(kMap))(c,r,s,t,f,m);
}
void STDMETHODCALLTYPE observedUnmap(Ctx* c,ID3D11Resource* r,UINT s){
 Events::beforeWrite(c,r);
 reinterpret_cast<decltype(&observedUnmap)>(h.liveStubForSlot(kUnmap))(c,r,s);
}
void STDMETHODCALLTYPE observedUpdateSubresource(Ctx* c,ID3D11Resource* r,UINT s,const D3D11_BOX* b,const void* p,UINT x,UINT y){
 Events::beforeWrite(c,r);
 reinterpret_cast<decltype(&observedUpdateSubresource)>(h.liveStubForSlot(kUpdateSubresource))(c,r,s,b,p,x,y);
}
void STDMETHODCALLTYPE observedExecuteCommandList(Ctx* c,ID3D11CommandList* l,BOOL keep){
 Events::beforeWrite(c,nullptr);
 reinterpret_cast<decltype(&observedExecuteCommandList)>(h.liveStubForSlot(kExecuteCommandList))(c,l,keep);
}
#include "CobraLive/src/material_writes.inl"
int main(int argc,char** argv)try{
 if(argc%2==0)return 7;
 ComPtr<IDXGIFactory4> factory;GPU(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
 ComPtr<IDXGIAdapter1> adapter;GPU(factory->EnumAdapters1(0,&adapter));
 ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
 GPU(D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context));
 ComPtr<ID3D11Device5> a;ComPtr<ID3D11DeviceContext4> c;GPU(device.As(&a));GPU(context.As(&c));

 ComPtr<ID3D12Device5> d;GPU(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&d)));
 ComPtr<ID3D12CommandQueue> q;D3D12_COMMAND_QUEUE_DESC desc{};
 GPU(d->CreateCommandQueue(&desc,IID_PPV_ARGS(&q)));
 for(int arg=1;arg==1||arg<argc;arg+=2){
 if(arg<argc){frameWidth=std::stoul(argv[arg]);frameHeight=std::stoul(argv[arg+1]);}
 if(frameWidth<32||frameHeight<32||frameWidth>8192||frameHeight>8192)return 7;
 auto run=std::make_unique<Runtime>();
 run->init(a.Get(),c.Get(),d.Get(),q.Get(),blob(convertShader).Get(),blob(bakeShader).Get(),blob(clusterShader).Get(),blob(unpackShader).Get());
 Router router{*run};Events scope(router);router.state=Router::geometry;
 auto& mat=run->tri;
 s_primary_hook_ctx=context.Get();
 auto mode=edpe::contextHookModeFor(c.Get());
 if(mode!=edpe::HookMode::LiveCopy||!h.initialize(c.Get(),mode))return 1;
 struct Guard{~Guard(){h.unhookAll();}} guard;
 material_writes::install(c.Get(),h);
 if(batchWritesTracked(c.Get()))return 2;
 for(auto& e:material_writes::methods)if(!e.arm&&!h.hook(c.Get(),e.slot,e.callback,nullptr,mode))return 3;
 mat.batching=batchWritesTracked(c.Get());if(!mat.batching)return 4;
 D3D11_BUFFER_DESC b{1024,D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
 float value[256]={1,2,3};D3D11_SUBRESOURCE_DATA init{value};
 ComPtr<ID3D11Buffer> other;GPU(a->CreateBuffer(&b,&init,&other));GPU(a->CreateBuffer(&b,&init,&mat.gains));mat.size=64;
 auto enqueue=[&](UINT i){
  mat.data={0,0,1,1,i,1,0,0};mat.finish(c.Get(),run->stream.idSource.Get());
 };
 mat.begin();enqueue(0);enqueue(1);value[2]=4;
 c->UpdateSubresource(other.Get(),0,nullptr,value,0,0);
 if(mat.jobs.size()!=2)return 5;
 c->CopyResource(mat.gains.Get(),other.Get());if(!mat.jobs.empty())return 6;
 enqueue(2);enqueue(3);value[2]=5;
 c->UpdateSubresource1(mat.gains.Get(),0,nullptr,value,0,0,0);
 if(!mat.jobs.empty())return 7;
 enqueue(4);enqueue(5);value[2]=6;
 c->UpdateSubresource(mat.gains.Get(),0,nullptr,value,0,0);
 if(!mat.jobs.empty())return 8;
 b.Usage=D3D11_USAGE_DYNAMIC;b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
 mat.gains.Reset();GPU(a->CreateBuffer(&b,&init,&mat.gains));
 enqueue(6);enqueue(7);
 D3D11_MAPPED_SUBRESOURCE map{};
 GPU(c->Map(mat.gains.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map));
 value[2]=7;memcpy(map.pData,value,1024);c->Unmap(mat.gains.Get(),0);
 if(!mat.jobs.empty())return 9;
 enqueue(8);enqueue(9);mat.flushBatch(c.Get(),run->stream.idSource.Get());
 D3D11_TEXTURE2D_DESC t{10,1,1,1,DXGI_FORMAT_R32G32B32A32_UINT,{1,0},D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ};
 ComPtr<ID3D11Texture2D> stage;GPU(a->CreateTexture2D(&t,nullptr,&stage));
 D3D11_BOX box{0,0,0,10,1,1};c->CopySubresourceRegion(stage.Get(),0,0,0,0,mat.index.texture.Get(),0,&box);
 GPU(c->Map(stage.Get(),0,D3D11_MAP_READ,0,&map));
 for(int i=0;i<10;i++)if(static_cast<float*>(map.pData)[4*i+3]!=3+i/2)return 10;
 c->Unmap(stage.Get(),0);
 #include "check_cache77.inl"
 h.hook(c.Get(),47,h.liveStubForSlot(47),nullptr,mode);
 if(batchWritesTracked(c.Get()))return 11;
 puts("PASS D3D11 hardware write guards, Map DISCARD, CB rewrites, copy, Update1, 10 gain values and slot loss");
 }
 return 0;
}catch(...){return 12;}
