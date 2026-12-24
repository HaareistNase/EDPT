struct Surface160 {
 ComPtr<ID3D11ComputeShader> cs;
 ComPtr<ID3D11Texture2D> gpu,read,link164,tiny;
 ComPtr<ID3D11UnorderedAccessView> uav;
 ComPtr<ID3D11Texture2D> copies[5];
 bool queued=false,tracking=false;
 UINT snapshots=0;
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
  queued=tracking=false;snapshots=0;
  for(auto& t:sources)t.Reset();
 }
 // Snapshot the previous pass before its targets are repurposed.
 void boundary(ID3D11DeviceContext* dc){
  endHud166(dc);
  if(!tracking||queued)return;
  ComPtr<ID3D11RenderTargetView> current;
  dc->OMGetRenderTargets(1,&current,nullptr);
  if(!current)return;
  ComPtr<ID3D11Resource> res;current->GetResource(&res);
  if(res.Get()!=sources[0].Get())return;
  for(int i=0;i<5;i++)dc->CopyResource(copies[i].Get(),sources[i].Get());
  ++snapshots;
 }
 UINT attempts=0,reports=0;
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
RWTexture2D<uint4> result:register(u0);
void store164(uint2 p,uint v){result[p]=(v>>uint4(0,8,16,24))&255;}
uint pack3(float3 x,uint bits){
 uint3 c=round(saturate(x)*((1u<<bits)-1));
 return c.x|(c.y<<bits)|(c.z<<(2*bits));
}
[numthreads(8,8,1)]
void main(uint3 id:SV_DispatchThreadID){
 uint w,h;depth.GetDimensions(w,h);
 float2 uv=(id.xy+.5)*float2(w/2560.,h/1440.);
 int3 px=int3(uv,0);
 float z=depth.Load(px);
 float4 n=normal.Load(px);
 float2 loc=uv-.5,f=frac(loc);
 float3 skySum=0;float sum=0,zsum=0;float3 al=0,sp=0,em=0,energy=0,nr=0;
 [unroll]for(int k=0;k<4;k++){
  int2 off=int2(k&1,k>>1);
  int3 q=int3(clamp(int2(floor(loc))+off,0,int2(w-1,h-1)),0);
  float4 nq=normal.Load(q);
  if(abs(depth.Load(q)-z)>z*.004||length(nq.yz-n.yz)>.12)continue;
  float wt=(off.x?f.x:1-f.x)*(off.y?f.y:1-f.y);
  skySum+=wt*radiance.Load(q);
  sum+=wt;zsum+=wt*depth.Load(q);al+=wt*base.Load(q).rgb;sp+=wt*spec.Load(q).rgb;
  nr+=wt*nq.rgb;em+=wt*emit.Load(q).rgb;
  energy+=wt*max(0,afterLight.Load(q).rgb-beforeLight.Load(q).rgb);
 }
 sum=max(sum,.001);
 uint2 pos=uint2(id.x*6,id.y);
 // Separate RGB9E5 environment/instrument plane, never part of the depth grid.
 uint ri=id.y*2560+id.x;
 store164(uint2(ri%15360,1440+ri/15360),hdr165(z>0?radiance.Load(px):skySum/sum));
 store164(pos,asuint(zsum/sum));
 store164(pos+uint2(1,0),pack3(nr/sum,10));
 store164(pos+uint2(2,0),pack3(al/sum,8));
 store164(pos+uint2(3,0),pack3(sp/sum,8));
 store164(pos+uint2(4,0),hdr165(em/sum));
 store164(pos+uint2(5,0),hdr165(energy/sum));
})";
  auto lib=GetModuleHandleW(L"d3dcompiler_47.dll");if(!lib)return false;
  auto compile=reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(lib,"D3DCompile"));
  ComPtr<ID3DBlob> b,err;
  if(!compile||FAILED(compile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&b,&err))){
   if(err)log((const char*)err->GetBufferPointer());return false;
  }
  D3D11_TEXTURE2D_DESC bd{};bd.Width=15360;bd.Height=1680;
  bd.MipLevels=bd.ArraySize=bd.SampleDesc.Count=1;bd.Format=DXGI_FORMAT_R8G8B8A8_UINT;
  bd.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
  if(FAILED(dev->CreateTexture2D(&bd,nullptr,&gpu)))return false;
  if(FAILED(dev->CreateUnorderedAccessView(gpu.Get(),nullptr,&uav)))return false;
  bd.BindFlags=0;bd.Usage=D3D11_USAGE_STAGING;bd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  if(FAILED(dev->CreateTexture2D(&bd,nullptr,&read)))return false;
  bd.Width=bd.Height=1;
  if(FAILED(dev->CreateTexture2D(&bd,nullptr,&tiny)))return false;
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
  tracking=true;return true;
 }
 ComPtr<ID3D11Texture2D> radianceCopy;
 ComPtr<ID3D11ShaderResourceView> radianceView;
 bool finish(ID3D11DeviceContext* dc,ID3D11DeviceContext* deferred){
  if(!tracking||!snapshots||queued)return false;
  tracking=false;
  endLight(dc);
  ID3D11ShaderResourceView* input[8]{};
  ComPtr<ID3D11RenderTargetView> target;
  dc->OMGetRenderTargets(1,&target,nullptr);
  if(target){
   ComPtr<ID3D11Resource> res;target->GetResource(&res);
   ComPtr<ID3D11Texture2D> src;
   if(SUCCEEDED(res.As(&src))){
    D3D11_TEXTURE2D_DESC t{},g{};src->GetDesc(&t);copies[0]->GetDesc(&g);
    if(t.Width==g.Width&&t.Height==g.Height&&t.Format==DXGI_FORMAT_R11G11B10_FLOAT&&t.MipLevels==1&&t.ArraySize==1&&t.SampleDesc.Count==1){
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
  if(measured){input[5]=lightView[0].Get();input[6]=lightView[1].Get();}
  for(int i=0;i<5;i++)input[i]=views[i].Get();
  deferred->ClearState();deferred->CSSetShader(cs.Get(),nullptr,0);
  deferred->CSSetShaderResources(0,8,input);auto dest=uav.Get();
  deferred->CSSetUnorderedAccessViews(0,1,&dest,nullptr);deferred->Dispatch(320,180,1);
  deferred->ClearState();if(!link164&&sync100::channel.open()){
   ComPtr<ID3D11Device> device;dc->GetDevice(&device);
   ComPtr<ID3D11Device1> d1;
   if(SUCCEEDED(device.As(&d1))&&SUCCEEDED(sync100::openGrid(d1.Get(),sync100::channel.data,link164.GetAddressOf()))){
    D3D11_TEXTURE2D_DESC desc{};link164->GetDesc(&desc);
    if(desc.Width!=15360||desc.Height!=1680||desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM||desc.MipLevels!=1||desc.ArraySize!=1||desc.SampleDesc.Count!=1)link164.Reset();
   }
  }
  if(link164){
   deferred->CopyResource(read.Get(),gpu.Get());
   deferred->CopyResource(link164.Get(),gpu.Get());
   D3D11_BOX box{0,0,0,1,1,1};
   deferred->CopySubresourceRegion(tiny.Get(),0,0,0,0,link164.Get(),0,&box);
  }else deferred->CopyResource(read.Get(),gpu.Get());
  ComPtr<ID3D11CommandList> list;if(FAILED(deferred->FinishCommandList(FALSE,&list)))return false;
  dc->ExecuteCommandList(list.Get(),TRUE);queued=true;return true;
 }
 void publish(ID3D11DeviceContext* dc){
  if(!sync100::channel.open())return;
  auto msg=sync100::channel.data;msg->world=0;
  UINT visible=0,colored=0;
  D3D11_MAPPED_SUBRESOURCE m{};
  if(queued&&link164){
   // One texel fences the D3D11 copy before publishing. Worker waits for D3D12 completion before reply.
   if(SUCCEEDED(dc->Map(tiny.Get(),0,D3D11_MAP_READ,0,&m))){
    dc->Unmap(tiny.Get(),0);msg->world=0x164;
   }else link164.Reset();
  }else if(queued&&SUCCEEDED(dc->Map(read.Get(),0,D3D11_MAP_READ,0,&m))){
   for(UINT row=0;row<1680;row++)memcpy(msg->surface+row*61440,(BYTE*)m.pData+row*m.RowPitch,61440);dc->Unmap(read.Get(),0);// Sample every 17th record for diagnostics, outside the mapped staging resource.
   for(UINT i=0;i<2560*1440;i+=257){
    UINT v[6];memcpy(v,msg->surface+24*i,24);
    float z;memcpy(&z,v,4);
    if(z>=.025f/100000 && z<=1){
     ++visible;if(v[2]|v[3]|v[4]|v[5])++colored;
    }
   }
   if(colored)msg->world=0x160;
  }
  if(msg->world==0x164){
   if(SUCCEEDED(dc->Map(read.Get(),0,D3D11_MAP_READ,0,&m))){
    for(UINT row=0;row<1680;row++)
     memcpy(msg->surface+row*61440,(BYTE*)m.pData+row*m.RowPitch,61440);
    dc->Unmap(read.Get(),0);
   }else msg->world=0;
  }
  publish166(dc,msg->volumes);publishHud166(dc,msg->hud166);
  if(++reports<10||reports%120==0){
   char line[160];sprintf_s(line,"V166 light=%u material attempts=%u snapshots=%u queued=%u sent=%u colored=%u/%u",unsigned(measured),attempts,snapshots,unsigned(queued),msg->world,colored,visible);log(line);
  }
  attempts=0;
 }
};
