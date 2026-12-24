#pragma once
#include "edpt_census.h"
#include <map>
#include <cmath>
#include <d3d11_1.h>
namespace full120 {
using Microsoft::WRL::ComPtr;
struct Plane {
 ComPtr<ID3D11Texture2D> source,stage;
 UINT format=0,w=0,h=0;
 void set(ID3D11View* v,UINT fmt){
  if(!v)return;
  ComPtr<ID3D11Resource> r;v->GetResource(&r);
  if(FAILED(r.As(&source)))return;
  D3D11_TEXTURE2D_DESC t{};source->GetDesc(&t);
  if(t.MipLevels!=1||t.ArraySize!=1||t.SampleDesc.Count!=1||t.Width>4096||t.Height>4096){source.Reset();return;}
  format=fmt;w=t.Width;h=t.Height;
 }
 bool prepare(ID3D11Device* dev){
  if(!source)return false;
  D3D11_TEXTURE2D_DESC t{};source->GetDesc(&t);
  t.Usage=D3D11_USAGE_STAGING;t.BindFlags=t.MiscFlags=0;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  return SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&stage));
 }
};
inline bool hologram140(uint64_t vs,uint64_t ps){
 return (vs==0x5559BD94B6852E83ull && (ps==0xEA02FAC2BD6C643Cull || ps==0xE95634B0F61D218Full)) ||
        (vs==0x8F0406C30FE7F2DCull && (ps==0xF98A4172A82672DDull || ps==0xE6E29EE4A860F7BEull));
}
inline bool isHud121(std::uint64_t vs_hash, std::uint64_t ps_hash) {
    // Ship-cockpit holographic instrumentation whose presence proves an active ship
    // cockpit (as opposed to on-foot suit HUD / menus using kGuiText/kUiWidget).
    if (vs_hash == 0x81216C77F90DEDD6ull || vs_hash == 0x9A80F437CC6C9D3Cull || // Cockpit holo panels (stock lit A2965EC2 / 2A24AB58, EDHM 16F88966, unlit B4786E0A, text 41B9D7B2, icons B357E4E5, radar sweep C610FB6F, AB82734F)
        vs_hash == 0x1989E6D3B405FDE0ull || // Cockpit holo panels (DisableGuiEffects variant PS EAB8A1C95A13FFBE)
        vs_hash == 0x925ACEDA0153AA5Bull || // Planetary / Orbital Cruise shadowless holo panels (kUiVsHoloNoShadow)
        vs_hash == 0xDF3503CD07F9B10Cull || // Radar disc & stalks hologram family (kHoloFamiliesTake)
        vs_hash == 0x5453D19B6D362364ull || // Radar stalks hologram family (kHoloFamiliesTake)
        vs_hash == 0x44DDCDEBAEA137D8ull || // Radar hologram family
        vs_hash == 0xA2C2D5510BF1926Dull || // Radar contact hologram family 1 (kHoloFamiliesTake)
        vs_hash == 0x9B34C331902DC1EDull || // Radar contact hologram family 2 (kHoloFamiliesTake)
        vs_hash == 0x9611A454527F7FEBull || // Radar contact hologram family 3 (kHoloFamiliesTake)
        vs_hash == 0xB932058F26B76691ull) { // Radar contact hologram family 4 (kHoloFamiliesTake)
        return true;
    }
    return ((vs_hash == 0x2CECEC3065EF0D4Aull && ps_hash == 0xA4D03619D631B186ull) ||
            (vs_hash == 0x0465548F9DE478A3ull && ps_hash == 0x59A23EE4E4F29063ull)) || // Cockpit HUD stencil setup & frosted panel backdrops (A4D03619 / 59A23EE4; color draws pass through to Cobra HDR scene)
           (vs_hash == 0xF8D8A92E96419901ull && ps_hash == 0x16196F69ADE35E77ull) || // Hologram icon core (kHoloFamiliesTake)
           (vs_hash == 0x1989B75BF034ECC3ull &&
            (ps_hash == 0xDB79AE788E049DFDull || ps_hash == 0x0082491602416C98ull)) || // Radar contact triangles & elevation stalks
           ((vs_hash == 0xC7FA0C0F5DD49180ull || vs_hash == 0x922068CF3AB866A7ull) &&
            ps_hash == 0x6EEF165A350DA30Full) || // Orbit / exclusion lines (kOrbitLines)
           (vs_hash == 0xA47A3315FFF5E2E4ull && ps_hash == 0x869FFF43E875906Eull) || // Supercruise speed/distance bars (kSupercruiseBars)
           (vs_hash == 0x27CC03C6B975C020ull && ps_hash == 0xE477BE9350D37DBBull) || // Cockpit 3D curved holo panel (parallax, stencil 0x04)
           (vs_hash == 0x320587120A79EEC0ull && ps_hash == 0x5BEB7F1695E118C3ull);   // Cockpit HUD panel overlay (stencil == 0x04)
}
struct Capture{
 struct Pair{ Plane a,b;UINT first,last;bool holo; } hud[6]{};
 UINT pairs=0;bool activeHud=false;
 void endHud(){
  if(!activeHud)return;
  auto& v=hud[pairs++];ctx->CopyResource(v.b.stage.Get(),v.a.source.Get());activeHud=false;
 }
 void observeHud(ID3D11RenderTargetView* rt,bool yes,bool holo){
  if(!rt||!yes){endHud();return;}
  D3D11_RENDER_TARGET_VIEW_DESC desc{};rt->GetDesc(&desc);
  Plane p;p.set(rt,desc.Format);
  if(!p.source||p.w!=g[0].w||p.h!=g[0].h){endHud();return;}
  if(activeHud&&hud[pairs].a.source.Get()!=p.source.Get())endHud();
  if(activeHud && hud[pairs].holo!=holo)endHud();
  if(pairs>=6)return;
  auto& v=hud[pairs];
  if(!activeHud){
   ComPtr<ID3D11Device> dev;ctx->GetDevice(&dev);
   v.a=p;v.b=p;if(!v.a.prepare(dev.Get())||!v.b.prepare(dev.Get()))return;
   ctx->CopyResource(v.a.stage.Get(),p.source.Get());v.first=seq;v.holo=holo;activeHud=true;
  }
  v.last=seq;
 }
 // The first HUD staging texture already holds unobscured linear HDR.
 // Export only rays beyond the DXR depth range, never foreground colors.
 void writeSky(const Plane& color,const D3D11_MAPPED_SUBRESOURCE& hdr){
  auto& depth=g[4];
  if(!copies||!depth.stage||color.format!=26||color.w!=depth.w||color.h!=depth.h)return;
  if(depth.format!=20&&depth.format!=40)return;
  D3D11_MAPPED_SUBRESOURCE d{};
  if(FAILED(ctx->Map(depth.stage.Get(),0,D3D11_MAP_READ,0,&d)))return;
  UINT pitch=color.w*4, stride=depth.format==20?2:1;
  UINT header[]={color.w,color.h,color.format,pitch};
  std::ofstream sky(dir/"sky.raw",std::ios::binary);
  sky.write((char*)header,sizeof header);
  UINT line[4096];
  for(UINT y=0;y<color.h&&sky;y++){
   auto z=(const float*)((char*)d.pData+y*d.RowPitch);
   auto src=(const UINT*)((char*)hdr.pData+y*hdr.RowPitch);
   for(UINT x=0;x<color.w;x++){
    float v=z[x*stride];
    line[x]=(v>=0&&v<2.5e-7f)?src[x]:0;
   }
   sky.write((char*)line,pitch);
  }
  ctx->Unmap(depth.stage.Get(),0);
 }
 void writeHud(){
  endHud();
  for(UINT j=0;j<pairs;j++){
   auto& v=hud[j];auto& p=v.a;
   UINT size=p.format==10||p.format==11?8:4;
   if(size==4&&p.format!=24&&p.format!=26&&p.format!=28&&p.format!=29&&p.format!=87&&p.format!=91)continue;
   D3D11_MAPPED_SUBRESOURCE a{},b{};
   std::ofstream f(dir/((v.holo?"holo":"hud")+std::to_string(j)+".delta"),std::ios::binary);
   if(FAILED(ctx->Map(p.stage.Get(),0,D3D11_MAP_READ,0,&a)))continue;
   if(FAILED(ctx->Map(v.b.stage.Get(),0,D3D11_MAP_READ,0,&b))){ctx->Unmap(p.stage.Get(),0);continue;}
   if(j==0)writeSky(p,a);
   UINT hdr[]={p.w,p.h,p.format,size,v.first,v.last};f.write((char*)hdr,sizeof hdr);
   for(UINT y=0;y<p.h;y++){
    auto u=(char*)a.pData+y*a.RowPitch,w=(char*)b.pData+y*b.RowPitch;
    if(!memcmp(u,w,p.w*size))continue;
    for(UINT x=0;x<p.w;x++,u+=size,w+=size)if(memcmp(u,w,size)){
     UINT pos=y*p.w+x;f.write((char*)&pos,4);f.write(u,size);f.write(w,size);
    }
   }
   ctx->Unmap(v.b.stage.Get(),0);ctx->Unmap(p.stage.Get(),0);
  }
 }

