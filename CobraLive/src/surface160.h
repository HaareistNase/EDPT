struct Surface160 {
 ComPtr<ID3D11ComputeShader> cs,cs203;
 bool mask203=false;
 static constexpr UINT words203=360001+3840*2160/32;
 ComPtr<ID3D11UnorderedAccessView> sharedView198;
 bool directWrite198=false,logged198=false;
 ComPtr<ID3D11Texture2D> gpu,read,link164;
 // Packet in uints: count, 320x180 material probes, HUD depth, emitter triples.
 static constexpr UINT first191=1+320*180*4+480*270,capacity191=262144;
 ComPtr<ID3D11Buffer> packet191,stage191;
 ComPtr<ID3D11UnorderedAccessView> out191,counter200;
 ComPtr<ID3D11UnorderedAccessView> uav;
 ComPtr<ID3D11Texture2D> copies[5];
 bool queued=false,tracking=false;
 UINT snapshots=0;
 ComPtr<ID3D11DepthStencilView> gameZ197;
 ComPtr<ID3D11Texture2D> sources[5];
 ComPtr<ID3D11ShaderResourceView> views[5];
 ComPtr<ID3D11Texture2D> lightSource,lightCopy[2];
 ComPtr<ID3D11ShaderResourceView> lightView[2];
 bool measuring=false,measured=false;
 void endLight(ID3D11DeviceContext* dc){
  if(!measuring)return;
  dc->CopyResource(lightCopy[1].Get(),lightSource.Get());
  measuring=false;measured=true;
 }
 void lamp(ID3D11DeviceContext* dc,UINT64 ps){
  if(!tracking||queued||measured||!snapshots)return;
  switch(ps){
   case 0xc6e6e419da9f6fadull:case 0x50364c9d994141d5ull:case 0x3d8442d2fc1dcaddull:
   case 0x81812ef97fb4a361ull:case 0x70e6fca6cf692d2aull:case 0x2db678b6b558b604ull:case 0x1f64463b15189104ull:break;
   default:endLight(dc);return;
  }
  if(measuring)return;
  ComPtr<ID3D11RenderTargetView> rt;dc->OMGetRenderTargets(1,&rt,nullptr);if(!rt)return;
  D3D11_RENDER_TARGET_VIEW_DESC view{};rt->GetDesc(&view);
  if(view.Format!=DXGI_FORMAT_R11G11B10_FLOAT&&view.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT)return;
  ComPtr<ID3D11Resource> res;rt->GetResource(&res);lightSource.Reset();
  if(FAILED(res.As(&lightSource)))return;
  D3D11_TEXTURE2D_DESC t{},base{};lightSource->GetDesc(&t);copies[0]->GetDesc(&base);
  if(t.Width!=base.Width||t.Height!=base.Height||t.MipLevels!=1||t.ArraySize!=1||t.SampleDesc.Count!=1)return;
  t.Format=view.Format;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;t.MiscFlags=0;
  t.Usage=D3D11_USAGE_DEFAULT;t.CPUAccessFlags=0;
  ComPtr<ID3D11Device> dev;dc->GetDevice(&dev);
  for(int j=0;j<2;j++){
   D3D11_TEXTURE2D_DESC old{};if(lightCopy[j])lightCopy[j]->GetDesc(&old);
   if(old.Width!=t.Width||old.Height!=t.Height||old.Format!=t.Format||!lightView[j]){
    lightCopy[j].Reset();lightView[j].Reset();
    if(FAILED(dev->CreateTexture2D(&t,nullptr,&lightCopy[j]))||FAILED(dev->CreateShaderResourceView(lightCopy[j].Get(),nullptr,&lightView[j])))return;
   }
  }
  dc->CopyResource(lightCopy[0].Get(),lightSource.Get());measuring=true;
 }
#include "volume166.h"
#include "hud166.h"
 void reset(){
  volumeCount=volumeBytes=0;hudTarget166.Reset();
  measuring=measured=false;lightSource.Reset();
  gameZ197.Reset();
  queued=tracking=false;snapshots=0;
  for(auto& t:sources)t.Reset();
 }
 // Snapshot the previous pass before its targets are repurposed.
 void boundary(ID3D11DeviceContext* dc,ID3D11RenderTargetView* next209,bool keep209){
  endHud166(dc);
  if(!tracking||queued)return;
  ComPtr<ID3D11RenderTargetView> current;
  dc->OMGetRenderTargets(1,&current,nullptr);
  if(!current)return;
  ComPtr<ID3D11Resource> res;current->GetResource(&res);
  if(res.Get()!=sources[0].Get())return;
  // The same G-buffer remains bound. Capture it only on actual departure.
  // The first snapshot is needed by lamp() even on a redundant bind.
  if(snapshots && (keep209 || current.Get()==next209)){++saved209;return;}
  for(int i=0;i<5;i++)dc->CopyResource(copies[i].Get(),sources[i].Get());
  ++snapshots;
 }
 UINT attempts=0,reports=0,saved209=0;
 void material(ID3D11Device* dev,ID3D11DeviceContext* dc,ID3D11DeviceContext* deferred,UINT64 ps){
  if(queued||tracking)return;
  if(ps!=36672105848335512ull && ps!=4771412617016934815ull && ps!=3222339075256094345ull)return;
  ++attempts;
  capture(dev,dc,deferred);
 }
 bool init(ID3D11Device* dev){
  static const char code[]=R"(
Texture2D<float4> normal:register(t0),base:register(t1),spec:register(t2),emit:register(t3);
Texture2D<float3> radiance:register(t7);
Texture2D<float> depth:register(t4);
Texture2D<float4> beforeLight:register(t5),afterLight:register(t6);
uint hdr165(float3 v){
 v=clamp(v,0,65408);
 float peak=max(v.x,max(v.y,v.z));
 if(peak<1e-7)return 0;
 uint exponent=(uint)clamp(16+floor(log2(peak)),0,31);
 uint3 m=min(511u,(uint3)round(v*exp2(24.-float(exponent))));
 return m.x|(m.y<<9)|(m.z<<18)|(exponent<<27);
}
RWBuffer<uint> compact191:register(u1);
RWTexture2D<uint4> result:register(u0);
void store164(uint2 p,uint v){result[p]=(v>>uint4(0,8,16,24))&255;}
uint pack3(float3 x,uint bits){
 uint3 c=round(saturate(x)*((1u<<bits)-1));
 return c.x|(c.y<<bits)|(c.z<<(2*bits));
}
// Six words per pixel, transposed into contiguous UAV writes. 64 divides
// both the input scanline and the 2560-record transport row.
groupshared uint row200[384],bits203[2];
[numthreads(64,1,1)]
void main(uint3 id:SV_DispatchThreadID,uint lane:SV_GroupIndex){
 uint w,h;depth.GetDimensions(w,h);
 // Six RGBA8 words per sample, 2560 records per transport row.
 // The seventh word lives in a separate HDR plane after 3240 rows.
 uint ri=id.y*3840+id.x;
 uint2 pos=uint2(((ri-lane)%2560)*6,ri/2560);
 int3 px=int3(min(uint2(w-1,h-1),uint2((id.xy+.5)*float2(w/3840.,h/2160.))),0);
 float z187=depth.Load(px);
 float3 nr=normal.Load(px).rgb,al=base.Load(px).rgb,sp=spec.Load(px).rgb;
 float3 em=emit.Load(px).rgb,energy=max(0,afterLight.Load(px).rgb-beforeLight.Load(px).rgb);
 store164(uint2(ri%15360,3240+ri/15360),hdr165(radiance.Load(px)));
#ifdef MASK203
 if(lane<2)bits203[lane]=0;
#endif
 uint b200=lane*6;
 row200[b200]=asuint(z187);
 row200[b200+1]=pack3(nr,10);
 row200[b200+2]=pack3(al,8);
 row200[b200+3]=pack3(sp,8);
 uint e191=hdr165(em),energy191=hdr165(energy);
 row200[b200+4]=e191;row200[b200+5]=energy191;
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(uint word=0;word<6;++word){
  uint offset=lane+64*word;
  store164(pos+uint2(offset,0),row200[offset]);
 }
 if(all(id.xy%12==6)){
  uint j=1+4*((id.y/12)*320+id.x/12);
  compact191[j]=asuint(z187);compact191[j+1]=pack3(nr,10);
  compact191[j+2]=pack3(al,8);compact191[j+3]=energy191;
 }
 // HUD depth is no longer consumed. Keep the existing mask offset.
 // Conservative prefilter. The original CPU tests still decide inclusion.
 uint peak191=max(e191&511u,max((e191>>9)&511u,(e191>>18)&511u));
 if(z187>4e-7 && z187<=1 && peak191*exp2(float(e191>>27)-24.)>.049){
#ifdef MASK203
  InterlockedOr(bits203[lane/32],1u<<(lane%32));
 }
 GroupMemoryBarrierWithGroupSync();
 if(lane<2){
  uint mask=bits203[lane];
  compact191[360001+ri/32+lane]=mask;
  if(mask)InterlockedAdd(compact191[0],countbits(mask));
#else
  uint slot191;
  InterlockedAdd(compact191[0],1,slot191);
  if(slot191<262144){
   uint j=360001+3*slot191;
   compact191[j]=ri;compact191[j+1]=asuint(z187);compact191[j+2]=e191;
  }
#endif
 }
})";
  auto lib=GetModuleHandleW(L"d3dcompiler_47.dll");if(!lib)return false;
  auto compile=reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(lib,"D3DCompile"));
  ComPtr<ID3DBlob> b,err;
  if(!compile||FAILED(compile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&b,&err))){
   if(err)log((const char*)err->GetBufferPointer());return false;
  }
  D3D_SHADER_MACRO defs203[]={{"MASK203","1"},{nullptr,nullptr}};
  ComPtr<ID3DBlob> masked203;
  if(FAILED(compile(code,sizeof(code)-1,nullptr,defs203,nullptr,"main","cs_5_0",0,0,&masked203,nullptr)) ||
     FAILED(dev->CreateComputeShader(masked203->GetBufferPointer(),masked203->GetBufferSize(),nullptr,&cs203)))return false;
  D3D11_TEXTURE2D_DESC bd{};bd.Width=15360;bd.Height=3780;
  bd.MipLevels=bd.ArraySize=bd.SampleDesc.Count=1;bd.Format=DXGI_FORMAT_R8G8B8A8_UINT;
  bd.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
  if(FAILED(dev->CreateTexture2D(&bd,nullptr,&gpu)))return false;
  if(FAILED(dev->CreateUnorderedAccessView(gpu.Get(),nullptr,&uav)))return false;
  bd.BindFlags=0;bd.Usage=D3D11_USAGE_STAGING;bd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  if(FAILED(dev->CreateTexture2D(&bd,nullptr,&read)))return false;
  D3D11_BUFFER_DESC extra{};
  extra.ByteWidth=4*(first191+3*capacity191);extra.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
  D3D11_UNORDERED_ACCESS_VIEW_DESC view{};
  view.Format=DXGI_FORMAT_R32_UINT;view.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
  view.Buffer.NumElements=extra.ByteWidth/4;
  if(FAILED(dev->CreateBuffer(&extra,nullptr,&packet191)) ||
     FAILED(dev->CreateUnorderedAccessView(packet191.Get(),&view,&out191)))return false;
  // Every fixed entry and every emitted record is overwritten by capture.
  view.Buffer.NumElements=1;
  if(FAILED(dev->CreateUnorderedAccessView(packet191.Get(),&view,&counter200)))return false;
  extra.BindFlags=0;extra.Usage=D3D11_USAGE_STAGING;extra.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  if(FAILED(dev->CreateBuffer(&extra,nullptr,&stage191)))return false;
  return SUCCEEDED(dev->CreateComputeShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&cs));
 }
 bool capture(ID3D11Device* dev,ID3D11DeviceContext* dc,ID3D11DeviceContext* deferred){
  ID3D11RenderTargetView* raw[4]{};ComPtr<ID3D11DepthStencilView> ds;
  dc->OMGetRenderTargets(4,raw,&ds);
  ComPtr<ID3D11RenderTargetView> rt[4];for(int i=0;i<4;i++)rt[i].Attach(raw[i]);
  if(!ds||!rt[3])return false;
  D3D11_DEPTH_STENCIL_VIEW_DESC dv{};ds->GetDesc(&dv);
  if(dv.Format!=DXGI_FORMAT_D32_FLOAT_S8X24_UINT)return false;
  DXGI_FORMAT fmt[]={DXGI_FORMAT_R10G10B10A2_UNORM,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_R11G11B10_FLOAT,DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS};
  for(auto& v:views)v.Reset();
  UINT w=0,h=0;
  for(int i=0;i<5;i++){
   ComPtr<ID3D11Resource> res;
   if(i==4)ds->GetResource(&res);
   else{
    if(!rt[i])return false;
    D3D11_RENDER_TARGET_VIEW_DESC v{};rt[i]->GetDesc(&v);
    if(v.Format!=fmt[i])return false;
    rt[i]->GetResource(&res);
   }
   ComPtr<ID3D11Texture2D> t;if(FAILED(res.As(&t)))return false;
   D3D11_TEXTURE2D_DESC desc{};t->GetDesc(&desc);
   if(!i){w=desc.Width;h=desc.Height;}
   if(w<1920||h<1080||w!=desc.Width||h!=desc.Height||desc.ArraySize!=1||desc.SampleDesc.Count!=1)return false;
   {
    if(desc.MipLevels!=1)return false;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;desc.MiscFlags=0;
    desc.Usage=D3D11_USAGE_DEFAULT;desc.CPUAccessFlags=0;
    desc.Format=i==4?DXGI_FORMAT_R32G8X24_TYPELESS:fmt[i];
    D3D11_TEXTURE2D_DESC old{};if(copies[i])copies[i]->GetDesc(&old);
    if(old.Width!=w||old.Height!=h){
     copies[i].Reset();if(FAILED(dev->CreateTexture2D(&desc,nullptr,&copies[i])))return false;
    }
    sources[i]=t;t=copies[i];
   }
   D3D11_SHADER_RESOURCE_VIEW_DESC s{};s.Format=fmt[i];s.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;s.Texture2D.MipLevels=1;
   if(FAILED(dev->CreateShaderResourceView(t.Get(),&s,&views[i])))return false;

  }
  if(!cs&&!init(dev))return false;
  if(dv.ViewDimension==D3D11_DSV_DIMENSION_TEXTURE2D && !dv.Texture2D.MipSlice && !(dv.Flags&D3D11_DSV_READ_ONLY_DEPTH))gameZ197=ds;
  tracking=true;return true;
 }
 ComPtr<ID3D11Texture2D> radianceCopy;
 ComPtr<ID3D11ShaderResourceView> radianceView;
 bool finish(ID3D11DeviceContext* dc,ID3D11DeviceContext* deferred){
  if(!tracking||!snapshots||queued)return false;
  tracking=false;
  endLight(dc);
  ComPtr<ID3D11ShaderResourceView> source198;
  ID3D11ShaderResourceView* input[8]{};
  ComPtr<ID3D11RenderTargetView> target;
  dc->OMGetRenderTargets(1,&target,nullptr);
  if(target){
   ComPtr<ID3D11Resource> res;target->GetResource(&res);
   ComPtr<ID3D11Texture2D> src;
   if(SUCCEEDED(res.As(&src))){
    D3D11_TEXTURE2D_DESC t{},g{};src->GetDesc(&t);copies[0]->GetDesc(&g);
    if(t.Width==g.Width&&t.Height==g.Height&&t.Format==DXGI_FORMAT_R11G11B10_FLOAT&&t.MipLevels==1&&t.ArraySize==1&&t.SampleDesc.Count==1){
     // The deferred list starts with ClearState, so an SRV-capable HUD
     // target can be read directly before composition.
     if(t.BindFlags&D3D11_BIND_SHADER_RESOURCE){
      ComPtr<ID3D11Device> device198;dc->GetDevice(&device198);
      if(SUCCEEDED(device198->CreateShaderResourceView(src.Get(),nullptr,&source198)))input[7]=source198.Get();
     }
     if(!input[7]){
     D3D11_TEXTURE2D_DESC old{};if(radianceCopy)radianceCopy->GetDesc(&old);
     if(!radianceView||old.Width!=t.Width||old.Height!=t.Height){
      ComPtr<ID3D11Device> dev;dc->GetDevice(&dev);
      t.BindFlags=D3D11_BIND_SHADER_RESOURCE;t.MiscFlags=0;t.Usage=D3D11_USAGE_DEFAULT;t.CPUAccessFlags=0;
      radianceCopy.Reset();radianceView.Reset();
      if(SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&radianceCopy)))
       dev->CreateShaderResourceView(radianceCopy.Get(),nullptr,&radianceView);
     }
     if(radianceView){dc->CopyResource(radianceCopy.Get(),src.Get());input[7]=radianceView.Get();}
     }
    }
   }
  }
  if(measured){input[5]=lightView[0].Get();input[6]=lightView[1].Get();}
  for(int i=0;i<5;i++)input[i]=views[i].Get();
  deferred->ClearState();if(!link164&&sync100::channel.open()){
   ComPtr<ID3D11Device> device;dc->GetDevice(&device);
   ComPtr<ID3D11Device1> d1;
   if(SUCCEEDED(device.As(&d1))&&SUCCEEDED(sync100::openGrid(d1.Get(),sync100::channel.data,link164.GetAddressOf()))){
    D3D11_TEXTURE2D_DESC desc{};link164->GetDesc(&desc);
    if(desc.Width!=15360||desc.Height!=3780||desc.Format!=DXGI_FORMAT_R8G8B8A8_UINT||desc.MipLevels!=1||desc.ArraySize!=1||desc.SampleDesc.Count!=1)link164.Reset();
   }
  }
  // Write into the shared DX12 texture when D3D11 exposes typed UAV stores.
  // Mapping the following staging copy still fences all writes before IPC.
  directWrite198=false;
  if(link164){
   if(!sharedView198){
    ComPtr<ID3D11Device> dev198;dc->GetDevice(&dev198);
    dev198->CreateUnorderedAccessView(link164.Get(),nullptr,&sharedView198);
   }
   if(sharedView198){
    ComPtr<ID3D11Resource> target198;sharedView198->GetResource(&target198);
    directWrite198=target198.Get()==link164.Get();
    if(!directWrite198)sharedView198.Reset();
   }
   if(!logged198){log(directWrite198?"V198 direct grid UAV":"V198 grid copy");logged198=true;}
  }else sharedView198.Reset();
  mask203=link164 && sync100::channel.data && sync100::channel.data->mask203==203;
  deferred->ClearState();deferred->CSSetShader(mask203?cs203.Get():cs.Get(),nullptr,0);
  deferred->CSSetShaderResources(0,8,input);ID3D11UnorderedAccessView* dest[]={directWrite198?sharedView198.Get():uav.Get(),out191.Get()};
  const UINT zeros[4]={};deferred->ClearUnorderedAccessViewUint(counter200.Get(),zeros);
  deferred->CSSetUnorderedAccessViews(0,2,dest,nullptr);deferred->Dispatch(60,2160,1);
  deferred->ClearState();
  if(link164){
   if(!directWrite198)deferred->CopyResource(link164.Get(),gpu.Get());
   // Map only this staging buffer. It follows the shared texture on the same queue.
   if(mask203){
    D3D11_BOX region{0,0,0,4*(1+320*180*4),1,1};
    deferred->CopySubresourceRegion(stage191.Get(),0,0,0,0,packet191.Get(),0,&region);
    region.left=4*first191;region.right=4*words203;
    deferred->CopySubresourceRegion(stage191.Get(),0,region.left,0,0,packet191.Get(),0,&region);
   }else deferred->CopyResource(stage191.Get(),packet191.Get());
  }else deferred->CopyResource(read.Get(),gpu.Get());
  ComPtr<ID3D11CommandList> list;if(FAILED(deferred->FinishCommandList(FALSE,&list)))return false;
  dc->ExecuteCommandList(list.Get(),TRUE);
  // Submit before publish and CPU bookkeeping. Map still fences this same frame.
  if(link164)dc->Flush();
  queued=true;return true;
 }
 void publish(ID3D11DeviceContext* dc){
  if(!sync100::channel.open())return;
  auto msg=sync100::channel.data;msg->world=0;
  UINT visible=0,colored=0;
  D3D11_MAPPED_SUBRESOURCE m{};
  const bool direct190=queued && link164;
  bool ready190=queued;
  if(direct190){
   timing190::stamp(timing190::MapIn);
   bool mapped=SUCCEEDED(dc->Map(stage191.Get(),0,D3D11_MAP_READ,0,&m));
   timing190::stamp(timing190::MapOut);
   if(mapped){
    UINT n=*static_cast<const UINT*>(m.pData);
    if(mask203 && n>3840*2160){log("V203 invalid emitter count");dc->Unmap(stage191.Get(),0);return;}
    if(mask203 || n<=capacity191){
     timing190::stamp(timing190::CopyIn);
     memcpy(msg->surface,m.pData,4*(1+320*180*4));
     UINT end209=mask203?words203:first191+3*n;
     memcpy((BYTE*)msg->surface+4*first191,(BYTE*)m.pData+4*first191,4*(end209-first191));
     if(mask203)*reinterpret_cast<UINT*>(msg->surface)=n|0x80000000u;
     timing190::stamp(timing190::CopyOut);
     msg->world=0x191;
    }
    dc->Unmap(stage191.Get(),0);
   }
   if(!msg->world)log(mapped?"V203 legacy emitter overflow":"V203 compact map failed");
   if(!msg->world)dc->CopyResource(read.Get(),directWrite198?link164.Get():gpu.Get());
  }
  if(ready190 && !msg->world){
   if(!direct190)timing190::stamp(timing190::MapIn);
   ready190=SUCCEEDED(dc->Map(read.Get(),0,D3D11_MAP_READ,0,&m));
   timing190::stamp(timing190::MapOut);
   if(ready190){
    timing190::stamp(timing190::CopyIn);
    for(UINT row=0;row<3780;row++)
     memcpy(msg->surface+row*61440,(BYTE*)m.pData+row*m.RowPitch,61440);
    timing190::stamp(timing190::CopyOut);
    dc->Unmap(read.Get(),0);
    if(direct190)msg->world=0x164;
   }else if(direct190)link164.Reset();
  }
  if(ready190 && !direct190){
   for(UINT i=0;i<3840*2160;i+=257){
    UINT v[6];memcpy(v,msg->surface+24*i,24);
    float z;memcpy(&z,v,4);
    if(z>=.025f/100000 && z<=1){
     ++visible;if(v[2]|v[3]|v[4]|v[5])++colored;
    }
   }
   if(colored)msg->world=0x160;
  }
  timing190::stamp(timing190::LightsIn);
  publish166(dc,msg->volumes);
  timing190::stamp(timing190::LightsOut);
  *reinterpret_cast<UINT*>(msg->hud166)=0;
  timing190::stamp(timing190::HudOut);
  if(++reports<10||reports%120==0){
   char stats209[128];sprintf_s(stats209,"V209 redundant MRT copies skipped=%u directUAV=%u",saved209,unsigned(directWrite198));log(stats209);
   char line[160];sprintf_s(line,"V166 light=%u material attempts=%u snapshots=%u queued=%u sent=%u colored=%u/%u",unsigned(measured),attempts,snapshots,unsigned(queued),msg->world,colored,visible);log(line);
  }
  attempts=0;
 }
};
