struct Surface160 {
 ComPtr<ID3D11ComputeShader> cs;
 ComPtr<ID3D11Texture2D> gpu,read,link164,tiny;
 ComPtr<ID3D11UnorderedAccessView> uav;
 ComPtr<ID3D11Texture2D> copies[5];
 bool queued=false,tracking=false;
 UINT snapshots=0;
 ComPtr<ID3D11Texture2D> sources[5];
 ComPtr<ID3D11ShaderResourceView> views[5];
 void reset(){
  queued=tracking=false;snapshots=0;
  for(auto& t:sources)t.Reset();
 }
 // Snapshot the previous pass before its targets are repurposed.
 void boundary(ID3D11DeviceContext* dc){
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
Texture2D<float> depth:register(t4);
RWTexture2D<uint4> result:register(u0);
void store164(uint2 p,uint v){result[p]=(v>>uint4(0,8,16,24))&255;}
uint pack3(float3 x,uint bits){
 uint3 c=round(saturate(x)*((1u<<bits)-1));
 return c.x|(c.y<<bits)|(c.z<<(2*bits));
}
[numthreads(8,8,1)]
void main(uint3 id:SV_DispatchThreadID){
 uint w,h;depth.GetDimensions(w,h);
 int3 px=int3((id.xy+.5)*float2(w/2560.,h/1440.),0);
 uint2 pos=uint2(id.x*6,id.y);
 store164(pos,asuint(depth.Load(px)));
 store164(pos+uint2(1,0),pack3(normal.Load(px).rgb,10));
 store164(pos+uint2(2,0),pack3(base.Load(px).rgb,8));
 store164(pos+uint2(3,0),pack3(spec.Load(px).rgb,8));
 uint3 e=f32tof16(clamp(emit.Load(px).rgb,0,65000));
 store164(pos+uint2(4,0),e.x|(e.y<<16));
 store164(pos+uint2(5,0),e.z);
})";
  auto lib=GetModuleHandleW(L"d3dcompiler_47.dll");if(!lib)return false;
  auto compile=reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(lib,"D3DCompile"));
  ComPtr<ID3DBlob> b,err;
  if(!compile||FAILED(compile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&b,&err))){
   if(err)log((const char*)err->GetBufferPointer());return false;
  }
  D3D11_TEXTURE2D_DESC bd{};bd.Width=15360;bd.Height=1440;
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
 bool finish(ID3D11DeviceContext* dc,ID3D11DeviceContext* deferred){
  if(!tracking||!snapshots||queued)return false;
  tracking=false;
  ID3D11ShaderResourceView* input[5]{};
  for(int i=0;i<5;i++)input[i]=views[i].Get();
  deferred->ClearState();deferred->CSSetShader(cs.Get(),nullptr,0);
  deferred->CSSetShaderResources(0,5,input);auto dest=uav.Get();
  deferred->CSSetUnorderedAccessViews(0,1,&dest,nullptr);deferred->Dispatch(320,180,1);
  deferred->ClearState();if(!link164&&sync100::channel.open()){
   ComPtr<ID3D11Device> device;dc->GetDevice(&device);
   ComPtr<ID3D11Device1> d1;
   if(SUCCEEDED(device.As(&d1))&&SUCCEEDED(sync100::openGrid(d1.Get(),sync100::channel.data,link164.GetAddressOf()))){
    D3D11_TEXTURE2D_DESC desc{};link164->GetDesc(&desc);
    if(desc.Width!=15360||desc.Height!=1440||desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM||desc.MipLevels!=1||desc.ArraySize!=1||desc.SampleDesc.Count!=1)link164.Reset();
   }
  }
  if(link164){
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
   for(UINT row=0;row<1440;row++)memcpy(msg->surface+row*61440,(BYTE*)m.pData+row*m.RowPitch,61440);dc->Unmap(read.Get(),0);// Sample every 17th record for diagnostics, outside the mapped staging resource.
   for(UINT i=0;i<2560*1440;i+=257){
    UINT v[6];memcpy(v,msg->surface+24*i,24);
    float z;memcpy(&z,v,4);
    if(z>=.025f/100000 && z<=1){
     ++visible;if(v[2]|v[3]|v[4]|v[5])++colored;
    }
   }
   if(colored)msg->world=0x160;
  }
  if(++reports<10||reports%120==0){
   char line[160];sprintf_s(line,"V164 material attempts=%u snapshots=%u queued=%u sent=%u colored=%u/%u",attempts,snapshots,unsigned(queued),msg->world,colored,visible);log(line);
  }
  attempts=0;
 }
};
