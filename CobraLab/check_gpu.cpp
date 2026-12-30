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
 // Empty workload checks state persistence and restoration without gameplay data.
 for(int pass=0;pass<4;++pass){
  auto& m=run->tri;
  m.finish(c.Get(),run->stream.idSource.Get());
  ComPtr<ID3D11ComputeShader> cs;
  c->CSGetShader(&cs,nullptr,nullptr);
  if(cs)return 41;
  ComPtr<ID3DDeviceContextState> original;
  c->SwapDeviceContextState(m.bakeState.Get(),&original);
  c->CSGetShader(&cs,nullptr,nullptr);
  ComPtr<ID3D11Buffer> cb;c->CSGetConstantBuffers(1,1,&cb);
  ID3D11UnorderedAccessView* views[4]{};
  c->CSGetUnorderedAccessViews(1,4,views);
  if(cs.Get()!=m.bake.Get()||cb.Get()!=m.params.Get()||views[0]!=m.pixels.Get()||
     views[1]!=m.links.Get()||views[2]!=m.layerPixels.Get()||views[3]!=m.detailPixels.Get())return 42;
  for(auto view:views)view->Release();
  c->SwapDeviceContextState(original.Get(),nullptr);
 }
 puts("Material bindings and caller CS restored across 4 swaps");
 auto& t=run->sync;
 const UINT N=frameWidth*frameHeight;
 std::vector<UINT> pixels(N);
 // Deterministic packed HDR test pattern, independent of private captures.
 for(UINT i=0;i<N;++i)pixels[i]=(i*2654435761u)&0x77ddf3beu;
 c->UpdateSubresource(run->sky.texture.Get(),0,nullptr,pixels.data(),4*frameWidth,0);
 D3D11_TEXTURE2D_DESC dst{};run->traced.texture->GetDesc(&dst);
 for(auto tex:{run->sky.texture.Get(),run->traced.texture.Get(),run->planet.layer.texture.Get(),run->panels.fallbackSky.Get(),run->cones.texture.Get(),run->lights.maps[0].texture.Get()}){
  D3D11_TEXTURE2D_DESC dims{};tex->GetDesc(&dims);
  if(dims.Width!=frameWidth||dims.Height!=frameHeight)return 8;
 }
 dst.MiscFlags=0;dst.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
 ComPtr<ID3D11Texture2D> scene;GPU(a->CreateTexture2D(&dst,nullptr,&scene));
 auto query=[&](D3D11_QUERY type){
  D3D11_QUERY_DESC info{type,0};ComPtr<ID3D11Query> x;GPU(a->CreateQuery(&info,&x));return x;
 };
 auto scope=query(D3D11_QUERY_TIMESTAMP_DISJOINT);
 constexpr int frames=68;
 ComPtr<ID3D11Query> start[frames],stop[frames];
 auto& times=run->renderer.times;
 ComPtr<ID3D11RenderTargetView> target;
 GPU(a->CreateRenderTargetView(scene.Get(),nullptr,&target));
 c->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
 c->Begin(scope.Get());
 for(UINT i=0;i<frames;i++){
  start[i]=query(D3D11_QUERY_TIMESTAMP);stop[i]=query(D3D11_QUERY_TIMESTAMP);
  GPU(c->Signal(t.first.Get(),run->done+1));c->Flush();
  times.current=i%FrameTimes::slots;
  run->retire(times.current);
  auto& slot=run->commands[times.current];
  GPU(slot.alloc->Reset());auto l=slot.list.Get();GPU(l->Reset(slot.alloc.Get(),nullptr));
  // Real capture data in place of scene shading. Shared resources decay to COMMON.
  l->CopyResource(run->traced.resource.Get(),run->sky.resource.Get());
  GPU(l->Close());GPU(q->Wait(t.second.Get(),run->done+1));
  ID3D12CommandList* list=l;q->ExecuteCommandLists(1,&list);
  GPU(q->Signal(t.second.Get(),run->done+2));run->done+=2;
  times.slot[times.current].ready=run->done;
  GPU(c->Wait(t.first.Get(),run->done));
  c->End(start[i].Get());
  run->copyHDR(scene.Get());
  c->End(stop[i].Get());
 }
 ComPtr<ID3D11RenderTargetView> actual;c->OMGetRenderTargets(1,&actual,nullptr);
 if(actual!=target)return 7;
 c->OMSetRenderTargets(0,nullptr,nullptr);
 c->End(scope.Get());c->Flush();run->drain();
 if(times.slot[0].ready||times.slot[1].ready)return 3;
 dst.BindFlags=0;dst.Usage=D3D11_USAGE_STAGING;dst.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 ComPtr<ID3D11Texture2D> read;GPU(a->CreateTexture2D(&dst,nullptr,&read));
 c->CopyResource(read.Get(),scene.Get());
 D3D11_MAPPED_SUBRESOURCE m{};GPU(c->Map(read.Get(),0,D3D11_MAP_READ,0,&m));
 for(UINT y=0;y<frameHeight;y++)if(memcmp(pixels.data()+frameWidth*y,(BYTE*)m.pData+y*m.RowPitch,4*frameWidth))return 4;
 c->Unmap(read.Get(),0);
 D3D11_QUERY_DATA_TIMESTAMP_DISJOINT info{};
 if(c->GetData(scope.Get(),&info,sizeof(info),0)!=S_OK||info.Disjoint||!info.Frequency)return 5;
 std::vector<double> elapsed;
 for(UINT i=4;i<frames;i++){
  UINT64 x,y;
  if(c->GetData(start[i].Get(),&x,sizeof(x),0)!=S_OK||c->GetData(stop[i].Get(),&y,sizeof(y),0)!=S_OK||y<x)return 6;
  elapsed.push_back(1000.*(y-x)/info.Frequency);
 }
 std::sort(elapsed.begin(),elapsed.end());
 std::cout<<"PASS 68 submissions, 2 slots, "<<frameWidth<<"x"<<frameHeight<<" HDR bitwise identical. DX11 isolated HDR copy, RTV restored, 64 samples median_ms="<<(elapsed[31]+elapsed[32])/2<<" p95_ms="<<elapsed[60]<<std::endl;
 c->ClearState();c->Flush();
 }
}catch(...){return 1;}
