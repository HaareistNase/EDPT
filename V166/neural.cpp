#ifndef EDPT_SCALE
#define EDPT_SCALE 1
#endif
#if EDPT_SCALE == 5
#define EDPT_SHADER "neural.bin"
#elif EDPT_SCALE == 4
#define EDPT_SHADER "v96x4.bin"
#elif EDPT_SCALE == 2
#define EDPT_SHADER "v96x2.bin"
#else
#define EDPT_SHADER "v96x1.bin"
#endif
#define NOMINMAX
#include <d3d12.h>
#include <dxgi1_6.h>
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>
#include <fstream>
#include <string>
#include <cassert>
#include <fcntl.h>
#include <io.h>
#include "bridge96.h"
using namespace std;
using U=UINT64;
#define OK(call) do{HRESULT hr=(call);if(FAILED(hr)){fprintf(stderr,"line %d HRESULT %08x\n",__LINE__,hr);return 1;}}while(0)
#include "neural.h"
int main(int argc,char**argv){
 _setmode(_fileno(stdin),_O_BINARY); _setmode(_fileno(stdout),_O_BINARY);
 string tag="Geometry.V1"; UINT mode=2;
 vector<ID3D12Resource*> owned;
 ID3D12Debug* dbg=nullptr;
 if(getenv("EDPT_DEBUG199") && SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg))))dbg->EnableDebugLayer();
 IDXGIFactory4*f;OK(CreateDXGIFactory1(IID_PPV_ARGS(&f)));
 IDXGIAdapter1*a;OK(f->EnumAdapters1(0,&a));
 DXGI_ADAPTER_DESC1 desc;a->GetDesc1(&desc);
 IDXGIAdapter3*ad;OK(a->QueryInterface(IID_PPV_ARGS(&ad)));
 ID3D12Device5*d;OK(D3D12CreateDevice(a,D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&d)));
 D3D12_FEATURE_DATA_D3D12_OPTIONS5 opt{};
 OK(d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5,&opt,sizeof opt));
 fprintf(stderr,"%s mode=%u %ls DXR=%d debug=%d\n",tag.c_str(),mode,desc.Description,opt.RaytracingTier,!!dbg);
 assert(opt.RaytracingTier>=11);
 DXGI_QUERY_VIDEO_MEMORY_INFO before{},after{};
 OK(ad->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&before));
 struct {float x,y,z,s;UINT m,external,infinite,pad;float endpoints[28];float prev[16];} camera={0,0,0,4,mode};
 camera.external=camera.infinite=1;camera.s=300;
 D3D12_COMMAND_QUEUE_DESC qd{};ID3D12CommandQueue*q;
 OK(d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)));
 ID3D12CommandAllocator*alloc;OK(d->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&alloc)));
 ID3D12GraphicsCommandList4*l;OK(d->CreateCommandList(0,qd.Type,alloc,nullptr,IID_PPV_ARGS(&l)));
 ID3D12Fence*fence;OK(d->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
 D3D12_ROOT_PARAMETER params[7]{};
 for(int i=0;i<4;i++){params[i].ParameterType=i==3?D3D12_ROOT_PARAMETER_TYPE_UAV:D3D12_ROOT_PARAMETER_TYPE_SRV;params[i].Descriptor.ShaderRegister=i%3;}
 params[4].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;params[4].Constants={0,0,52};
 params[5].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;params[5].Descriptor.ShaderRegister=3;
 params[6]=params[5];params[6].Descriptor.ShaderRegister=4;
 D3D12_ROOT_SIGNATURE_DESC rd={7,params};
 ID3DBlob*blob;OK(D3D12SerializeRootSignature(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&blob,nullptr));
 ID3D12RootSignature*root;OK(d->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)));
 const char* rr172=getenv("EDPT_WORLD_PASSES");
 ifstream sh(rr172 && !strcmp(rr172,"1")?(getenv("EDPT_SHARED182")?"shared182.bin":"single172.bin"):EDPT_SHADER,ios::binary);vector<char> code((istreambuf_iterator<char>(sh)),{});
 D3D12_COMPUTE_PIPELINE_STATE_DESC pd={root,{code.data(),code.size()}};
 ID3D12PipelineState*pso;OK(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&pso)));
 ID3D12PipelineState* variants202[7]={pso};
 const bool run202=getenv("EDPT_PROFILE202") && rr172 && !strcmp(rr172,"1") && !getenv("EDPT_SHARED182");
 UINT frames203[3]={},rounds203[3]={},last203=3,stable203=0;
 ofstream reports203[3];
 if(run202){
  for(int i=1;i<=6;++i){
   char name[64];sprintf_s(name,"omit202_%d.bin",i);
   ifstream f(name,ios::binary);vector<char> shader((istreambuf_iterator<char>(f)),{});
   auto desc=pd;desc.CS={shader.data(),shader.size()};
   OK(d->CreateComputePipelineState(&desc,IID_PPV_ARGS(&variants202[i])));
  }
  const char* names203[]={"Weltraum","Station","Hangar"};
  for(int i=0;i<3;i++){
   char name[96];sprintf_s(name,"%s203-%s.csv",getenv("EDPT_FAST202")?"Replay":"Effekte",names203[i]);
   reports203[i].open(name);
   if(!reports203[i])return 11;
   reports203[i]<<"round,frame,cells,full,mediumOff,aoOff,shadowOff,diffuseOff,reflectionOff,pathOff"<<endl;
  }
 }
 ID3D12PipelineState* light199=nullptr;
 if(getenv("EDPT_GPU199")){
  ifstream f("lighting199.bin",ios::binary);
  vector<char> shader((istreambuf_iterator<char>(f)),{});
  auto ld=pd;ld.CS={shader.data(),shader.size()};
  OK(d->CreateComputePipelineState(&ld,IID_PPV_ARGS(&light199)));
 }
 ifstream counter("count167.bin",ios::binary);
 vector<char> countCode((istreambuf_iterator<char>(counter)),{});
 pd.CS={countCode.data(),countCode.size()};
 ID3D12PipelineState*countPSO;OK(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&countPSO)));
 constexpr UINT groups167=(3840*2160+31*256-1)/(31*256);
 U totals[4]={};
 auto buffer=[&](const char*name,U size,D3D12_HEAP_TYPE type,D3D12_RESOURCE_STATES state,void*data=nullptr){
  D3D12_HEAP_PROPERTIES hp={type};
  D3D12_RESOURCE_DESC r={D3D12_RESOURCE_DIMENSION_BUFFER,0,size,1,1,1,DXGI_FORMAT_UNKNOWN,{1,0},D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
  if(type==D3D12_HEAP_TYPE_DEFAULT)r.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  ID3D12Resource*b=nullptr;
  if(FAILED(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,state,nullptr,IID_PPV_ARGS(&b))))abort();
  owned.push_back(b); U bytes=d->GetResourceAllocationInfo(0,1,&r).SizeInBytes;totals[type]+=bytes;

  if(data){void*m;if(FAILED(b->Map(0,nullptr,&m)))abort();memcpy(m,data,size);b->Unmap(0,nullptr);}
  return b;
 };
 auto upload=[&](const char*n,U size,void*p){return buffer(n,size,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ,p);};
 constexpr UINT limit=1024,capacity=480*1024*1024;
 auto vb=upload("packed",64*1024*1024,nullptr),ib=upload("decoded",capacity,nullptr);
 auto instances=upload("instances",limit*64,nullptr);
 auto as=D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE;
 auto def=D3D12_HEAP_TYPE_DEFAULT;auto ua=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
 struct Asset{UINT offset;U address;};
 vector<Asset> assets;
 UINT used=0,builds=0,frames=0;
 D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC tl{};
 tl.Inputs.InstanceDescs=instances->GetGPUVirtualAddress();
 tl.Inputs.NumDescs=limit;
 D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO ti{};
 d->GetRaytracingAccelerationStructurePrebuildInfo(&tl.Inputs,&ti);
 tl.DestAccelerationStructureData=buffer("TLAS",ti.ResultDataMaxSizeInBytes,def,as)->GetGPUVirtualAddress();
 auto scratch=buffer("scratch",max<U>(ti.ScratchDataSizeInBytes,64ull<<20),def,ua);
 tl.ScratchAccelerationStructureData=scratch->GetGPUVirtualAddress();