 ComPtr<ID3D11DeviceContext> ctx;
 ComPtr<IDXGISwapChain> chain;
 std::filesystem::path dir;
 std::ofstream out;
 Plane g[5];
 struct Stream{
  ComPtr<ID3D11Buffer> source,stage;
  UINT bytes=0,usage=0,first=0,stride=0;
 };
 std::map<uintptr_t,Stream> streams;
 UINT total=0;
 void saveBuffer(ID3D11Buffer* b){
  if(!b||streams.size()>=256)return;
  auto id=uintptr_t(b);
  if(streams.count(id))return;
  D3D11_BUFFER_DESC bd{};b->GetDesc(&bd);
  auto& v=streams[id];v.source=b;v.bytes=bd.ByteWidth;v.first=seq;v.usage=bd.Usage;v.stride=bd.StructureByteStride;
  if(!bd.ByteWidth||bd.ByteWidth>1024u*1024*1024-total||bd.Usage==D3D11_USAGE_STAGING)return;
  D3D11_BUFFER_DESC sd{};sd.ByteWidth=bd.ByteWidth;sd.Usage=D3D11_USAGE_STAGING;sd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  ComPtr<ID3D11Device> dev;ctx->GetDevice(&dev);
  if(FAILED(dev->CreateBuffer(&sd,nullptr,&v.stage)))return;
  ctx->CopyResource(v.stage.Get(),b);total+=sd.ByteWidth;
 }
 UINT seq=0,group=0,copies=0;
 bool mainPass=false;
 bool dirty=false;
 void snapshot(){
  if(!dirty||copies>=32)return;
  for(auto& p:g)ctx->CopyResource(p.stage.Get(),p.source.Get());
  dirty=false;copies++;
 }
 // One contiguous deferred volume pass. Keep deltas and instance inputs, never a scene image.
 struct LightInput {ComPtr<ID3D11Buffer> data;UINT size;std::string name;};
 std::vector<LightInput> inputs;
 Plane light[2][2];bool started=false,ended=false;UINT used=0;
 void lightInput(ID3D11Buffer* b,UINT offset,UINT length,std::string name){
  if(!b||inputs.size()>=512)return;
  D3D11_BUFFER_DESC desc{};b->GetDesc(&desc);
  if(offset>=desc.ByteWidth)return;
  UINT bytes=std::min(length,desc.ByteWidth-offset);
  if(!bytes||bytes>16*1024*1024||used+bytes>96*1024*1024)return;
  // Constant buffers require whole-resource copies.
  if(desc.BindFlags&D3D11_BIND_CONSTANT_BUFFER){
   offset=0;bytes=desc.ByteWidth;
   if(bytes>16*1024*1024||used+bytes>96*1024*1024)return;
  }
  D3D11_BUFFER_DESC tmp{};tmp.ByteWidth=bytes;tmp.Usage=D3D11_USAGE_STAGING;tmp.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  ComPtr<ID3D11Device> dev;ctx->GetDevice(&dev);
  LightInput input{{},bytes,name};
  if(FAILED(dev->CreateBuffer(&tmp,nullptr,&input.data)))return;
  D3D11_BOX box{offset,0,0,offset+bytes,1,1};
  if(!offset&&bytes==desc.ByteWidth)ctx->CopyResource(input.data.Get(),b);
  else ctx->CopySubresourceRegion(input.data.Get(),0,0,0,0,b,0,&box);
  used+=bytes;inputs.push_back(input);
 }
 void endLight(){
  if(!started||ended)return;
  for(auto& pair:light)if(pair[0].stage&&pair[1].stage)ctx->CopyResource(pair[1].stage.Get(),pair[0].source.Get());
  ended=true;
 }
 void volume(UINT64 ps,ID3D11RenderTargetView** rt,ID3D11Buffer* vb,UINT stride,UINT offset,UINT count,UINT first){
  if(ended)return;
  switch(ps){
   case 0xc6e6e419da9f6fadull:case 0x50364c9d994141d5ull:case 0x3d8442d2fc1dcaddull:
   case 0x81812ef97fb4a361ull:case 0x70e6fca6cf692d2aull:case 0x2db678b6b558b604ull:case 0x1f64463b15189104ull:break;
   default:endLight();return;
  }
  if(!started){
   ComPtr<ID3D11Device> dev;ctx->GetDevice(&dev);
   for(int k=0;k<2;k++)if(rt[k]){
    D3D11_RENDER_TARGET_VIEW_DESC desc{};rt[k]->GetDesc(&desc);
    auto& a=light[k][0];auto& b=light[k][1];a.set(rt[k],desc.Format);
    if(!a.source||a.w!=g[0].w||a.h!=g[0].h)continue;
    b=a;if(a.prepare(dev.Get())&&b.prepare(dev.Get()))ctx->CopyResource(a.stage.Get(),a.source.Get());
   }
   started=true;
  }
  auto tag="light-"+std::to_string(seq)+"-";
  if(stride&&stride<4096&&count<65536&&first<65536)lightInput(vb,offset+first*stride,count*stride,tag+"instances");
  ComPtr<ID3D11DeviceContext1> c1;ctx.As(&c1);
  for(int pixel=0;pixel<2;pixel++){
   auto prefix=tag+(pixel?"ps":"vs");
   for(UINT slot=0;slot<14;slot++){
    ComPtr<ID3D11Buffer> buf;UINT start=0,n=4096;
    if(c1){
     if(pixel)c1->PSGetConstantBuffers1(slot,1,&buf,&start,&n);
     else c1->VSGetConstantBuffers1(slot,1,&buf,&start,&n);
    }else if(pixel)ctx->PSGetConstantBuffers(slot,1,&buf);else ctx->VSGetConstantBuffers(slot,1,&buf);
    if(buf)lightInput(buf.Get(),0,UINT_MAX,prefix+"-b"+std::to_string(slot)+"-"+std::to_string(start)+"-"+std::to_string(n));
   }
   for(UINT slot=0;slot<64;slot++){
    ComPtr<ID3D11ShaderResourceView> view;
    if(pixel)ctx->PSGetShaderResources(slot,1,&view);else ctx->VSGetShaderResources(slot,1,&view);
    if(!view)continue;
    D3D11_SHADER_RESOURCE_VIEW_DESC d{};view->GetDesc(&d);
    if(d.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER&&d.ViewDimension!=D3D11_SRV_DIMENSION_BUFFEREX)continue;
    ComPtr<ID3D11Resource> res;view->GetResource(&res);ComPtr<ID3D11Buffer> buf;
    if(SUCCEEDED(res.As(&buf)))lightInput(buf.Get(),0,UINT_MAX,prefix+"-t"+std::to_string(slot)+"-"+std::to_string(d.Buffer.FirstElement)+"-"+std::to_string(d.Buffer.NumElements));
   }
  }
 }
 void writeLight(){
  endLight();
  for(auto& in:inputs){
   D3D11_MAPPED_SUBRESOURCE m{};
   if(FAILED(ctx->Map(in.data.Get(),0,D3D11_MAP_READ,0,&m)))continue;
   std::ofstream(dir/(in.name+".bin"),std::ios::binary).write((char*)m.pData,in.size);
   ctx->Unmap(in.data.Get(),0);
  }
  for(int k=0;k<2;k++){
   auto& a=light[k][0];auto& b=light[k][1];
   if(!a.stage||!b.stage||(a.format!=26&&a.format!=10))continue;
   D3D11_MAPPED_SUBRESOURCE x{},y{};
   if(FAILED(ctx->Map(a.stage.Get(),0,D3D11_MAP_READ,0,&x)))continue;
   if(SUCCEEDED(ctx->Map(b.stage.Get(),0,D3D11_MAP_READ,0,&y))){
    std::ofstream f(dir/("energy"+std::to_string(k)+".diff"),std::ios::binary);
    UINT head[]={a.w,a.h,a.format};f.write((char*)head,sizeof head);
    // Decode before subtraction. Save linear energy increments, never scene colors.
    auto sample=[&](UINT* row,UINT i,UINT c){
     UINT m=c==2?5:6;
     UINT v=a.format==10?reinterpret_cast<uint16_t*>(row)[4*i+c]:((row[i]>>(11*c))&((1u<<(m+5))-1))<<(10-m);
     if(v>=31744)return 0.f;
     UINT e=v>>10;
     return std::ldexp(float((v&1023)+(e?1024:0)),e?int(e)-25:-24);
    };
    std::vector<float> line(a.w*3);
    for(UINT j=0;j<a.h;j++){
     auto before=(UINT*)((char*)x.pData+j*x.RowPitch),after=(UINT*)((char*)y.pData+j*y.RowPitch);
     for(UINT i=0;i<a.w;i++)for(UINT c=0;c<3;c++){

      line[3*i+c]=std::max(0.f,sample(after,i,c)-sample(before,i,c));
     }
     f.write((char*)line.data(),line.size()*sizeof(float));
    }
    ctx->Unmap(b.stage.Get(),0);
   }
   ctx->Unmap(a.stage.Get(),0);
  }
 }
 void finish(){
  writeLight();
  snapshot();writeHud();out.flush();bool ok=out.good();out.close();
  for(UINT i=0;i<5&&copies;i++){
   auto& p=g[i];D3D11_MAPPED_SUBRESOURCE m{};
   auto path=dir/(std::to_string(i)+".raw");
   if(FAILED(ctx->Map(p.stage.Get(),0,D3D11_MAP_READ,0,&m))){ok=false;continue;}
   UINT head[]={p.w,p.h,p.format,m.RowPitch};
   std::ofstream f(path,std::ios::binary);
   f.write((char*)head,sizeof head);f.write((char*)m.pData,size_t(m.RowPitch)*p.h);
   ctx->Unmap(p.stage.Get(),0);f.close();ok=ok&&f.good();
  }
  std::ofstream index(dir/"streams.csv");
  index<<"id,bytes,usage,stride,seq,saved\n";
  for(auto& [id,v]:streams){
   bool saved=false;
   auto path=dir/(std::to_string(id)+".buf");
   D3D11_MAPPED_SUBRESOURCE m{};
   if(v.stage&&SUCCEEDED(ctx->Map(v.stage.Get(),0,D3D11_MAP_READ,0,&m))){
    std::ofstream f(path,std::ios::binary);f.write((char*)m.pData,v.bytes);
    ctx->Unmap(v.stage.Get(),0);f.close();saved=f.good();
   }
   index<<id<<','<<v.bytes<<','<<v.usage<<','<<v.stride<<','<<v.first<<','<<saved<<'\n';
  }
  index.close();
  std::ofstream(dir/"status.txt")<<seq<<" "<<copies<<" "<<ok<<" "<<group;
 }
};
#include "native144.h"
inline std::atomic<ID3D11DeviceContext*> previewTarget{nullptr};
inline Capture cap;
inline std::atomic<ID3D11DeviceContext*> target{nullptr};
struct Trigger{
 HANDLE h=CreateEventW(nullptr,FALSE,FALSE,L"Local\\EDPT140.OneFrame");
 ~Trigger(){if(h)CloseHandle(h);}
};
inline void present(IDXGISwapChain* sc,UINT64 frame,UINT flags) noexcept{
 if(!sc||(flags&DXGI_PRESENT_TEST))return;
 try{
  preview.present(sc);
  previewTarget.store(preview.ctx.Get());
  if(cap.chain&&cap.chain.Get()!=sc)return;
  if(target.exchange(nullptr)){cap.finish();cap=Capture{};}
  DXGI_SWAP_CHAIN_DESC sd{};if(FAILED(sc->GetDesc(&sd))||sd.OutputWindow!=GetForegroundWindow())return;
  static Trigger request;
  if(!request.h||WaitForSingleObject(request.h,0)!=WAIT_OBJECT_0)return;
  ComPtr<ID3D11Device> dev;if(FAILED(sc->GetDevice(IID_PPV_ARGS(&dev))))return;
  wchar_t exe[32768]{};if(!GetModuleFileNameW(nullptr,exe,32768))return;
  cap.dir=std::filesystem::path(exe).parent_path()/L"edpt-full-v140"/(std::to_string(GetCurrentProcessId())+"_"+std::to_string(frame)+"_"+std::to_string(GetTickCount64()));
  std::filesystem::create_directories(cap.dir);
  cap.out.open(cap.dir/"draws.csv");
  if(!cap.out){cap=Capture{};return;}
  cap.out<<"seq,api,count,instances,start,base,first,topology,vs,ps,vb0,vb1,stride0,stride1,off0,off1,ib,ifmt,io,rt0,rt1,rt2,rt3,depth,blend,ds,layout,vpW,vpH,vs33,first33,vs38,first38,cb1,cbOffset,group\n";
  cap.chain=sc;dev->GetImmediateContext(&cap.ctx);target.store(cap.ctx.Get());
 }catch(...){target=nullptr;cap=Capture{};}
}
inline void boundary(ID3D11DeviceContext* c) noexcept{
 if(target.load(std::memory_order_relaxed)==c){cap.endHud();if(cap.dirty)cap.snapshot();}
}
inline UINT64 hash120(ID3D11DeviceChild* s){
 UINT64 h=0;UINT n=8;if(s)s->GetPrivateData(kEdpeShaderHashGuid,&n,&h);return h;
}
inline void draw(ID3D11DeviceContext* c,UINT api,UINT count,UINT instances,UINT start,INT base,UINT first) noexcept{
 if(c&&previewTarget.load(std::memory_order_relaxed)==c){
  ComPtr<ID3D11PixelShader> pixel;ComPtr<ID3D11VertexShader> vertex;
  c->PSGetShader(&pixel,nullptr,nullptr);c->VSGetShader(&vertex,nullptr,nullptr);
  preview.before(c,hash120(vertex.Get()),hash120(pixel.Get()));
 }
 if(target.load(std::memory_order_relaxed)!=c)return;
 try{
  if(++cap.seq>100000)return;
  ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;
  c->VSGetShader(&vs,nullptr,nullptr);c->PSGetShader(&ps,nullptr,nullptr);
  D3D11_PRIMITIVE_TOPOLOGY top;c->IAGetPrimitiveTopology(&top);
  ID3D11Buffer* vb[2]{};UINT st[2]{},off[2]{},io=0;DXGI_FORMAT fmt{};
  c->IAGetVertexBuffers(0,2,vb,st,off);
  ComPtr<ID3D11Buffer> ib;c->IAGetIndexBuffer(&ib,&fmt,&io);
  ComPtr<ID3D11InputLayout> layout;c->IAGetInputLayout(&layout);
  ComPtr<ID3D11BlendState> blend;ComPtr<ID3D11DepthStencilState> ds;
  c->OMGetBlendState(&blend,nullptr,nullptr);c->OMGetDepthStencilState(&ds,nullptr);
  ID3D11RenderTargetView* rt[4]{};ComPtr<ID3D11DepthStencilView> depth;
  c->OMGetRenderTargets(4,rt,&depth);
  D3D11_VIEWPORT vp{};UINT nv=1;c->RSGetViewports(&nv,&vp);
  bool candidate=rt[0]&&rt[1]&&rt[2]&&rt[3]&&depth&&vp.Width>=640&&vp.Height>=360;
  const UINT64 psid=hash120(ps.Get());
  if(cap.group)cap.volume(psid,rt,vb[1],st[1],off[1],instances,first);
  if(cap.group){auto id=hash120(vs.Get());bool holo=hologram140(id,psid);cap.observeHud(rt[0],holo||isHud121(id,psid),holo);}
  const bool known=psid==36672105848335512ull||psid==4771412617016934815ull||psid==3222339075256094345ull;
  if(candidate&&(!cap.group||(!cap.mainPass&&(known||vp.Width*vp.Height>cap.g[0].w*cap.g[0].h)))){

   Plane p[5];bool ok=true;
   for(int i=0;i<4;i++){D3D11_RENDER_TARGET_VIEW_DESC d{};rt[i]->GetDesc(&d);p[i].set(rt[i],d.Format);}
   D3D11_DEPTH_STENCIL_VIEW_DESC d{};depth->GetDesc(&d);p[4].set(depth.Get(),d.Format);
   ComPtr<ID3D11Device> dev;c->GetDevice(&dev);
   for(auto& a:p)ok=ok&&a.w==p[0].w&&a.h==p[0].h&&a.w>=640&&a.h>=360&&a.prepare(dev.Get());
   if(ok){for(int i=0;i<5;i++)cap.g[i]=p[i];cap.group=cap.seq;cap.copies=0;cap.dirty=false;cap.mainPass=known;}
  }
  bool match=cap.group&&rt[0];
  for(int i=0;i<4&&match;i++)if(rt[i]){
   ComPtr<ID3D11Resource> r;rt[i]->GetResource(&r);match=r.Get()==cap.g[i].source.Get();
  }
  if(match){cap.dirty=true;if(known)cap.mainPass=true;}
  ComPtr<ID3D11Buffer> instance;
  ComPtr<ID3D11Buffer> bones,viewCB;UINT first38=0,cbOffset=0,cbCount=0;
  UINT first33=0;
  if(match&&top==D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST){
   if(api==1||api==3)cap.saveBuffer(ib.Get());
   cap.saveBuffer(vb[1]);cap.saveBuffer(vb[0]);
   ComPtr<ID3D11ShaderResourceView> view;c->VSGetShaderResources(33,1,&view);
   if(view){
    D3D11_SHADER_RESOURCE_VIEW_DESC d{};view->GetDesc(&d);
    if(d.ViewDimension==D3D11_SRV_DIMENSION_BUFFER){
     ComPtr<ID3D11Resource> res;view->GetResource(&res);
     if(SUCCEEDED(res.As(&instance))){first33=d.Buffer.FirstElement;cap.saveBuffer(instance.Get());}
    }
   }
  }
  if(match){
   ComPtr<ID3D11ShaderResourceView> view;c->VSGetShaderResources(38,1,&view);
   if(view){
    D3D11_SHADER_RESOURCE_VIEW_DESC d{};view->GetDesc(&d);
    if(d.ViewDimension==D3D11_SRV_DIMENSION_BUFFER){
     ComPtr<ID3D11Resource> res;view->GetResource(&res);
     if(SUCCEEDED(res.As(&bones))){first38=d.Buffer.FirstElement;cap.saveBuffer(bones.Get());}
    }
   }
   ComPtr<ID3D11DeviceContext1> c1;
   if(SUCCEEDED(c->QueryInterface(IID_PPV_ARGS(&c1))))c1->VSGetConstantBuffers1(1,1,&viewCB,&cbOffset,&cbCount);
   else c->VSGetConstantBuffers(1,1,&viewCB);
   if(viewCB)cap.saveBuffer(viewCB.Get());
  }
  auto& o=cap.out;
  o<<cap.seq<<','<<api<<','<<count<<','<<instances<<','<<start<<','<<base<<','<<first<<','<<top<<','<<hash120(vs.Get())<<','<<psid<<','<<uintptr_t(vb[0])<<','<<uintptr_t(vb[1])<<','<<st[0]<<','<<st[1]<<','<<off[0]<<','<<off[1]<<','<<uintptr_t(ib.Get())<<','<<fmt<<','<<io;
  for(auto* v:rt){o<<','<<uintptr_t(v);if(v)v->Release();}
  for(auto* v:vb)if(v)v->Release();
  o<<','<<uintptr_t(depth.Get())<<','<<uintptr_t(blend.Get())<<','<<uintptr_t(ds.Get())<<','<<uintptr_t(layout.Get())<<','<<vp.Width<<','<<vp.Height<<','<<uintptr_t(instance.Get())<<','<<first33<<','<<uintptr_t(bones.Get())<<','<<first38<<','<<uintptr_t(viewCB.Get())<<','<<cbOffset<<','<<(match?cap.group:0)<<'\n';
 }catch(...){cap.out.setstate(std::ios::failbit);}
}
}
