#pragma once
#include <d3d11_1.h>
#include <wrl/client.h>
#include <array>
#include <vector>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
namespace cobra_input {
using Microsoft::WRL::ComPtr;
struct Vertex {float p[3];};
struct Instance {float matrix[12];uint32_t model,attribute;};
// A retained view describes a binding, not a byte snapshot of mutable textures.
// Keep the full PS binding range, including sparse/high slots and array views.
struct MaterialBindings {
 std::array<ComPtr<ID3D11ShaderResourceView>,D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT> views{};
 std::array<ComPtr<ID3D11SamplerState>,D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT> samplers{};
 void snapshot(ID3D11DeviceContext* ctx) noexcept {
  ID3D11ShaderResourceView* srv[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};
  ID3D11SamplerState* state[D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT]{};
  ctx->PSGetShaderResources(0,UINT(views.size()),srv);
  ctx->PSGetSamplers(0,UINT(samplers.size()),state);
  for(size_t i=0;i<views.size();i++)views[i].Attach(srv[i]);
  for(size_t i=0;i<samplers.size();i++)samplers[i].Attach(state[i]);
 }
 bool matches(const MaterialBindings& other)const noexcept{
  for(size_t i=0;i<views.size();i++)if(views[i].Get()!=other.views[i].Get())return false;
  for(size_t i=0;i<samplers.size();i++)if(samplers[i].Get()!=other.samplers[i].Get())return false;
  return true;
 }
};
struct Mesh {
 MaterialBindings material;
 uint64_t frame=0,vs=0,ps=0;
 std::vector<Vertex> vertices;
 std::vector<uint32_t> indices;
 std::vector<Instance> instances;
 std::vector<unsigned char> packed;
 float projection[16]{},origin[3]{};
};
template<class T> T get(const BYTE* p){T v;memcpy(&v,p,sizeof v);return v;}
inline bool unpack(const BYTE* p,Vertex& out){
 uint32_t a=get<uint32_t>(p),b=get<uint32_t>(p+4),m=p[11]&127;
 if(m==64){
  double k=get<float>((const BYTE*)"\x80\x00\x80\x37");
  double scale=std::exp2((b>>16)*k*16)-1;
  for(int j=0;j<3;j++)out.p[j]=float((get<uint16_t>(p+2*j)*k*2-1)*scale);
 }else{
  if(m>19)return false;
  uint32_t xyz[]={a&2097151,(a>>21)|((b&1023)<<11),(b>>10)&2097151};
  for(int j=0;j<3;j++)out.p[j]=float(double(xyz[j])/((1u<<(20-m))-1)-(1u<<m));
 }
 return true;
}
inline bool pose(const BYTE* p,const float* origin,Instance& inst){
 float scale=get<float>(p+4);
 if(get<UINT>(p)||!std::isfinite(scale)||!scale)return false;
 double q[4],norm=0;
 for(int k=0;k<4;k++){
  q[k]=get<uint16_t>(p+8+2*k)*double(get<float>((const BYTE*)"\x00\x01\x00\x38"))-1;
  norm+=q[k]*q[k];
 }
 if(std::abs(norm-1)>.002)return false;
 for(int r=0;r<3;r++){
  for(int c=0;c<3;c++){
   double cross=r==c?0:((r+1)%3==c?-1:1)*q[3-r-c];
   inst.matrix[4*r+c]=float(scale*((r==c?2*q[3]*q[3]-1:0)+2*q[r]*q[c]+2*q[3]*cross));
  }
  inst.matrix[4*r+3]=get<float>(p+16+4*r)-origin[r];
 }
 for(float x:inst.matrix)if(!std::isfinite(x))return false;
 return true;
}
struct Queue {
 static constexpr uint64_t shader=0x375ae7c20c37ced4ull;
 static constexpr uint64_t shader293=0x8c40a543abe88d40ull;
 static constexpr uint64_t depthBias=0x4b621c3d293a069cull;
 static constexpr uint64_t gate6=0x56d0bd460ce63f9eull,gate1=0x08833a899c67111cull,gate5=0xf7b16c89f0d913d5ull;
 static bool recognized(uint64_t vs) noexcept {
  switch(vs){
   case shader:case shader293:
   case 0x4b621c3d293a069cull:case 0x56d0bd460ce63f9eull:case 0x08833a899c67111cull:case 0xf7b16c89f0d913d5ull:
   // Rigid POSITION dataflow checked against 2778 and a899 in verify_positions.py.
   case 0x01bc4d64051efdefull:case 0xa0857bbd1d4191aaull:
   case 0x1393c4a69e90b3f7ull:case 0xd82ff0374080640dull:
   case 0xfabc4c3582ecc7d8ull:
   case 0x2778ca603b194db9ull:case 0xa89938ef767c26beull:
   case 0xb2652ac486875e77ull:case 0xb38fe3c0db06e947ull:return true;
   default:return false;
  }
 }
 struct Slot {
  MaterialBindings material;
  ComPtr<ID3D11Buffer> buf[6],cached[6];
  UINT offset[6]{},allocated[6]{};
  ID3D11Buffer* staging(int i){return cached[i]?cached[i].Get():buf[i].Get();}
  ComPtr<ID3D11Query> ready;
  UINT flagFirst=0;
  UINT bytes[6]{},cf=0,indexSize=0;
  uint64_t frame=0,vs=0,ps=0;
 };
 // Device-local immutable resources cannot be updated in place. Holding
 // the source COM object prevents pointer reuse. Dynamic data is never cached.
 struct Entry {ComPtr<ID3D11Buffer> source,copy;UINT bytes=0;uint64_t used=0;};
 std::array<Entry,96> cache{};
 uint64_t cacheBytes=0,stamp=0,hits=0,copied=0;
 static constexpr uint64_t capacity=128ull*1024*1024;
 bool reuse(ID3D11DeviceContext* ctx,ID3D11Device* dev,ID3D11Buffer* src,
            const D3D11_BUFFER_DESC& desc,ComPtr<ID3D11Buffer>& out) noexcept {
  if(desc.Usage!=D3D11_USAGE_IMMUTABLE||desc.ByteWidth>capacity/2)return false;
  for(auto& e:cache)if(e.source.Get()==src){
   e.used=++stamp;out=e.copy;++hits;return true;
  }
  auto oldest=[&](){return std::min_element(cache.begin(),cache.end(),[](auto& a,auto& b){
   return a.used<b.used;});};
  while(cacheBytes+desc.ByteWidth>capacity){
   Entry* victim=nullptr;
   for(auto& e:cache)if(e.source&&(!victim||victim->used>e.used))victim=&e;
   if(!victim)return false;
   cacheBytes-=victim->bytes;*victim={};
  }
  auto& e=*oldest();
  D3D11_BUFFER_DESC d{};d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.ByteWidth=desc.ByteWidth;
  if(FAILED(dev->CreateBuffer(&d,nullptr,out.ReleaseAndGetAddressOf())))return false;
  ctx->CopyResource(out.Get(),src);copied+=d.ByteWidth;
  cacheBytes-=e.bytes;e.source=src;e.copy=out;e.bytes=d.ByteWidth;e.used=++stamp;cacheBytes+=e.bytes;
  return true;
 }
 std::array<Slot,16> ring{};
 ComPtr<ID3D11DeviceContext> owner;
 UINT head=0,size=0;
 uint64_t pressure=0,rejected=0;
 bool push(ID3D11DeviceContext* ctx,uint64_t frame,uint64_t vs,uint64_t ps,
           UINT count,UINT instances,UINT start,INT base,UINT first) noexcept {
  if(!recognized(vs)||!ctx||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return false;
  if(size==ring.size()){++pressure;return false;}
  if(!count||count%3||!instances||base<0||(owner&&owner.Get()!=ctx))return false;
  D3D11_PRIMITIVE_TOPOLOGY topology;ctx->IAGetPrimitiveTopology(&topology);
  if(topology!=D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST)return false;
  ID3D11Buffer* raw[2]{};UINT stride[2]{},off[2]{};
  ctx->IAGetVertexBuffers(0,2,raw,stride,off);
  ComPtr<ID3D11Buffer> src[6];src[0].Attach(raw[0]);src[1].Attach(raw[1]);
  if(!src[0]||!src[1]||stride[0]!=8||stride[1]!=40)return false;
  DXGI_FORMAT fmt;UINT io;ctx->IAGetIndexBuffer(&src[2],&fmt,&io);
  UINT step=fmt==DXGI_FORMAT_R16_UINT?2:fmt==DXGI_FORMAT_R32_UINT?4:0;
  if(!src[2]||!step)return false;
  UINT cf=0,cc=4096;ComPtr<ID3D11DeviceContext1> c1;
  if(SUCCEEDED(ctx->QueryInterface(IID_PPV_ARGS(&c1))))c1->VSGetConstantBuffers1(1,1,&src[3],&cf,&cc);
  else ctx->VSGetConstantBuffers(1,1,&src[3]);
  ComPtr<ID3D11ShaderResourceView> srv;ctx->VSGetShaderResources(33,1,&srv);
  if(!src[3]||cc<275||!srv)return false;
  D3D11_SHADER_RESOURCE_VIEW_DESC vd{};srv->GetDesc(&vd);
  if(vd.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER)return false;
  ComPtr<ID3D11Resource> res;srv->GetResource(&res);if(FAILED(res.As(&src[4])))return false;
  const int resources=(vs==gate1||vs==gate5||vs==depthBias||vs==gate6)?6:5;
  UINT flagFirst=0,flagCount=4096;
  if(resources==6){
   if(c1)c1->VSGetConstantBuffers1(2,1,&src[5],&flagFirst,&flagCount);
   else ctx->VSGetConstantBuffers(2,1,&src[5]);
   if(!src[5]||flagCount<(vs==depthBias?2u:vs==gate1?3u:7u))return false;
  }
  D3D11_BUFFER_DESC desc[6];for(int i=0;i<resources;i++)src[i]->GetDesc(&desc[i]);
  if(desc[4].StructureByteStride!=336||16ull*cf+4400>desc[3].ByteWidth)return false;
  uint64_t pos[]={off[0]+8ull*first,off[1]+40ull*base,io+uint64_t(step)*start,0,336ull*vd.Buffer.FirstElement,0};
  if(pos[1]>=desc[1].ByteWidth)return false;
  uint64_t n[]={8ull*instances,40ull*(std::min)(65536ull,(desc[1].ByteWidth-pos[1])/40ull),
    uint64_t(step)*count,desc[3].ByteWidth,336ull*vd.Buffer.NumElements,resources==6?desc[5].ByteWidth:0};
  if(resources==6&&16ull*flagFirst+(vs==depthBias?32:vs==gate1?48:112)>n[5])return false;
  uint64_t total=0;
  for(int i=0;i<resources;i++)if(!n[i]||pos[i]+n[i]>desc[i].ByteWidth||(total+=n[i])>8*1024*1024)return false;
  auto& slot=ring[(head+size)%ring.size()];
  ComPtr<ID3D11Device> dev;ctx->GetDevice(&dev);
  if(!slot.ready){D3D11_QUERY_DESC query{D3D11_QUERY_EVENT,0};if(FAILED(dev->CreateQuery(&query,&slot.ready)))return false;}
  owner=ctx;
  for(int i=0;i<resources;i++){
   slot.cached[i].Reset();slot.offset[i]=0;slot.bytes[i]=UINT(n[i]);
   if((i==1||i==2)&&reuse(ctx,dev.Get(),src[i].Get(),desc[i],slot.cached[i])){
    slot.offset[i]=UINT(pos[i]);continue;
   }
   if(!slot.buf[i]||slot.allocated[i]!=n[i]){
    D3D11_BUFFER_DESC d{};d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.ByteWidth=UINT(n[i]);
    if(FAILED(dev->CreateBuffer(&d,nullptr,slot.buf[i].ReleaseAndGetAddressOf())))return false;
    slot.allocated[i]=d.ByteWidth;
   }
  }
  for(int i=0;i<resources;i++){
   if(slot.cached[i])continue;
   copied+=n[i];
   D3D11_BOX region{UINT(pos[i]),0,0,UINT(pos[i]+n[i]),1,1};
   if(n[i]==desc[i].ByteWidth)ctx->CopyResource(slot.buf[i].Get(),src[i].Get());
   else ctx->CopySubresourceRegion(slot.buf[i].Get(),0,0,0,0,src[i].Get(),0,&region);
  }
  slot.bytes[5]=UINT(n[5]);slot.flagFirst=flagFirst;
  slot.material.snapshot(ctx);
  ctx->End(slot.ready.Get());slot.cf=cf;slot.frame=frame;slot.indexSize=step;slot.vs=vs;slot.ps=ps;++size;
  return true;
 }
 // 0 pending/empty, 1 complete, -1 rejected. No Flush or blocking Map.
 int poll(Mesh& dst) noexcept {
  if(!size)return 0;
  auto& s=ring[head];
  HRESULT status=owner->GetData(s.ready.Get(),nullptr,0,D3D11_ASYNC_GETDATA_DONOTFLUSH);
  if(status==S_FALSE)return 0;
  auto pop=[&](int result){head=(head+1)%ring.size();--size;if(result<0)++rejected;return result;};
  if(FAILED(status))return pop(-1);
  struct Maps{
   ID3D11DeviceContext* ctx;Slot& s;const BYTE* ptr[6]{};
   ~Maps(){for(int i=0;i<6;i++)if(ptr[i])ctx->Unmap(s.staging(i),0);}
  } m{owner.Get(),s};
  for(int i=0;i<(s.bytes[5]?6:5);i++){
   D3D11_MAPPED_SUBRESOURCE r{};
   HRESULT hr=owner->Map(s.staging(i),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&r);
   if(hr==DXGI_ERROR_WAS_STILL_DRAWING)return 0;
   if(FAILED(hr))return pop(-1);
   m.ptr[i]=static_cast<const BYTE*>(r.pData)+s.offset[i];
  }
  try{
   if(s.bytes[5]){
    auto flags=m.ptr[5]+16ull*s.flagFirst;
    if(s.vs==depthBias){
     // Only accept the WARP-verified zero clip-bias branch.
     for(int k=0;k<4;k++)if(get<UINT>(flags+16+4*k))return pop(-1);
    }else if(s.vs==gate6){
     if(get<UINT>(flags+96))return pop(-1);
    }else{
     // All possible t0 selectors must agree that this geometry is visible.
     for(int k=0;k<5;k++)if(!get<UINT>(flags+(s.vs==gate1?20:84)+4*k))return pop(-1);
    }
   }
   Mesh out;out.frame=s.frame;out.vs=s.vs;out.ps=s.ps;
   memcpy(out.projection,m.ptr[3]+16*(s.cf+269),64);
   memcpy(out.origin,m.ptr[3]+16*(s.cf+274),12);
   for(float x:out.projection)if(!std::isfinite(x))return pop(-1);
   std::vector<UINT> remap(s.bytes[1]/40,UINT_MAX);
   for(UINT i=0;i<s.bytes[2];i+=s.indexSize){
    auto src=m.ptr[2]+i;UINT index=s.indexSize==2?get<uint16_t>(src):get<UINT>(src);
    if(index>=remap.size())return pop(-1);
    if(remap[index]==UINT_MAX){
     auto p=m.ptr[1]+40*index;Vertex v;
     if(!unpack(p,v))return pop(-1);
     remap[index]=UINT(out.vertices.size());out.vertices.push_back(v);
     out.packed.insert(out.packed.end(),p,p+40);
    }
    out.indices.push_back(remap[index]);
   }
   for(UINT i=0;i<s.bytes[0];i+=8){
    Instance inst{};inst.model=get<UINT>(m.ptr[0]+i);inst.attribute=get<UINT>(m.ptr[0]+i+4);
    if(inst.model>=s.bytes[4]/336||!pose(m.ptr[4]+336*inst.model,out.origin,inst))return pop(-1);
    out.instances.push_back(inst);
   }
   out.material=std::move(s.material);
   dst=std::move(out);return pop(1);
  }catch(...){return pop(-1);}
 }
};
// A scope covers one immediate context on its owning thread. Completeness
// only applies to the observed calls, never to unobserved command streams.
enum class Kind { draw,indexed,instanced,indexedInstanced,commandList,automatic,indirect,indexedIndirect,dispatch,dispatchIndirect,count };
struct Coverage {
 uint64_t frame=0;
 uint64_t calls[size_t(Kind::count)]{};
 uint64_t queued=0,unknown=0,unsupported=0,overflow=0,invalid=0;
};
// Independent diagnostic for a triangle-list interval. A mismatch proves
// missing or duplicated primitives. Equality is not proof of complete coverage.
struct PipelineAudit {
 ComPtr<ID3D11DeviceContext> context;
 ComPtr<ID3D11Query> query;
 D3D11_QUERY_DATA_PIPELINE_STATISTICS actual{};
 bool open=false;
 bool begin(ID3D11DeviceContext* ctx){
  if(!ctx||query||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return false;
  ComPtr<ID3D11Device> d;ctx->GetDevice(&d);
  D3D11_QUERY_DESC desc{D3D11_QUERY_PIPELINE_STATISTICS,0};
  if(FAILED(d->CreateQuery(&desc,&query)))return false;
  context=ctx;ctx->Begin(query.Get());open=true;return true;
 }
 void end(){if(open){context->End(query.Get());open=false;}}
 ~PipelineAudit(){end();}
 PipelineAudit()=default;
 PipelineAudit(const PipelineAudit&)=delete;
 PipelineAudit& operator=(const PipelineAudit&)=delete;
 int poll(const std::vector<Mesh>& batch){
  if(open||!query)return -1;
  HRESULT hr=context->GetData(query.Get(),&actual,sizeof(actual),D3D11_ASYNC_GETDATA_DONOTFLUSH);
  if(hr==S_FALSE)return 0;
  if(FAILED(hr))return -1;
  UINT64 expected=0;
  for(const auto& m:batch)expected+=UINT64(m.indices.size()/3)*m.instances.size();
  return actual.IAPrimitives==expected&&actual.IAVertices==expected*3&&
     !actual.CSInvocations&&!actual.HSInvocations&&!actual.DSInvocations?1:-2;
 }
};
class CaptureScope;
inline thread_local CaptureScope* active=nullptr;
class CaptureScope {
 CaptureScope* previous;
 Queue& queue;
 Coverage stats;
 uint64_t remaining=0;
 bool sealed=false;
 uint64_t retained=0;
 std::vector<Mesh> assembled;
public:
 explicit CaptureScope(Queue& q,uint64_t frame):previous(active),queue(q){
  stats.frame=frame;
  if(active||q.size||!frame){stats.invalid++;sealed=true;return;}
  active=this;
 }
 ~CaptureScope(){seal();}
 CaptureScope(const CaptureScope&)=delete;
 CaptureScope& operator=(const CaptureScope&)=delete;
 void seal() noexcept {
  if(active==this)active=previous;
  sealed=true;
 }
 const Coverage& report() const{return stats;}
 void unhandled(Kind kind) noexcept {
  ++stats.calls[size_t(kind)];++stats.unsupported;
 }
 bool observe(ID3D11DeviceContext* ctx,uint64_t vs,uint64_t ps,UINT count,UINT instances,UINT start,INT base,UINT first) noexcept {
  if(sealed)return false;
  ++stats.calls[size_t(Kind::indexedInstanced)];
  if(!Queue::recognized(vs)){++stats.unknown;return false;}
  if(queue.size==queue.ring.size())drain();
  auto pressure=queue.pressure;
  if(!queue.push(ctx,stats.frame,vs,ps,count,instances,start,base,first)){
   if(queue.pressure!=pressure)++stats.overflow;else ++stats.unsupported;
   return false;
  }
  ++stats.queued;++remaining;return true;
 }
 // Drain even rejected frames. Never return partial geometry as a complete batch.
 void drain() noexcept {
  while(remaining){
   Mesh mesh;int code=queue.poll(mesh);
   if(!code)return;
   --remaining;
   if(code<0||mesh.frame!=stats.frame){++stats.invalid;continue;}
   retained+=sizeof(Mesh)+mesh.vertices.size()*sizeof(Vertex)+mesh.packed.size()+
    mesh.indices.size()*4+mesh.instances.size()*sizeof(Instance);
   if(retained>256ull*1024*1024){++stats.overflow;continue;}
   try{assembled.push_back(std::move(mesh));}catch(...){++stats.invalid;}
  }
 }
 int collect(std::vector<Mesh>& out) noexcept {
  if(!sealed)return 0;
  drain();if(remaining)return 0;
  if(stats.unknown||stats.unsupported||stats.overflow||stats.invalid||
     !stats.queued||assembled.size()!=stats.queued)return -1;
  out.swap(assembled);assembled.clear();return 1;
 }
};
}