#include "grid.h"
 constexpr UINT N=768*432*EDPT_SCALE*EDPT_SCALE;
 constexpr UINT scale=EDPT_SCALE,O=768*432*scale*scale;
 constexpr UINT bridgeOffset=0;
 fprintf(stderr,"V96 DXR ready\n");
 auto out=buffer("display+linear-history",N*100+(bridgeOffset?O*4:0),def,ua);
 D3D12_QUERY_HEAP_DESC queryDesc={D3D12_QUERY_HEAP_TYPE_TIMESTAMP,24,0};
 ID3D12QueryHeap* ticks;OK(d->CreateQueryHeap(&queryDesc,IID_PPV_ARGS(&ticks)));
 U freq;OK(q->GetTimestampFrequency(&freq));
 constexpr UINT raw165=2560*1440*8;
 auto inspect165=getenv("EDPT_REPLAY_HDR")?buffer("pre RR",raw165,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST):nullptr;
 auto read=buffer("read",N*4+192,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
 fprintf(stderr,"\nDEFAULT/UPLOAD/READBACK=%llu/%llu/%llu\n",totals[1],totals[2],totals[3]);

 auto event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 if(!event)return 2;
 U serial=0;
 bool pendingGrid175=false;
 auto waitGrid175=[&]()->int{
   if(!pendingGrid175)return 0;
   OK(fence->SetEventOnCompletion(serial,event));
   if(WaitForSingleObject(event,5000)!=WAIT_OBJECT_0)return 2;
   pendingGrid175=false;
   OK(d->GetDeviceRemovedReason());return 0;
 };
 auto submit=[&](Bridge73* pub=nullptr,Return167* metadata=nullptr,UINT64 token=0)->int{
   OK(l->Close()); ID3D12CommandList* lists[]={l};
   q->ExecuteCommandLists(1,lists);
   if(pub){
    auto prior=pub->published();
    pub->publish(q);
    if(pub->published()!=prior+1)return 7;
    metadata->ready=2*prior+1;
    metadata->token=token;
    // The D3D11 queue can now wait for this specific texture on the GPU.
    // Keep CPU-side allocator reuse fenced below, independent of the consumer.
    if(fwrite("GPU2",1,4,stdout)!=4||fflush(stdout))return 3;
   }
   OK(q->Signal(fence,++serial));OK(fence->SetEventOnCompletion(serial,event));
   if(WaitForSingleObject(event,5000)!=WAIT_OBJECT_0)return 2;
   pendingGrid175=false;
   OK(d->GetDeviceRemovedReason());return 0;
 };
 D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
 Neural ai;if(ai.init(d,l)||submit())return 2;
 fwrite("RDY1",1,4,stdout);fflush(stdout);
 const char* mode171=getenv("EDPT_WORLD_PASSES");
 const UINT passes171=mode171 && !strcmp(mode171,"1")?1u:mode171 && !strcmp(mode171,"2")?2u:4u;
 UINT samples=0,sequence=0; float previous[28]{};
 Bridge73 bridge; UINT outputMode=0;
 ID3D12Resource* link164=nullptr;HANDLE share164=nullptr;
 bool live173=false,prior199=false;
 const bool ris199=!getenv("EDPT_EXACT199");
 static_assert(180ull*2560*1440<100ull*N);
 constexpr UINT diagBytes178=320*180*36,diagOff178=96*2560*1440;
 static_assert(82*2560*1440<=diagOff178 && diagOff178+diagBytes178<=100*N);
 static_assert(8192+diagBytes178<N*4 && groups167*4<=8192);
 const char* trace178=getenv("EDPT_TRACE178");
 ofstream log178;
 if(trace178){log178.open("GPU178.csv",ios::app);log178.precision(9);}
 unsigned char* mapped103=nullptr;
 Return167* frame167=nullptr;
 bool prepared167=false,reset167=false;
 UINT count;
 while(fread(&count,4,1,stdin)==1){
  // The normal draw appends to the same allocator. Drain before any
  // other command can reuse mapped inputs or reset that allocator.
  if(count && pendingGrid175 && waitGrid175())return 2;
  if(count==0xfffffffcu){
   UINT test;if(fread(&test,4,1,stdin)!=1||mapped103||outputMode)return 4;
   auto handle=OpenFileMappingW(FILE_MAP_WRITE,FALSE,test?LR"(Local\Test203.Buffer)":LR"(Local\EDPT203.Buffer)");
   if(!handle)return 4;
   mapped103=(unsigned char*)MapViewOfFile(handle,FILE_MAP_WRITE,0,0,796+64+bytes16+8+2097152+4+8388608);
   CloseHandle(handle);
   if(!mapped103)return 4;
   D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
   D3D12_RESOURCE_DESC tex{};tex.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
   tex.Width=15360;tex.Height=3780;tex.DepthOrArraySize=tex.MipLevels=tex.SampleDesc.Count=1;
   tex.Format=DXGI_FORMAT_R8G8B8A8_UINT;tex.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET|D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS|D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS;
   if(SUCCEEDED(d->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_SHARED,&tex,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&link164)))){
    if(FAILED(d->CreateSharedHandle(link164,nullptr,GENERIC_ALL,nullptr,&share164))){
     link164->Release();link164=nullptr;
    }
   }
   live173=!test || getenv("EDPT_LIVE_TAGS198");
   frame167=reinterpret_cast<Return167*>(mapped103+792);
   if(!bridge.init(d,desc.AdapterLuid,3840,2160,test!=0,frame167))return 4;
   DWORD info164[]={GetCurrentProcessId(),HandleToULong(share164)};
   memcpy(mapped103+796+64+bytes16,info164,8);
   fwrite("MAP1",1,4,stdout);fflush(stdout);continue;
  }
  if(count==0xfffffffdu){
   // Private one-shot readback of the just-rendered internal image.
   if(!frames)return 4;
   OK(alloc->Reset());OK(l->Reset(alloc,nullptr));
   barrier={};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
   barrier.Transition={out,0,ua,D3D12_RESOURCE_STATE_COPY_SOURCE};
   l->ResourceBarrier(1,&barrier);l->CopyBufferRegion(read,0,out,0,N*4);
   swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);l->ResourceBarrier(1,&barrier);
   if(submit())return 2;
   void* ptr;OK(read->Map(0,nullptr,&ptr));
   auto written=fwrite(ptr,4,N,stdout);read->Unmap(0,nullptr);
   if(written!=N||fflush(stdout))return 3;
   continue;
  }
  if(count==0xfffffffbu){
   if(!mapped103||!builds||fread(camera.endpoints,1,64,stdin)!=64)return 4;
   OK(alloc->Reset());OK(l->Reset(alloc,nullptr));
   barrier={};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
   camera.m=0;
   reset167=tl.Inputs.NumDescs!=sceneCount199;
   l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,10);
