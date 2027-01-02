#pragma once
#include "gpu_runtime.h"
#include <source_location>
#include <chrono>
#include "gpu_phase.h"
#include "../CobraLive/src/shader_probe.h"
namespace feed {
// One per immediate context. Bindings are sampled at transitions, not per vertex.
struct Router {
 Runtime& r;

 bool (*servicesFocus)() noexcept=nullptr;
 bool serviceClear=false;
 enum State { waiting,geometry,lit,overlay,rejected } state=waiting;
 using Tex=ComPtr<ID3D11Texture2D>;
 std::array<Tex,4> surfaces;
 Tex depth,lateTarget;
 bool panel=false,flare=false,nativeHud=false;
 bool compareNative=false,compareHeld=false;
 bool comparisonKey(bool focused,bool control,bool f6){
  bool toggle=focused&&control&&f6&&!compareHeld;
  compareHeld=f6;
  if(toggle)compareNative=!compareNative;
  return toggle;
 }
 unsigned mappedTriangles=0;
 unsigned tail=0,lateDraws=0;
 bool pendingHud=false;
 std::source_location rejection{};
 explicit Router(Runtime& run):r(run){}
 void reset(){
  environmentPending=scatterTarget=scatterPending=false;scatterCount=0;
  r.tri.discardBatch();post={};nativeHud=false;serviceClear=false;
  if(r.active)r.active=false;
  lateTarget.Reset();r.panels.candidate.Reset();rejection={};surfaces={};depth.Reset();panel=flare=hdr=lighting=false;tail=lateDraws=0;pendingHud=false;state=waiting;
 }
 void reject(std::source_location where=std::source_location::current()){
  if(state!=rejected)rejection=where;
  r.tri.discardBatch();state=rejected;
 }
 static Tex texture(ID3D11View* v){
  Tex t;if(!v)return t;
  ComPtr<ID3D11Resource> res;v->GetResource(&res);
  if(FAILED(res.As(&t)))return {};
  D3D11_TEXTURE2D_DESC x;t->GetDesc(&x);
  if(x.Width!=frameWidth||x.Height!=frameHeight||x.MipLevels!=1||x.ArraySize!=1||x.SampleDesc.Count!=1)return {};
  return t;
 }
 bool hdr=false,lighting=false,mainPass=false;
 bool environmentPending=false,scatterTarget=false,scatterPending=false;
 UINT scatterCount=0;
 void closeHud(){
  if(!pendingHud||state!=overlay)return;
  pendingHud=false;
  r.panels.next=3;
  phase(3);
 }
 void bindings(){
  if(compareNative)return;
  closeHud();
  const bool wasLighting=lighting;
  lateTarget.Reset();scatterTarget=mainPass=hdr=lighting=false;
  if(state==rejected)return;
  ID3D11RenderTargetView* raw[8]{};
  ComPtr<ID3D11DepthStencilView> z;
  r.c->OMGetRenderTargets(8,raw,&z);
  ComPtr<ID3D11RenderTargetView> views[8];
  unsigned n=0;
  for(unsigned j=0;j<8;j++){views[j].Attach(raw[j]);if(raw[j])n=j+1;}
  // The two native environment dispatches accumulate into HDR between
  // releasing the lighting MRTs and binding the single sky target.
  // Sun058: both dispatches also light carrier surfaces in ship views.
  if(state==lit && wasLighting && !n && (r.onFoot||r.panels.shipView) && r.full && r.active &&
     (r.lightBits&32) && r.grid.count){
   r.c->CopyResource(r.envBefore.texture.Get(),surfaces[3].Get());
   environmentPending=true;
  }
  if(n==1&&state==overlay&&raw[0]){
   auto t=texture(raw[0]);
   if(t&&t==surfaces[3]&&!z){hdr=true;return;}
   if(t&&t!=surfaces[3])lateTarget=t;
  }
  if(!z||!raw[0])return;
  auto ds=texture(z.Get());if(!ds)return;
  D3D11_DEPTH_STENCIL_VIEW_DESC zv;z->GetDesc(&zv);
  if(zv.Format!=DXGI_FORMAT_D32_FLOAT_S8X24_UINT)return;
  if(n==2&&state==overlay&&r.full&&(r.onFoot||r.panels.shipView)&&ds==depth&&texture(raw[0])==surfaces[3]&&raw[1]){
   scatterTarget=true;
   return;
  }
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
    surfaces=current;depth=ds;r.begin();mappedTriangles=0;state=geometry;
   }else if(state!=geometry||depth!=ds||surfaces!=current)return reject();
   mainPass=true;
  }else if(n==2&&(state==geometry||state==lit)&&ds==depth&&texture(raw[0])==surfaces[3]){
   if(state==geometry)seal();
   auto aux=texture(raw[1]);
   if(!aux)return reject();
   D3D11_TEXTURE2D_DESC desc;aux->GetDesc(&desc);
   if(desc.Format!=DXGI_FORMAT_R16_TYPELESS&&desc.Format!=DXGI_FORMAT_R16_FLOAT)return reject();
   environmentPending=false;
   lighting=true;
  }else if(n==1&&state!=waiting&&texture(raw[0])==surfaces[3]){
   if(ds!=depth||state==geometry)return reject();
   if(state==lit && environmentPending){
    environmentPending=false;
    r.c->CopyResource(r.envAfter.texture.Get(),surfaces[3].Get());
    r.hasEnvironment=true;
   }
   if(state==lit)r.shadeCockpit(depth.Get());
   hdr=true;state=overlay;
  }
 }
 // Bind the stream-output variant to the lifetime of the exact VS object.
 static constexpr GUID streamId{0x97837aea,0xc41d,0x4d38,{0x82,0x65,0x71,0x40,0x36,0x31,0xc3,0x07}};
 ComPtr<ID3D11GeometryShader> variant(UINT uv,ID3D11VertexShader* vs){
  GUID key=streamId;key.Data1+=uv;
  if(!vs)return {};
  ComPtr<ID3D11GeometryShader> result;
  UINT bytes=sizeof(ID3D11GeometryShader*);
  if(SUCCEEDED(vs->GetPrivateData(key,&bytes,result.GetAddressOf())))return result;
  bytes=0;
  if(FAILED(vs->GetPrivateData(kEdpeVertexBytecodeGuid,&bytes,nullptr))||!bytes||bytes>4194304)return {};
  std::vector<BYTE> code(bytes);
  if(FAILED(vs->GetPrivateData(kEdpeVertexBytecodeGuid,&bytes,code.data())))return {};
  ComPtr<ID3D11Device> d;vs->GetDevice(&d);
  try{result=Stream::passthrough(d.Get(),code.data(),bytes,uv);}
  catch(const std::runtime_error&){return {};}
  vs->SetPrivateDataInterface(key,result.Get());
  return result;
 }
 // Path38/Ereignisse.csv. Track actual dependencies across unrelated draws.
 struct Post {
  UINT step=0;
  Tex last,levels[5];
 } post;
 void observePost(UINT n){
  auto c=r.c.Get();
  ComPtr<ID3D11PixelShader> ps;c->PSGetShader(&ps,nullptr,nullptr);
  Digest key{};UINT bytes=16;
  if(!ps||FAILED(ps->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,key.data()))||bytes!=16)return;
  constexpr Digest extract=digest("1a45f34f8b24fecbfe1c6718f2ea28a2"),
   down=digest("0ca60686926cfca3681e0cd8d6d57af0"),up=digest("a8315337a4e8ce48430b83aa08abc177"),
   tone=digest("b3827106d9b33668536d7b232b155755"),out=digest("8702eecf01219b32cb9e169a2a19011f");
  UINT i=post.step;
  if(key!=(i==0?extract:i<5?down:i<9?up:i==9?tone:out))return;
  auto input=[&](UINT slot){
   ComPtr<ID3D11ShaderResourceView> view;c->PSGetShaderResources(slot,1,&view);
   ComPtr<ID3D11Resource> res;if(view)view->GetResource(&res);
   return res;
  };
  if(input(i==9?2:0).Get()!=(i?post.last:surfaces[3]).Get())return;
  ComPtr<ID3D11RenderTargetView> view;c->OMGetRenderTargets(1,&view,nullptr);
  if(!view)return reject();
  ComPtr<ID3D11Resource> res;view->GetResource(&res);
  Tex target;if(FAILED(res.As(&target)))return reject();
  D3D11_TEXTURE2D_DESC d{};target->GetDesc(&d);
  UINT shift=i<5?i+1:i<9?9-i:0;
  if(d.Width!=(frameWidth>>shift)||d.Height!=(frameHeight>>shift)||d.SampleDesc.Count!=1||
     d.ArraySize!=1||d.MipLevels!=1||n!=(i<9?6u:i==9?3u:4u))return reject();
  ComPtr<ID3D11BlendState> blend;c->OMGetBlendState(&blend,nullptr,nullptr);
  D3D11_BLEND_DESC bs{};if(blend)blend->GetDesc(&bs);
  auto b=bs.RenderTarget[0];
  if(blend&&b.RenderTargetWriteMask!=15)return reject();
  if(i>=5&&i<=7){
   if(target!=post.levels[8-i]||!b.BlendEnable||b.SrcBlend!=D3D11_BLEND_ONE||
      b.DestBlend!=D3D11_BLEND_ONE||b.BlendOp!=D3D11_BLEND_OP_ADD)return reject();
  }else if(b.BlendEnable)return reject();
  if(i<9&&d.Format!=DXGI_FORMAT_R11G11B10_FLOAT)return reject();
  if(i==9){
   auto lut=input(0);
   ComPtr<ID3D11Texture3D> volume;
   if(!lut||FAILED(lut.As(&volume))||input(1).Get()!=surfaces[3].Get())return reject();
  }
  if(i==0&&!nativeHud){
   D3D11_TEXTURE2D_DESC src{};surfaces[3]->GetDesc(&src);
   if(src.Format!=DXGI_FORMAT_R11G11B10_FLOAT||!ready())return reject();
   r.trace(surfaces[3].Get());
  }
  if(!i&&r.allowFG)r.fg.snapshot(r.c.Get(),surfaces[3].Get());
  if(i<5)post.levels[i]=target;
  post.last=target;++post.step;
 }
 // Replay atlas spots and the native local spotlight pass measured at the hangar windows. The auxiliary
 // MRT stays unbound so neither its energy nor the stencil is updated twice.
 template<class Draw> bool nativeSpots(Draw& original,UINT instances){
  ComPtr<ID3D11PixelShader> ps;
  r.c->PSGetShader(&ps,nullptr,nullptr);
  Digest id{};UINT bytes=16;
  if(!ps||FAILED(ps->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,id.data()))||
     bytes!=16)return false;
  const bool local=id==digest("81152878c53d1bd6687a5ce8cb5a5db5");
  if(!local&&id!=digest("1bb03ab152e3ecfd12e58aeec1c9dad3"))return false;
  if(local){
   ComPtr<ID3D11VertexShader> vs;
   r.c->VSGetShader(&vs,nullptr,nullptr);
   Digest v{};bytes=16;
   if(!vs||FAILED(vs->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,v.data()))||
      bytes!=16||v!=digest("876da9265bf85c875435444fb7b5dd0c"))return false;
  }
  ComPtr<ID3D11BlendState> blend;
  ComPtr<ID3D11DepthStencilState> ds;
  r.c->OMGetBlendState(&blend,nullptr,nullptr);
  r.c->OMGetDepthStencilState(&ds,nullptr);
  if(!blend||!ds)return false;
  D3D11_BLEND_DESC bs{};blend->GetDesc(&bs);
  const auto& b=bs.RenderTarget[0];
  if(!b.BlendEnable||b.SrcBlend!=D3D11_BLEND_ONE||b.DestBlend!=D3D11_BLEND_ONE||
     b.BlendOp!=D3D11_BLEND_OP_ADD||(b.RenderTargetWriteMask&7)!=7)return false;
  D3D11_DEPTH_STENCIL_DESC d{};ds->GetDesc(&d);
  auto keep=[](const D3D11_DEPTH_STENCILOP_DESC& f){
   return f.StencilFailOp==D3D11_STENCIL_OP_KEEP&&f.StencilDepthFailOp==D3D11_STENCIL_OP_KEEP&&f.StencilPassOp==D3D11_STENCIL_OP_KEEP;
  };
  if((d.DepthEnable&&d.DepthWriteMask!=D3D11_DEPTH_WRITE_MASK_ZERO)||
     (d.StencilEnable&&d.StencilWriteMask&&(!keep(d.FrontFace)||!keep(d.BackFace))))return false;
  ID3D11RenderTargetView* saved[2]{};
  ComPtr<ID3D11DepthStencilView> z;
  r.c->OMGetRenderTargets(2,saved,&z);
  ComPtr<ID3D11RenderTargetView> a,aux;a.Attach(saved[0]);aux.Attach(saved[1]);
  if(!a||!aux||!z||texture(a.Get())!=surfaces[3]||texture(z.Get())!=depth)return false;
  if(!r.hasCones){
   const float zero[4]{};
   r.c->ClearRenderTargetView(r.coneTarget.Get(),zero);
   r.hasCones=true;
  }
  auto bind=[&](ID3D11RenderTargetView** views){
   r.c->OMSetRenderTargetsAndUnorderedAccessViews(2,views,z.Get(),2,D3D11_KEEP_UNORDERED_ACCESS_VIEWS,nullptr,nullptr);
  };
  ID3D11RenderTargetView* isolated[]={r.coneTarget.Get(),nullptr};
  r.filterPass=true;
  bind(isolated);
  try{original();}catch(...){bind(saved);r.filterPass=false;throw;}
  bind(saved);r.filterPass=false;
  if(local)r.grid.spots+=instances; // Preserve the portal detector without duplicating light.
  return true;
 }
 template<class Draw> void draw(UINT vertices,UINT instances,Draw original,UINT first=0,UINT start=0,INT baseVertex=0){
  if(compareNative){original();return;}

  if(state==overlay&&!hdr&&post.step<11&&instances==1&&
     vertices==(post.step<9?6u:post.step==9?3u:4u))observePost(vertices);
  if(post.step||nativeHud){
   if(nativeHud&&hdr&&!post.step)++lateDraws;
   original();
   return;
  }
  if(state==geometry&&mainPass){
   if(vertices==3&&instances==1&&boundPhase(r.c.Get())==Phase::screen){
    original();return;
   }
   ComPtr<ID3D11VertexShader> vs;r.c->VSGetShader(&vs,nullptr,nullptr);
  r.tri.lastPS={};r.tri.terrainSurface=false;
   UINT uv=r.full && vertices && vertices%3==0 && instances && vertices<=(r.stream.capacity-r.stream.count)/instances ?
      r.tri.capture(r.c.Get(),r.isolated.Get(),r.stream.count/3,vertices/3*instances,vs.Get()):0;
  // RenderDoc pixel histories 18864:4073, 33411:3671, 40621:3432.
   if(r.tri.lastVS==digest("63c2b29c9eb3c9e2c80f95722c267772")&&
      r.tri.lastPS==digest("6dffd316786bedf4db064b09dd836f88"))r.planet.diskDraw=true;
   bool terrain=instances==1&&r.tri.lastVS==digest("fd6fc109e34e797143969d2b2d3ce076")&&
     (r.tri.lastPS==digest("7931ab1a213233091bb0bded33ab4b50")||
      r.tri.lastPS==digest("f80dfe30442fc47605997a2609d23a4b")||
      r.tri.lastPS==digest("3f8788248a2a09f9d6d09a5d116cd20f"));
   r.planet.trackTerrain(r.c.Get(),surfaces[0].Get(),terrain||r.tri.terrainSurface,r.isolated.Get());
   auto gs=variant(uv,vs.Get());

   bool captured=r.stream.observe(r.c.Get(),gs.Get(),vertices,instances,original,uv);
   if(!captured)reject();
   else if(r.full&&(!uv||r.tri.data[7]==256)){
    const UINT n=vertices/3*instances;
    UINT kind=uv?r.tri.data[0]:~0u;
    if(!uv){
     // An unbound material says nothing about opacity. Only depth writers
     // may stand in for a solid or block a light. Null state writes depth.
     ComPtr<ID3D11DepthStencilState> ds;
     r.c->OMGetDepthStencilState(&ds,nullptr);
     if(ds){
      D3D11_DEPTH_STENCIL_DESC stateDesc{};
      ds->GetDesc(&stateDesc);
      if(!stateDesc.DepthEnable||stateDesc.DepthWriteMask==D3D11_DEPTH_WRITE_MASK_ZERO)
       kind=43; // nonblocking, colour already composited in the MRTs
     }
    }
    r.tri.ranges.add(r.stream.count/3-n,n,kind);
   }else if(uv){
    if(!r.tri.defer())r.tri.finish(r.c.Get(),r.stream.idSource.Get());
   }
  }else{
   if(lateTarget&&state==overlay)r.panels.captureLate(r.c.Get(),lateTarget.Get());
   // FRA Depot: six on/off pairs. Keep the original shadowed light draw and
   // both MRTs intact. Only its incremental HDR contribution enters DX12.
   if(lighting && state==lit && vertices==84 && instances && r.active && r.full && !r.hasHeadlight){
    ComPtr<ID3D11VertexShader> vs;
    r.c->VSGetShader(&vs,nullptr,nullptr);
    Digest v{},p{};UINT bytes=16;
    if(vs && SUCCEEDED(vs->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,v.data())) &&
       bytes==16 && v==digest("524cd605625bcf4340580c246283c619")){
     ComPtr<ID3D11PixelShader> ps;r.c->PSGetShader(&ps,nullptr,nullptr);
     bytes=16;
     if(ps && SUCCEEDED(ps->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,p.data())) &&
        bytes==16 && p==digest("7642e12db943c7dc7cc8134aa9905af9")){
      r.c->CopyResource(r.headBefore.texture.Get(),surfaces[3].Get());
      original();
      r.c->CopyResource(r.headAfter.texture.Get(),surfaces[3].Get());
      r.hasHeadlight=true;
      return;
     }
    }
   }
   if(lighting&&state==lit&&vertices==84&&instances&&r.onFoot&&r.full&&r.active&&
      (r.lightBits&16)&&r.grid.count&&nativeSpots(original,instances)){
    original();return; // omit exactly this batch from the DXR grid
   }
   if(lighting)light(vertices,instances,first);
   // Native scattering writes HDR + auxiliary after the first sky snapshot.
   // Defer the snapshot across repeated layers, stopping before HUD/effects.
   if(scatterTarget&&r.panels.effects&&!flare&&!r.panels.next&&instances&&vertices&&
      boundPhase(r.c.Get())==Phase::scatterMrt){
    original();scatterPending=true;++scatterCount;return;
   }
   if(state!=overlay||!hdr){original();return;}
   auto kind=boundPhase(r.c.Get());
   if(scatterPending&&kind!=Phase::scatterResolve){
    scatterPending=false;
    if(!flare&&!r.panels.next&&r.panels.effects){
     if(!r.planet.ready)
      r.planet.finishTerrain(r.c.Get(),r.isolated.Get(),surfaces[3].Get(),r.lights.maps[0].texture.Get(),r.albedo.texture.Get());
     if(!r.planet.terrainReady)r.c->CopyResource(r.panels.skyTarget.Get(),surfaces[3].Get());
     // Atmos062 EID 12325. Leave visor, cockpit and subsequent HDR
     // composites in the game's original order over the traced scene.
     if(!panel&&r.active&&r.materials&&r.stream.count&&!r.hasFlare){
      r.trace(surfaces[3].Get(),true);
      nativeHud=panel=true;
      original();return;
     }
    }
   }
   if(kind==Phase::terrainEnd&&vertices==3168&&instances==1&&r.panels.effects&&!flare&&!r.panels.next)
    r.planet.finishTerrain(r.c.Get(),r.isolated.Get(),surfaces[3].Get(),r.lights.maps[0].texture.Get(),r.albedo.texture.Get());
   // 129543 EIDs 21207/14: station digits. 110837 EID 3868 precedes
   // the animated graph at 3879. Keep the live DSV and all subsequent draws.
   bool digits=kind==Phase::signage&&vertices==36;
   if(digits){
    ComPtr<ID3D11ShaderResourceView> srv;
    r.c->PSGetShaderResources(1,1,&srv);
    ComPtr<ID3D11Resource> res;ComPtr<ID3D11Texture2D> tex;
    if(srv)srv->GetResource(&res);
    if(res)res.As(&tex);
    D3D11_TEXTURE2D_DESC t{};if(tex)tex->GetDesc(&t);
    digits=t.Width==128&&t.Height==128&&t.Format==DXGI_FORMAT_BC1_TYPELESS;
   }
   // The projected field and its vertical lines precede the number.
   // Their mesh size varies between station views and the carrier.
   bool padLight=kind==Phase::padLight&&vertices&&vertices%3==0;
   // These passes attenuate destination RGB. Preserve the original ordering
   // and execute once over the traced surface instead of replaying additively.
   bool alpha=(kind==Phase::alphaBatch||kind==Phase::alphaTrail)&&vertices!=0;
   // Front and side views can omit the standard 19296-index panel. Finish DXR before
   // the first cockpit overlay so the game composites its menus exactly once.
   const bool cockpitHud=r.panels.cockpitHud() && !r.planet.pending && vertices &&
      (kind==Phase::panel || kind==Phase::displayBase || kind==Phase::cabin ||
       (kind==Phase::instruments && vertices==6));
   const bool jumpHud=cockpitHud&&r.panels.shipView&&!r.panels.effects;
   if((cockpitHud||alpha||padLight||digits||(kind==Phase::displayBase&&vertices==9126)||(kind==Phase::panel&&vertices==19296))&&instances==1&&(r.panels.effects||jumpHud)&&
      !r.panels.next&&!flare&&!panel&&r.active&&r.materials&&r.stream.count){
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11DepthStencilView> z;
    r.c->OMGetRenderTargets(1,&target,&z);
    ComPtr<ID3D11BlendState> blend;r.c->OMGetBlendState(&blend,nullptr,nullptr);
    D3D11_BLEND_DESC bs{};if(blend)blend->GetDesc(&bs);
    const auto& b=bs.RenderTarget[0];
    D3D11_TEXTURE2D_DESC desc{};surfaces[3]->GetDesc(&desc);
    bool safe=true;
    if(alpha){
     ComPtr<ID3D11DepthStencilState> ds;
     r.c->OMGetDepthStencilState(&ds,nullptr);
     D3D11_DEPTH_STENCIL_DESC stateDesc{};
     if(ds)ds->GetDesc(&stateDesc);
     safe=ds&&stateDesc.DepthEnable&&stateDesc.DepthWriteMask==D3D11_DEPTH_WRITE_MASK_ZERO&&
          !r.planet.pending;
    }
    if(safe&&texture(target.Get())==surfaces[3]&&texture(z.Get())==depth&&
       desc.Format==DXGI_FORMAT_R11G11B10_FLOAT&&((cockpitHud&&b.BlendEnable&&(b.RenderTargetWriteMask&7)==7&&b.BlendOp==D3D11_BLEND_OP_ADD)||
       (b.BlendEnable&&
       b.SrcBlend==(alpha?D3D11_BLEND_ONE:D3D11_BLEND_SRC_ALPHA)&&b.DestBlend==D3D11_BLEND_INV_SRC_ALPHA&&
       b.BlendOp==D3D11_BLEND_OP_ADD&&b.RenderTargetWriteMask==((digits||padLight||kind==Phase::alphaTrail)?7:15)))){
     if(!r.planet.ready && r.planet.batch==PlanetLayer::closed)
      r.planet.finishTerrain(r.c.Get(),r.isolated.Get(),surfaces[3].Get(),r.lights.maps[0].texture.Get(),r.albedo.texture.Get());
     if(r.planet.diskDraw&&!r.planet.ready)
      r.planet.finish(r.c.Get(),r.isolated.Get(),surfaces[3].Get(),depth.Get(),true);
     // Hyperspace omits the usual sky pass. Capture before the HUD so
     // projected instruments are drawn over the finished cockpit.
     if(jumpHud&&!captureJumpSky()){original();return;}
     r.trace(surfaces[3].Get(),true);
     nativeHud=panel=true;
     original();return;
    }
   }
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
   // Only adjacent, depth-tested cloud and atmosphere draws are eligible.
   // Scratch is private to the planet pass.
   bool finishPlanet=r.planet.pending && !flare && kind==Phase::air && vertices==15360 && instances==1;
   r.planet.pending=false;
   if(r.full && r.panels.effects && !flare && !r.planet.ready &&
      // Same signed cloud/air pair at all observed LODs, from 144 to 147456.
      kind==Phase::clouds && instances==1 && vertices && vertices%3==0){
    r.c->CopyResource(r.panels.planetScratch.Get(),surfaces[3].Get());
    r.planet.pending=true;
   }
   original();
   if(finishPlanet)r.planet.finish(r.c.Get(),r.isolated.Get(),surfaces[3].Get(),depth.Get());
   // Preserve the actual DSV for depth-tested draws and subsequent game draws.
   // Keep the original depth SRV, constants, viewport, geometry and instance offsets.
   if(r.full && r.panels.effects && !flare && instances &&
      ((kind==Phase::sprites&&vertices==6)||
       (kind==Phase::glow&&vertices==1800&&instances==1)||
       (kind==Phase::streaks&&vertices==3072&&instances==1)||
       (kind==Phase::volume&&vertices==384)||(kind==Phase::beam&&vertices==6)||
       (instances==1 && ((kind==Phase::halo&&vertices==6)||(kind==Phase::limb&&vertices==600)||
                         (kind==Phase::arcs&&vertices%3==0))))){
    ComPtr<ID3D11BlendState> blend;
    r.c->OMGetBlendState(&blend,nullptr,nullptr);
    D3D11_BLEND_DESC bs{};
    if(blend)blend->GetDesc(&bs);
    const auto& b=bs.RenderTarget[0];
    if(b.BlendEnable && b.SrcBlend==(kind==Phase::glow?D3D11_BLEND_ONE:D3D11_BLEND_SRC_ALPHA) && b.DestBlend==D3D11_BLEND_ONE &&
       b.BlendOp==D3D11_BLEND_OP_ADD && (b.RenderTargetWriteMask&7)==7){
     ComPtr<ID3D11RenderTargetView> saved;
     ComPtr<ID3D11DepthStencilView> savedDepth;
     r.c->OMGetRenderTargets(1,&saved,&savedDepth);
     bool safe=true;
     if(kind==Phase::sprites||kind==Phase::glow||kind==Phase::streaks){
      ComPtr<ID3D11DepthStencilState> stateDS;r.c->OMGetDepthStencilState(&stateDS,nullptr);
      D3D11_DEPTH_STENCIL_DESC ds{};if(stateDS)stateDS->GetDesc(&ds);
      safe=savedDepth&&texture(savedDepth.Get())==depth&&ds.DepthEnable&&ds.DepthWriteMask==D3D11_DEPTH_WRITE_MASK_ZERO&&
           (!ds.StencilEnable||!ds.StencilWriteMask);
     }
     if(safe&&saved && texture(saved.Get())==surfaces[3]){
      auto bind=[&](ID3D11RenderTargetView* target){
       r.c->OMSetRenderTargetsAndUnorderedAccessViews(1,&target,savedDepth.Get(),1,D3D11_KEEP_UNORDERED_ACCESS_VIEWS,nullptr,nullptr);
      };
      if(!r.hasCones){
       const float black[4]{};
       r.c->ClearRenderTargetView(r.coneTarget.Get(),black);
       r.hasCones=true;
      }
      bind(r.coneTarget.Get());
      try{original();}catch(...){bind(saved.Get());throw;}
      bind(saved.Get());
     }
    }
   }
   if(state==rejected)return;
   if(kind==Phase::panel||(kind==Phase::cabin&&vertices==3444&&!panel)){
    if(flare||panel)return reject();
    panel=kind==Phase::panel;
    r.panels.next=0;phase(0);
   }else if((kind==Phase::effects||kind==Phase::atmosphere)&&!r.panels.next&&vertices==6&&instances==1){
    r.c->CopyResource(r.panels.skyTarget.Get(),surfaces[3].Get());
    r.panels.effects=true;
   }else if(kind==Phase::flare){
    flare=true;r.hasFlare=true;
    phase(2); // Before the service menu clear or any later HUD draw.
    // Composite opaque services on black before the first post-flare HUD draw.
    // Subtracting the cockpit later cannot recover opaque, dark menu pixels.
    if(servicesFocus && servicesFocus()){
     ComPtr<ID3D11RenderTargetView> view;
     r.c->OMGetRenderTargets(1,&view,nullptr);
     const float black[4]{};
     if(view && texture(view.Get())==surfaces[3]){
      serviceClear=true;
      r.c->ClearRenderTargetView(view.Get(),black);
     }
    }
    phase(3);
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
  if(vertices==84||vertices==14){
   ComPtr<ID3D11PixelShader> ps;r.c->PSGetShader(&ps,nullptr,nullptr);
   Digest p{};UINT bytes=16;
   if(ps&&SUCCEEDED(ps->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,p.data()))&&bytes==16){
    if(vertices==84&&p==digest("81152878c53d1bd6687a5ce8cb5a5db5"))r.grid.spots+=instances;
    if(vertices==14&&p==digest("b7ba1b05748956cfa8842a3852455a4e"))r.grid.points+=instances;
   }
  }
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
  environmentPending=false;
  if(state!=geometry||!r.stream.count)return reject();
  if(r.full){
   r.tri.publishLinks(r.c.Get(),r.stream.idSource.Get());
  }
  r.planet.trackTerrain(r.c.Get(),surfaces[0].Get(),false,r.isolated.Get());
  r.inputs(surfaces[1].Get(),{surfaces[0],surfaces[2],surfaces[3]});state=lit;
 }
 void phase(int j){
  if(j>=0&&!r.panels.snapshot(r.c.Get(),j,surfaces[3].Get()))reject();
 }
 bool captureJumpSky(){
   if(!surfaces[3]||!r.panels.skyTarget)return false;
   D3D11_TEXTURE2D_DESC src{},dst{};
   surfaces[3]->GetDesc(&src);r.panels.skyTarget->GetDesc(&dst);
   if(src.Width!=dst.Width||src.Height!=dst.Height||src.Format!=dst.Format||
      src.SampleDesc.Count!=1||src.MipLevels!=1||src.ArraySize!=1)return false;
   r.c->CopyResource(r.panels.skyTarget.Get(),surfaces[3].Get());
   r.panels.effects=true;
   return true;
 }
 bool ready(){
  closeHud();
  if(state!=overlay||!r.active||!r.materials||!r.stream.count)return false;
  if(!flare&&!r.panels.effects&&r.panels.shipView&&r.panels.next==1)
   if(!captureJumpSky())return false;
  // No flare pass. Preserve effects and any subsequent HDR overlay.
  if(!flare&&r.panels.effects&&r.panels.next<=1){
   if(!r.panels.next){
    r.panels.next=1;
   }
   r.panels.next=3;phase(3);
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
