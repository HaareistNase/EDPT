#include <algorithm>
#define NOMINMAX
#define COBRA_FEED_EMBED
#include "gpu_runtime.h"
#include "feed_generated/convert.h"
#include "feed_generated/bake.h"
#include "feed_generated/cluster.h"
#include "feed_generated/unpack.h"
using namespace feed;
template<size_t N> ComPtr<ID3DBlob> blob(const BYTE (&src)[N]){
 ComPtr<ID3DBlob> b;GPU(D3DCreateBlob(N,&b));memcpy(b->GetBufferPointer(),src,N);return b;
}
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
 auto& renderer=run->renderer;
 if(!renderer.enableQuality())return 9;
 auto& sr=renderer.sr;
 auto& slot=run->commands[0];auto l=slot.list.Get();
 ComPtr<ID3D12DescriptorHeap> cpu;
 D3D12_DESCRIPTOR_HEAP_DESC descs{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,3};
 GPU(d->CreateDescriptorHeap(&descs,IID_PPV_ARGS(&cpu)));
 auto step=d->GetDescriptorHandleIncrementSize(descs.Type);
 for(UINT i=1;i<=3;i++){
  GPU(slot.alloc->Reset());GPU(l->Reset(slot.alloc.Get(),nullptr));
  if(!sr.create(l))return 10;
  l->SetDescriptorHeaps(1,renderer.heap.GetAddressOf());
  auto h=cpu->GetCPUDescriptorHandleForHeapStart();auto g=renderer.heap->GetGPUDescriptorHandleForHeapStart();g.ptr+=16*step;
  auto barrier=[&](ID3D12Resource* t,D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to){
   D3D12_RESOURCE_BARRIER b{};b.Transition={t,0,from,to};l->ResourceBarrier(1,&b);
  };
  auto u=D3D12_RESOURCE_STATE_UNORDERED_ACCESS,r=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
  for(UINT j=0;j<3;j++){
   auto t=sr.input[j].Get();d->CreateUnorderedAccessView(t,nullptr,nullptr,h);
   float value[4]={j==2?0.f:.5f,.0f,.0f,1.f};
   l->ClearUnorderedAccessViewFloat(g,h,t,value,0,nullptr);
   barrier(t,u,r);g.ptr+=step;h.ptr+=step;
  }
  auto out=renderer.hdr.Get();barrier(out,D3D12_RESOURCE_STATE_COMMON,u);
  sr.config.history=i>1;
  if(!sr.evaluate(l,out))return 11;
  barrier(out,u,D3D12_RESOURCE_STATE_COMMON);
  for(auto& t:sr.input)barrier(t.Get(),r,u);
  GPU(l->Close());ID3D12CommandList* cmds[]={l};q->ExecuteCommandLists(1,cmds);
  GPU(q->Signal(run->sync.second.Get(),i));GPU(run->sync.second->SetEventOnCompletion(i,nullptr));
  GPU(d->GetDeviceRemovedReason());
 }
 std::cout<<"NGX PASS "<<sr.config.w<<"x"<<sr.config.h<<" -> "<<frameWidth<<"x"<<frameHeight<<std::endl;
 }
}catch(...){return 1;}
