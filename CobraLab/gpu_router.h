#pragma once
#include "gpu_runtime.h"
#include <source_location>
#include "gpu_phase.h"
#include "../CobraLive/src/shader_probe.h"
namespace feed {
// One per immediate context. Bindings are sampled at transitions, not per vertex.
struct Router {
 Runtime& r;
 bool (*servicesFocus)() noexcept=nullptr;
 enum State { waiting,geometry,lit,overlay,rejected } state=waiting;
 using Tex=ComPtr<ID3D11Texture2D>;
 std::array<Tex,4> surfaces;
 Tex depth,lateTarget;
 bool panel=false,flare=false;
 bool compareNative=false,compareHeld=false;
 bool comparisonKey(bool focused,bool control,bool f6){
  bool toggle=focused&&control&&f6&&!compareHeld;
  compareHeld=f6;
  if(toggle)compareNative=!compareNative;
  return toggle;
 }
 unsigned tail=0,lateDraws=0;
 bool pendingHud=false;
 std::source_location rejection{};
 explicit Router(Runtime& run):r(run){}
 void reset(){
  if(r.active)r.active=false;
  lateTarget.Reset();r.panels.candidate.Reset();rejection={};surfaces={};depth.Reset();panel=flare=hdr=lighting=false;tail=lateDraws=0;pendingHud=false;state=waiting;
 }
 void reject(std::source_location where=std::source_location::current()){
  if(state!=rejected)rejection=where;
  state=rejected;
 }
 static Tex texture(ID3D11View* v){
  Tex t;if(!v)return t;
  ComPtr<ID3D11Resource> res;v->GetResource(&res);
  if(FAILED(res.As(&t)))return {};
  D3D11_TEXTURE2D_DESC x;t->GetDesc(&x);
  if(x.Width!=3840||x.Height!=2160||x.MipLevels!=1||x.ArraySize!=1||x.SampleDesc.Count!=1)return {};
  return t;
 }
 bool hdr=false,lighting=false,mainPass=false;
 void closeHud(){
  if(!pendingHud||state!=overlay)return;
  pendingHud=false;
  r.panels.next=3;
  phase(3);
 }
 void bindings(){
  if(compareNative)return;
  closeHud();
  lateTarget.Reset();mainPass=hdr=lighting=false;
  if(state==rejected)return;
  ID3D11RenderTargetView* raw[8]{};
  ComPtr<ID3D11DepthStencilView> z;
  r.c->OMGetRenderTargets(8,raw,&z);
  ComPtr<ID3D11RenderTargetView> views[8];
  unsigned n=0;
  for(unsigned j=0;j<8;j++){views[j].Attach(raw[j]);if(raw[j])n=j+1;}
  if(n==1&&state==overlay&&raw[0]){
   auto t=texture(raw[0]);
   if(t&&t==surfaces[3]&&!z){hdr=true;return;}
   if(t&&t!=surfaces[3])lateTarget=t;
  }
  if(!z||!raw[0])return;
  auto ds=texture(z.Get());if(!ds)return;
  D3D11_DEPTH_STENCIL_VIEW_DESC zv;z->GetDesc(&zv);
  if(zv.Format!=DXGI_FORMAT_D32_FLOAT_S8X24_UINT)return;
  if(n==4){
   constexpr DXGI_FORMAT fmt[]={DXGI_FORMAT_R10G10B10A2_UNORM,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_R11G11B10_FLOAT};
   std::array<Tex,4> current;
   for(int j=0;j<4;j++){
    current[j]=texture(raw[j]);if(!current[j]){if(state==geometry)reject();return;}
    D3D11_RENDER_TARGET_VIEW_DESC v;raw[j]->GetDesc(&v);
    if(v.Format!=fmt[j]){if(state==geometry)reject();return;}
    for(int k=0;k<j;k++)if(current[k]==current[j])return reject();
   }
   if(state==waiting){
    surfaces=current;depth=ds;r.begin();state=geometry;
   }else if(state!=geometry||depth!=ds||surfaces!=current)return reject();
   mainPass=true;
  }else if(n==2&&(state==geometry||state==lit)&&ds==depth&&texture(raw[0])==surfaces[3]){
   if(state==geometry)seal();
   auto aux=texture(raw[1]);
   if(!aux)return reject();
   D3D11_TEXTURE2D_DESC desc;aux->GetDesc(&desc);
   if(desc.Format!=DXGI_FORMAT_R16_TYPELESS&&desc.Format!=DXGI_FORMAT_R16_FLOAT)return reject();
   lighting=true;
  }else if(n==1&&state!=waiting&&texture(raw[0])==surfaces[3]){
   if(ds!=depth||state==geometry)return reject();
   hdr=true;state=overlay;
  }
 }
 // Bind the stream-output variant to the lifetime of the exact VS object.
 static constexpr GUID streamId{0x97837aea,0xc41d,0x4d38,{0x82,0x65,0x71,0x40,0x36,0x31,0xc3,0x07}};
 ComPtr<ID3D11GeometryShader> variant(){
  ComPtr<ID3D11VertexShader> vs;
  r.c->VSGetShader(&vs,nullptr,nullptr);
  if(!vs)return {};
  ComPtr<ID3D11GeometryShader> result;
  UINT bytes=sizeof(ID3D11GeometryShader*);
  if(SUCCEEDED(vs->GetPrivateData(streamId,&bytes,result.GetAddressOf())))return result;
  bytes=0;
  if(FAILED(vs->GetPrivateData(kEdpeVertexBytecodeGuid,&bytes,nullptr))||!bytes||bytes>4194304)return {};
  std::vector<BYTE> code(bytes);
  if(FAILED(vs->GetPrivateData(kEdpeVertexBytecodeGuid,&bytes,code.data())))return {};
  ComPtr<ID3D11Device> d;vs->GetDevice(&d);
  try{result=Stream::passthrough(d.Get(),code.data(),bytes);}
  catch(const std::runtime_error&){return {};}
  vs->SetPrivateDataInterface(streamId,result.Get());
  return result;
 }
 template<class Draw> void draw(UINT vertices,UINT instances,Draw original,UINT first=0,UINT start=0,INT baseVertex=0){
  if(compareNative){original();return;}
  if(state==geometry&&mainPass){
   if(vertices==3&&instances==1&&boundPhase(r.c.Get())==Phase::screen){
    original();return;
   }
   auto gs=variant();
   r.stream.track(r.c.Get(),gs.Get(),vertices,instances,first,start,baseVertex);
   if(!r.stream.observe(r.c.Get(),gs.Get(),vertices,instances,original))reject();
  }else{
   if(lateTarget&&state==overlay)r.panels.captureLate(r.c.Get(),lateTarget.Get());
   if(lighting)light(vertices,instances,first);
   if(state!=overlay||!hdr){original();return;}
   auto kind=boundPhase(r.c.Get());
   // An alternate HUD can omit the panel mesh. The first instrument quad
   // still delimits the end of effects, before it draws into the HDR surface.
   if(kind==Phase::instruments && !r.panels.next && r.panels.effects &&
      !flare && vertices==6 && instances==1)phase(0);
   if(kind==Phase::flare){
    // External camera can omit both cockpit and instrument draws.
    if(!r.panels.next&&r.panels.effects&&!flare)phase(0);
    if(flare||vertices!=6||r.panels.next!=1)reject();
    else phase(1);
   }
   original();
   if(state==rejected)return;
   if(kind==Phase::panel||(kind==Phase::cabin&&vertices==3444&&!panel)){
    if(flare||panel)return reject();
    panel=kind==Phase::panel;
    r.panels.next=0;phase(0);
   }else if((kind==Phase::effects||kind==Phase::atmosphere)&&!r.panels.next&&vertices==6&&instances==1){
    r.c->CopyResource(r.panels.surfaces[4].Get(),surfaces[3].Get());
    r.panels.effects=true;
   }else if(kind==Phase::flare){
    flare=true;
    // Composite opaque services on black before the first post-flare HUD draw.
    // Subtracting the cockpit later cannot recover opaque, dark menu pixels.
    if(servicesFocus && servicesFocus()){
     ComPtr<ID3D11RenderTargetView> view;
     r.c->OMGetRenderTargets(1,&view,nullptr);
     const float black[4]{};
     if(view && texture(view.Get())==surfaces[3])r.c->ClearRenderTargetView(view.Get(),black);
    }
    phase(2);phase(3);
   }else if(flare&&kind==Phase::tail){
    constexpr UINT sequence[]={6,18,6};
    if(tail>=3||vertices!=sequence[tail]||instances!=1)return reject();
    ++tail;pendingHud=true;
   }else if(flare){
    ++lateDraws;pendingHud=true;
   }
  }
 }
 void light(UINT vertices,UINT instances,UINT first){
  if(state!=lit)return;
  if(vertices==84||vertices==36){
   ComPtr<ID3D11VertexShader> vs;r.c->VSGetShader(&vs,nullptr,nullptr);
   Digest v{};UINT bytes=16;
   if(!vs||FAILED(vs->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,v.data()))||bytes!=16)return;
   if(vertices==36){
    UINT size=v==digest("3a076a68f2a08674870aafdf0498f944")?32:v==digest("f8d67c09342512ffaff462de29e3ba43")?48:0;
    if(size)r.grid.capture(r.c.Get(),r.isolated.Get(),instances,first,size,true);
    return;
   }
   UINT stride=v==digest("fe5827138cbce5437fb3b1a3ce27f9ea")?112:
    (v==digest("0aca6739270b923499e7ba72ba7fa8d4")||v==digest("876da9265bf85c875435444fb7b5dd0c"))?48:0;
   if(stride)r.grid.capture(r.c.Get(),r.isolated.Get(),instances,first,stride);
   return;
  }
  if(vertices!=14)return;
  if(boundPhase(r.c.Get())!=Phase::lamp)return reject();
  if(!r.grid.capture(r.c.Get(),r.isolated.Get(),instances,first))reject();
 }
 void seal(){
  if(state!=geometry||!r.stream.count)return reject();
  r.inputs(surfaces[1].Get(),{surfaces[0],surfaces[2],surfaces[3]});state=lit;
 }
 void phase(int j){
  if(j>=0&&!r.panels.snapshot(r.c.Get(),j,surfaces[3].Get()))reject();
 }
 bool ready(){
  closeHud();
  if(state!=overlay||!r.active||!r.materials||!r.stream.count)return false;
  // No flare pass. Preserve effects and any subsequent HDR overlay.
  if(!flare&&r.panels.effects&&r.panels.next<=1){
   if(!r.panels.next){
    r.c->CopyResource(r.panels.surfaces[0].Get(),r.panels.surfaces[4].Get());
    r.panels.next=1;
   }
   phase(1);phase(2);phase(3);
  }
  return state==overlay&&r.panels.next==4;
 }
 template<class Native,class Dx12> HRESULT choose(Native original,Dx12 replacement){
  bool use=ready();
  if(!use)reset();
  HRESULT hr=use?replacement():original();
  if(use)reset();
  return hr;
 }
};
}
