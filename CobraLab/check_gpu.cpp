#include <algorithm>
#define NOMINMAX
#define COBRA_FEED_EMBED
#define PATH67_TEST
#include "gpu_runtime.h"
#include "feed_generated/hit67.h"
#include "effect_probe.h"
#include "feed_generated/convert.h"
#include "feed_generated/bake.h"
namespace baseline65 {
#include "feed_generated/bake65.h"
}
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
 // Exercise the real GPU bit comparison including a changed last vertex.
 {
  auto& stream=run->stream;
  if(!stream.checked)return 112;
  stream.count=12291;
  std::vector<std::array<float,4>> pos(24576,{.5f,-.5f,1,3});
  ComPtr<ID3DDeviceContextState> prev;c->SwapDeviceContextState(run->isolated.Get(),&prev);
  c->CSSetConstantBuffers(3,1,run->viewportCB.GetAddressOf());
  c->CSSetUnorderedAccessViews(3,1,run->tri.coords.GetAddressOf(),nullptr);
  auto test=[&](bool compare){
   D3D11_BOX box{0,0,0,UINT(pos.size()*16),1,1};
   c->UpdateSubresource(stream.positions.Get(),0,&box,pos.data(),0,0);
   stream.publish(c.Get(),compare);
   if(!compare)return false;
   // Only the offline test waits for a known result.
   c->Flush();UINT dirty=~0u;
   for(int k=0;k<2000;++k){
    bool same=stream.identical(c.Get(),dirty);
    if(dirty!=~0u)return same;
    Sleep(1);
   }
   throw std::runtime_error("comparison timeout");
  };
  test(false);if(!test(true))return 113;
  pos[12290][3]=3.00001f;if(test(true)||stream.witness!=4097||!test(true))return 114;
  pos[4096][0]=42;if(test(true)||stream.witness!=1366||!test(true))return 115;
  pos[0][3]=1;if(test(true)||!test(true))return 116;
  stream.count=0;c->SwapDeviceContextState(prev.Get(),nullptr);
  puts("PASS exact AS comparison across row boundary, first and last vertex");
 }
 // Empty workload checks state persistence and restoration without gameplay data.
 for(int pass=0;pass<4;++pass){
  auto& m=run->tri;
  m.finish(c.Get(),run->stream.idSource.Get());m.flushBatch(c.Get(),run->stream.idSource.Get());
  ComPtr<ID3D11ComputeShader> cs;
  c->CSGetShader(&cs,nullptr,nullptr);
  if(cs)return 41;
  ComPtr<ID3DDeviceContextState> original;
  c->SwapDeviceContextState(m.bakeState.Get(),&original);
  c->CSGetShader(&cs,nullptr,nullptr);
  ComPtr<ID3D11Buffer> cb;c->CSGetConstantBuffers(1,1,&cb);
  ID3D11UnorderedAccessView* views[4]{};
  c->CSGetUnorderedAccessViews(1,4,views);
  if(cs.Get()!=m.bake.Get()||cb.Get()!=(m.params.enabled?m.params.ring:m.params.original).Get()||views[0]!=m.pixels.Get()||
     views[1]!=m.links.Get()||views[2]!=m.layerPixels.Get()||views[3]!=m.detailPixels.Get())return 42;
  for(auto view:views)view->Release();
  c->SwapDeviceContextState(original.Get(),nullptr);
 }
 puts("Material bindings and caller CS restored across 4 swaps");
 {
  if(identify(digest("28d1c15bc0cffe6390166eb3afc8dd07"),digest("165963de226484b7d442fc1c47784b4d"))!=Phase::alphaBatch||
     identify(digest("d035eea99499b1e15b64d5ffd001c0f3"),digest("20a662416599c976b075a40d4e94c387"))!=Phase::alphaTrail||
     identify(digest("28d1c15bc0cffe6390166eb3afc8dd07"),digest("20a662416599c976b075a40d4e94c387"))!=Phase::other)return 64;
  #include "check_reuse.inl"
 EffectProbe probe;
  probe.tick(100,0);
  if(probe.recording||probe.rows)return 51;
  probe.arm(200,0);probe.tick(550,0);
  if(!probe.recording)return 52;
  probe.observe(c.Get(),84,3,2);
  if(probe.used!=1||probe.rows[0].instances!=3)return 53;
  probe.recording=false;
  probe.tick(600,2);if(probe.recording)return 54;
  probe.tick(700,256);probe.tick(1049,256);if(probe.recording)return 55;
  probe.tick(1050,256);if(!probe.recording||probe.used)return 56;
  probe.recording=false;
  probe.tick(2000,1u<<28);probe.tick(2400,1u<<28);if(!probe.recording)return 57;
  probe.recording=false;probe.tick(60200,0);
  if(probe.until||probe.rows)return 58;
  probe.armBurst(70000,0);probe.tick(70000,0);
  if(!probe.recording)return 59;
  probe.observe(c.Get(),123,1,1);probe.observe(c.Get(),12,2,3);
  if(probe.used!=1||probe.rows[0].count!=12)return 60;
  probe.recording=false;probe.tick(70199,0);if(probe.recording)return 61;
  probe.tick(70200,0);if(!probe.recording)return 62;
  probe.recording=false;probe.tick(82000,0);if(probe.until||probe.burst||probe.rows)return 63;
  puts("PASS burst trigger, draw filter, timing and timeout");
  puts("PASS opt-in light and night-vision probe");
 }
 auto& t=run->sync;
 const UINT N=frameWidth*frameHeight;
 std::vector<UINT> pixels(N);
 // Deterministic packed HDR test pattern, independent of private captures.
 for(UINT i=0;i<N;++i)pixels[i]=(i*2654435761u)&0x77ddf3beu;
 c->UpdateSubresource(run->sky.texture.Get(),0,nullptr,pixels.data(),4*frameWidth,0);
 D3D11_TEXTURE2D_DESC dst{};run->traced.texture->GetDesc(&dst);
 for(auto tex:{run->sky.texture.Get(),run->traced.texture.Get(),run->planet.layer.texture.Get(),run->panels.planetScratch.Get(),run->cones.texture.Get(),run->lights.maps[0].texture.Get()}){
  D3D11_TEXTURE2D_DESC dims{};tex->GetDesc(&dims);
  if(dims.Width!=frameWidth||dims.Height!=frameHeight+UINT(tex==run->planet.layer.texture.Get()))return 8;
 }
 {
  // All terrain, then occlude every sample with a mismatched final normal.
  ComPtr<ID3DDeviceContextState> save;
  c->SwapDeviceContextState(run->isolated.Get(),&save);
  ComPtr<ID3D11ComputeShader> cs;
  GPU(a->CreateComputeShader(groundShader,sizeof(groundShader),nullptr,&cs));
  constexpr UINT side=32;
  std::vector<std::array<float,4>> values(side*side,{.5f,.25f,.125f,1});
  std::vector<std::array<float,4>> zeros(side*side);
  auto makeView=[&](auto& data,DXGI_FORMAT fmt){
   D3D11_TEXTURE2D_DESC t{side,side,1,1,fmt,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
   D3D11_SUBRESOURCE_DATA init{data.data(),side*16,0};
   ComPtr<ID3D11Texture2D> tex;ComPtr<ID3D11ShaderResourceView> view;
   GPU(a->CreateTexture2D(&t,&init,&tex));GPU(a->CreateShaderResourceView(tex.Get(),nullptr,&view));return view;
  };
  auto z=makeView(zeros,DXGI_FORMAT_R32G32B32A32_FLOAT);
  auto v=makeView(values,DXGI_FORMAT_R32G32B32A32_FLOAT);
  auto stencil=makeView(zeros,DXGI_FORMAT_R32G32_UINT);
  D3D11_TEXTURE2D_DESC read{1,1,1,1,DXGI_FORMAT_R16G16B16A16_FLOAT,{1,0},D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ};
  ComPtr<ID3D11Texture2D> result;GPU(a->CreateTexture2D(&read,nullptr,&result));
  for(bool hidden:{false,true}){
   ID3D11ShaderResourceView* inputs[]={z.Get(),v.Get(),hidden?z.Get():v.Get(),v.Get(),stencil.Get(),v.Get()};
   c->CSSetShaderResources(0,6,inputs);c->CSSetShader(cs.Get(),nullptr,0);
   c->CSSetUnorderedAccessViews(0,1,run->planet.out.GetAddressOf(),nullptr);c->Dispatch(1,1,1);
   ID3D11UnorderedAccessView* clear=nullptr;c->CSSetUnorderedAccessViews(0,1,&clear,nullptr);
   D3D11_BOX src{0,side,0,1,side+1,1};
   c->CopySubresourceRegion(result.Get(),0,0,0,0,run->planet.layer.texture.Get(),0,&src);
   D3D11_MAPPED_SUBRESOURCE got;GPU(c->Map(result.Get(),0,D3D11_MAP_READ,0,&got));
   unsigned short expected[]={0x3800,0x3400,0x3000,0x3c00};
   if(hidden)memset(expected,0,sizeof(expected));
   bool ok=!memcmp(got.pData,expected,sizeof(expected));c->Unmap(result.Get(),0);
   if(!ok)return 119;
  }
  c->SwapDeviceContextState(save.Get(),nullptr);
  puts("PASS ground albedo and covered terrain rejection");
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
  if(!run->done)times.start(q.Get(),68);
  times.begin(0,0,48);
  auto& slot=run->commands[times.current];
  GPU(slot.alloc->Reset());auto l=slot.list.Get();GPU(l->Reset(slot.alloc.Get(),nullptr));
  // Real capture data in place of scene shading. Shared resources decay to COMMON.
  for(UINT j=0;j<3;j++)times.stamp(l,j);
  l->CopyResource(run->traced.resource.Get(),run->sky.resource.Get());
  times.stamp(l,3);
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
  if(run->renderer.times.used!=68)return 33;
 // Exercise asynchronous collection and the native reference on the actual device.
 for(bool native:{false,true}){
  auto& probe=run->probe;
  if(!probe.arm(c.Get(),native,68)||probe.arm(c.Get(),native))return 51;
  if(!native)times.start(q.Get(),68);
  for(int j=0;j<800&&probe.target;j++){
   if(!native&&probe.active){
    for(UINT k=1;k<=PipelineProbe::signal;k++)probe.mark(PipelineProbe::Mark(k));
    GPU(c->Signal(t.first.Get(),run->done+1));c->Flush();
    times.current=(run->done/2)%FrameTimes::slots;
    run->retire(times.current);
    times.begin(0,0,48,probe.active->at);
    auto& cmd=run->commands[times.current];auto l=cmd.list.Get();
    GPU(cmd.alloc->Reset());GPU(l->Reset(cmd.alloc.Get(),nullptr));
    for(UINT k=0;k<3;k++)times.stamp(l,k);
    l->CopyResource(run->traced.resource.Get(),run->sky.resource.Get());
    times.stamp(l,3);GPU(l->Close());
    GPU(q->Wait(t.second.Get(),run->done+1));
    ID3D12CommandList* batch=l;q->ExecuteCommandLists(1,&batch);
    GPU(q->Signal(t.second.Get(),run->done+2));run->done+=2;
    times.slot[times.current].ready=run->done;
    GPU(c->Wait(t.first.Get(),run->done));
    probe.mark(PipelineProbe::resume);run->copyHDR(scene.Get());probe.mark(PipelineProbe::hdr);
   }
   probe.boundary(true);c->Flush();
   if(!probe.active)Sleep(1);
  }
  run->drain();
  if(probe.target||probe.count!=68)return 52;
  for(unsigned j=0;j<probe.count;j++){
   auto& row=probe.rows[j];
   if(!native&&row.at!=times.rows[j].qpc)return 54;
   if(!row.hz||row.native!=native||!row.valid||row.gpu[PipelineProbe::end]<row.gpu[0])return 53;
  }
 }
 printf("PASS dual pipeline probes\n");

 for(auto& entry:times.slot)if(entry.ready||entry.pending)return 3;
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
 std::cout<<"PASS 68 submissions, 3 slots, "<<frameWidth<<"x"<<frameHeight<<" HDR bitwise identical. DX11 isolated HDR copy, RTV restored, 64 samples median_ms="<<(elapsed[31]+elapsed[32])/2<<" p95_ms="<<elapsed[60]<<std::endl;
 #include "check_dxr67.inl"
 c->ClearState();c->Flush();
 }
}catch(...){return 1;}