#include "buildgrid.h"
   l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,11);
   l->ResolveQueryData(ticks,D3D12_QUERY_TYPE_TIMESTAMP,10,6,read,N*4+80);
   prepared167=active16;
   if(active16 && passes171==1){
    // Same direct queue guarantees build -> trace. The light upload is in
    // the disjoint range after bytes16. The final fence covers both lists.
    OK(l->Close());ID3D12CommandList* gridLists[]={l};
    q->ExecuteCommandLists(1,gridLists);
    OK(q->Signal(fence,++serial));pendingGrid175=true;
   }else if(submit())return 2;
   continue;
  }
  if(count) samples=sequence=0;
  // Private subprocess command. 1 = live V73, 2 = isolated test with CPU mirror.
  if(count==0xfffffffeu){
   if(outputMode || fread(&outputMode,4,1,stdin)!=1 || outputMode<1 || outputMode>3)return 4;
   if(!bridge.init(d,desc.AdapterLuid,768*scale,432*scale,outputMode!=1)){
     fwrite("BUSY",1,4,stdout);fflush(stdout);return 5;
   }
   fwrite("V73!",1,4,stdout);fflush(stdout);continue;
  }
  if(count==0xffffffffu){
   UINT bytes;
   if(fread(&bytes,4,1,stdin)!=1||bytes<4096||bytes>480000000)return 4;
   void* dst;OK(ib->Map(0,nullptr,&dst));
   size_t got=fread(dst,1,bytes,stdin);ib->Unmap(0,nullptr);
   if(got!=bytes)return 4;
   fwrite("VTX1",1,4,stdout);fflush(stdout);continue;
  }
  if(!pendingGrid175){OK(alloc->Reset());}
  OK(l->Reset(alloc,nullptr));
  barrier={};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
  if(count){
   if(count>limit)return 4;
   void* zero;OK(ib->Map(0,nullptr,&zero));memset(zero,0,4096);ib->Unmap(0,nullptr);
   UINT fresh;
   if(fread(&fresh,4,1,stdin)!=1||fresh>count)return 4;
   for(UINT j=0;j<fresh;j++){
    UINT len;
    if(fread(&len,4,1,stdin)!=1||len<32||len>64*1024*1024-used)return 4;
    vector<unsigned char> data(len);
    if(fread(data.data(),1,len,stdin)!=len)return 4;
    UINT nv,ni;memcpy(&nv,data.data(),4);memcpy(&ni,data.data()+4,4);
    if(!nv||!ni||ni%3||8ull+12ull*nv+4ull*ni!=len)return 4;
    void* ptr;OK(vb->Map(0,nullptr,&ptr));memcpy((char*)ptr+used,data.data(),len);vb->Unmap(0,nullptr);
    U start=vb->GetGPUVirtualAddress()+used+8;
    D3D12_RAYTRACING_GEOMETRY_DESC g{};g.Flags=D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
    g.Triangles={0,DXGI_FORMAT_R32_UINT,DXGI_FORMAT_R32G32B32_FLOAT,ni,nv,start+nv*12,{start,12}};
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC bl{};
    bl.Inputs.Type=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
    bl.Inputs.NumDescs=1;bl.Inputs.pGeometryDescs=&g;
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO bi{};
    d->GetRaytracingAccelerationStructurePrebuildInfo(&bl.Inputs,&bi);
    if(bi.ScratchDataSizeInBytes>scratch->GetDesc().Width)return 5;
    bl.DestAccelerationStructureData=buffer("BLAS",bi.ResultDataMaxSizeInBytes,def,as)->GetGPUVirtualAddress();
    bl.ScratchAccelerationStructureData=tl.ScratchAccelerationStructureData;
    l->BuildRaytracingAccelerationStructure(&bl,0,nullptr);l->ResourceBarrier(1,&barrier);
    assets.push_back({used,bl.DestAccelerationStructureData});
    used+=len;
   }
   vector<D3D12_RAYTRACING_INSTANCE_DESC> descs(count);
   for(auto &e:descs){
    UINT slot;
    if(fread(&slot,4,1,stdin)!=1||slot>=assets.size())return 4;
    auto mesh=assets[slot];e.InstanceID=mesh.offset/4;e.InstanceMask=255;
    e.AccelerationStructure=mesh.address;
    for(int axis=0;axis<3;axis++)e.Transform[axis][axis]=1;
   }
   void* ptr;OK(instances->Map(0,nullptr,&ptr));memcpy(ptr,descs.data(),64*count);instances->Unmap(0,nullptr);
   tl.Inputs.NumDescs=count;
   l->BuildRaytracingAccelerationStructure(&tl,0,nullptr);l->ResourceBarrier(1,&barrier);
   if(submit())return 2;
   UINT stats[]={UINT(assets.size()),++builds,count,fresh};
   fwrite(stats,4,4,stdout);fflush(stdout);
   continue;
  }
  if(!builds||fread(camera.endpoints,1,112,stdin)!=112)return 3;
  // A camera move keeps valid surfaces. Lights and uploads invalidate all history.
  bool moving=memcmp(previous,camera.endpoints,64)!=0;
  // Sunlight changes continuously. Bound history on small shifts and drop it on large ones.
  float change=0;
  for(int j=16;j<24;j++){
    float a=previous[j],b=camera.endpoints[j];
    change=max(change,abs(a-b)/(j>=20 && j<=22 ? max(1.f,max(abs(a),abs(b))) : 1.f));
  }
  if(change>.16f || memcmp(previous+24,camera.endpoints+24,16)!=0)sequence=0;
  if(moving && !(UINT(camera.endpoints[27]) & 8388608u))sequence=0;
  memcpy(camera.prev,previous,64);
  camera.m=((frames&1u)<<1)|(moving?4u:0u)|(change>.0002f?16u:0u);
  if(memcmp(previous,camera.endpoints,sizeof previous)!=0) samples=0;
  memcpy(previous,camera.endpoints,sizeof previous);
  camera.pad=sequence; if(sequence<16777215u)++sequence;
  if(samples<16777215u) ++samples;
  frames++;
  bool active16=prepared167;
  unsigned long long req178=0;
  if(active16)memcpy(&req178,mapped103,8);
  prepared167=false;
  UINT constants199[4]={},scene203=0;
  if(active16){
   if(reset167)camera.pad=0;
   // Geometry submission overlaps Python light fitting. Only upload the
   // finished light packet here, using the same frame and camera.
   auto packet=mapped103+796+64+bytes16+8+2097152;
   UINT size;memcpy(&size,packet,4);if(size<61216||size>8388608)return 7;
   UINT marker199;memcpy(&marker199,packet+4,4);
   if(marker199>=0xF2030000 && marker199<=0xF2030002)scene203=marker199-0xF2030000;
   if(marker199==0xF1990001 || (marker199>=0xF2030000 && marker199<=0xF2030002)){
    if(!light199 || passes171!=1 || size<61216+691208)return 7;
    memcpy(constants199+2,packet+4+size-8,8);
    UINT words203=constants199[2]&0x7fffffffu;
    if((constants199[2]>262144 && constants199[2]!=(0x80000000u|259200u)) || size<61216+691208+4*words203)return 7;
    constants199[1]=bytes16+size-691208-4*words203;
    camera.m|=4194304;
   }
   void* ptr;OK(surfaceUpload->Map(0,nullptr,&ptr));
   memcpy((BYTE*)ptr+bytes16,packet+4,size);surfaceUpload->Unmap(0,nullptr);
   D3D12_RESOURCE_BARRIER cp{};cp.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
   cp.Transition={surfaceGPU,0,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST};
   l->ResourceBarrier(1,&cp);l->CopyBufferRegion(surfaceGPU,bytes16,surfaceUpload,bytes16,size);
   swap(cp.Transition.StateBefore,cp.Transition.StateAfter);l->ResourceBarrier(1,&cp);
  }else if(tl.Inputs.NumDescs==sceneCount199){
   camera.pad=0;tl.Inputs.NumDescs=33;
   l->BuildRaytracingAccelerationStructure(&tl,0,nullptr);l->ResourceBarrier(1,&barrier);
  }
  // Four jittered samples of the same captured scene. Only the first has camera motion.
  if(active16)camera.m|=256;
  if(active16 && dense192)camera.m|=262144;
  if(active16 && adaptive193)camera.m|=524288;
  if(active16 && passes171==1){camera.m|=512;if(getenv("EDPT_TEST176"))camera.m|=4096;}
  bool di199=ris199 && active16 && passes171==1;
  if(active16 && !getenv("EDPT_FINE199"))camera.m|=16777216;
  if(di199 && !getenv("EDPT_NO_BLOCKER203"))camera.m|=134217728;
  if(di199 && !getenv("EDPT_FULL_LAMPS200"))camera.m|=33554432;
  static bool prior204=false;
  bool active204=di199 && constants199[1];
  if(active204){
   if(getenv("EDPT_DI204"))camera.m|=0x10000000u;
   if(getenv("EDPT_BUDGET204"))camera.m|=0x80000000u;
   if(getenv("EDPT_CB204"))camera.m|=0x20000000u;
   if(getenv("EDPT_SLICES204"))camera.m|=0x40000000u;
  }
  if(di199)camera.m|=1048576|((prior199 && (!active204 || prior204))?2097152:0);
  prior204=active204;
  prior199=di199;
  if(constants199[1]){
   l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,0);
   l->SetPipelineState(light199);l->SetComputeRootSignature(root);
   l->SetComputeRootShaderResourceView(5,surfaceGPU->GetGPUVirtualAddress());
   l->SetComputeRootUnorderedAccessView(3,out->GetGPUVirtualAddress());
   for(UINT stage=0;stage<(camera.m&0x40000000u?7u:6u);++stage){
    constants199[0]=stage;l->SetComputeRoot32BitConstants(4,4,constants199,0);
    UINT groups=stage==6?21:stage==0?70:stage==4?1:stage==5?5:((constants199[2]&0x7fffffffu)+255)/256;
    if(groups)l->Dispatch(groups,1,1);
    l->ResourceBarrier(1,&barrier);
   }
  }
  bool profile202=false;
  auto& report202=reports203[scene203];
  auto& round202=rounds203[scene203];
  auto& active202=frames203[scene203];
  if(!active16 || last203!=scene203)stable203=0;
  last203=scene203;
  if(run202 && active16 && constants199[1] && round202<14){
   ++active202;++stable203;
   profile202=getenv("EDPT_FAST202")?active202>2:(stable203>=24 && (stable203-24)%8==0);
  }
  UINT passes165=active16?passes171:1;
  for(UINT sample165=0;sample165<passes165;sample165++){
   if(sample165){
    camera.m|=32768;
    memcpy(camera.prev,camera.endpoints,64);camera.m&=~4u;
    camera.pad=sequence++;
   }
  l->SetPipelineState(pso);l->SetComputeRootSignature(root);
  l->SetComputeRootShaderResourceView(0,tl.DestAccelerationStructureData);
  l->SetComputeRootShaderResourceView(1,vb->GetGPUVirtualAddress());
  l->SetComputeRootShaderResourceView(2,ib->GetGPUVirtualAddress());
  l->SetComputeRootShaderResourceView(5,surfaceGPU->GetGPUVirtualAddress());
  l->SetComputeRootShaderResourceView(6,dense192 && active16 ? va16+U(nv16)*72 : surfaceGPU->GetGPUVirtualAddress());
  l->SetComputeRootUnorderedAccessView(3,out->GetGPUVirtualAddress());
  l->SetComputeRoot32BitConstants(4,52,&camera,0);
  if(profile202){
   // Identical TLAS, jitter, seeds and previous reservoir. The next dispatch
   // overwrites this frame's outputs, with an explicit UAV dependency.
   l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,16);
   for(UINT i=0;i<7;i++){
    UINT id=(round202+(round202<7?i:6*i))%7;
    l->SetPipelineState(variants202[id]);
    l->Dispatch(320,180,1);
    l->ResourceBarrier(1,&barrier);
    l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,17+i);
   }
   l->ResolveQueryData(ticks,D3D12_QUERY_TYPE_TIMESTAMP,16,8,read,N*4+128);
   l->SetPipelineState(pso);
  }
  if(!sample165 && !constants199[1])l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,0);
  l->Dispatch(320,180,1);
  l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,2*sample165+1);
  if(ai.eval(l,out,camera.endpoints,camera.pad,sample165+1==passes165))return 5;
  l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,2*sample165+2);
  }
  camera.m|=32;
  if(live173 && passes171==1 && active16)camera.m|=1024;
  l->SetPipelineState(pso);l->SetComputeRootSignature(root);
  l->SetComputeRootShaderResourceView(0,tl.DestAccelerationStructureData);
  l->SetComputeRootShaderResourceView(1,vb->GetGPUVirtualAddress());
  l->SetComputeRootShaderResourceView(2,ib->GetGPUVirtualAddress());
  l->SetComputeRootShaderResourceView(5,surfaceGPU->GetGPUVirtualAddress());
  l->SetComputeRootShaderResourceView(6,dense192 && active16 ? va16+U(nv16)*72 : surfaceGPU->GetGPUVirtualAddress());
  l->SetComputeRootUnorderedAccessView(3,out->GetGPUVirtualAddress());
  l->SetComputeRoot32BitConstants(4,52,&camera,0);
  l->Dispatch(480,270,1);
  if(mapped103){
   l->ResourceBarrier(1,&barrier);
   l->SetPipelineState(countPSO);l->Dispatch(groups167,1,1);
  }
  UINT finalTick=2*passes165+1;
  l->EndQuery(ticks,D3D12_QUERY_TYPE_TIMESTAMP,finalTick);
  l->ResolveQueryData(ticks,D3D12_QUERY_TYPE_TIMESTAMP,0,finalTick+1,read,N*4);l->ResourceBarrier(1,&barrier);
  barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;barrier.Transition={out,0,ua,D3D12_RESOURCE_STATE_COPY_SOURCE};
  l->ResourceBarrier(1,&barrier);if(mapped103){
   l->CopyBufferRegion(read,0,out,O*4,groups167*4);
   if(active16 && trace178)l->CopyBufferRegion(read,8192,out,diagOff178,diagBytes178);
   if(!bridge.available(*frame167,event))return 7;
   bridge.record(l,out,bridgeOffset,true);
  }else if(outputMode==0||outputMode==2)l->CopyBufferRegion(read,0,out,bridgeOffset,O*4);
  if(inspect165&&frames==4)l->CopyBufferRegion(inspect165,0,out,16*2560*1440,raw165);
  if(outputMode)bridge.record(l,out,bridgeOffset);
  swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);l->ResourceBarrier(1,&barrier);

  UINT64 token=0;if(mapped103)memcpy(&token,mapped103,8);
  if(submit(mapped103?&bridge:nullptr,frame167,token))return 2;
  if(inspect165&&frames==4){
   void* ptr;OK(inspect165->Map(0,nullptr,&ptr));
   auto f=fopen("beforeRR.raw","wb");if(f){fwrite(ptr,1,raw165,f);fclose(f);}
   inspect165->Unmap(0,nullptr);
  }
  if(outputMode)bridge.publish(q);
  void*m; OK(read->Map(0,nullptr,&m));
  if(mapped103){
   if(active16 && trace178 && log178){
    const float* diag=(const float*)((char*)m+8192);
    // Luminance means for the marked ribs, cockpit, and the complete frame.
    double sums[3][9]={};int sizes[3]={};
    for(int y=0;y<180;y++)for(int x=0;x<320;x++){
     bool ribs=x>=182 && x<192 && y>=119 && y<126;
     for(int zone=ribs?0:(y>=110?1:2);zone<3;zone++){
      ++sizes[zone];
      for(int k=0;k<9;k++){
       float value=diag[(y*320+x)*9+k];
       if(isfinite(value))sums[zone][k]+=value;
      }
     }
    }
    log178<<trace178<<','<<req178<<','<<passes165<<','<<camera.pad;
    for(int z=0;z<3;z++)for(int j=0;j<9;j++)
     log178<<','<<sums[z][j]/sizes[z]/(j==8?1:passes165);
    log178<<endl;
   }
   UINT hit=0,worldCount=0;
   for(UINT i=0;i<groups167;++i){
    UINT v=static_cast<UINT*>(m)[i];
    worldCount+=v>>16;hit|=(v&65535)!=0;
   }
   hit|=min(UINT(O),worldCount*31u)<<1;
   fwrite(&hit,4,1,stdout);
  }
  size_t written=(mapped103||outputMode==1||outputMode==3)?O:fwrite(m,4,O,stdout);
  U* ts=(U*)((char*)m+N*4);double ms=1000.0*(ts[finalTick]-ts[0])/freq;
  if(profile202){
   double times202[7]={};
   for(UINT i=0;i<7;++i)times202[(round202+(round202<7?i:6*i))%7]=1000.*(ts[17+i]-ts[16+i])/freq;
   report202<<round202<<","<<active202<<","<<geom.Triangles.IndexCount/6;
   for(double val:times202)report202<<","<<val;
   report202<<endl;++round202;
  }
  if(fwrite(&ms,8,1,stdout)!=1||fwrite(&samples,4,1,stdout)!=1)return 3;
  if(mapped103){
   double parts[4]={active16?1000.*(ts[11]-ts[10])/freq:0.,0.,0.,1000.*(ts[finalTick]-ts[finalTick-1])/freq};
   for(UINT i=0;i<2*passes165;i++)parts[1+(i&1)]+=1000.*(ts[i+1]-ts[i])/freq;
   if(fwrite(parts,8,4,stdout)!=4)return 3;
   double detail188[9]={};
   if(active16){
    UINT ids[]={10,12,13,14,15,11};
    for(int j=0;j<5;j++)detail188[j]=1000.*(ts[ids[j+1]]-ts[ids[j]])/freq;
    detail188[4+action188]=1.;
    detail188[8]=geom.Triangles.IndexCount/6;
   }
   if(fwrite(detail188,8,9,stdout)!=9)return 3;
  }
  if(outputMode){
    UINT64 progress[2]={bridge.published(),bridge.acknowledged()};
    if(fwrite(progress,8,2,stdout)!=2)return 3;
  }
  read->Unmap(0,nullptr);
  if(written!=O||fflush(stdout))return 3;
 }
 fprintf(stderr,"V199 tiled=%d partial=%u built=%llu total=%llu\n",int(tiled199),partial199,built199,U(worldFrames)*blocks199);
 fprintf(stderr,"V16 world frames=%u\n",worldFrames);
 fprintf(stderr,"closed frames=%u BLAS=%zu TLAS=%u\n",frames,assets.size(),builds);
 if(waitGrid175())return 2;
 countPSO->Release();ai.close(d);ticks->Release();CloseHandle(event);
 l->Release();alloc->Release();fence->Release();q->Release();
 for(auto b:owned)b->Release();
 for(int i=1;i<=6;i++)if(variants202[i])variants202[i]->Release();
 pso->Release();root->Release();blob->Release();ad->Release();a->Release();f->Release();d->Release();if(dbg)dbg->Release();
}
