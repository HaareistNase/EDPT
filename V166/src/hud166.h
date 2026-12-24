 // Capture exactly the former (8*x+4,8*y+4) samples on the GPU. Only
 // 480x270 packed values per pass are ever made CPU-readable.
 ComPtr<ID3D11Texture2D> hud166[2],hudTarget166,hudCopy167,hudSmall167;
 ComPtr<ID3D11ShaderResourceView> hudInput167;
 ComPtr<ID3D11UnorderedAccessView> hudOutput167;
 ComPtr<ID3D11ComputeShader> hudShader167;
 ComPtr<ID3D11DeviceContext> hudCommands167;
 bool hudReady166=false;
 bool initHud167(ID3D11Device* dev,D3D11_TEXTURE2D_DESC t){
  static const char code[]=R"(
Texture2D<float3> src:register(t0);
RWTexture2D<uint> dst:register(u0);
[numthreads(8,8,1)]
void main(uint3 id:SV_DispatchThreadID){
 if(id.y>=270)return;
 // R11G11B10 has the same exponent bias as half. These shifts drop only
 // zero mantissa bits for every finite source value, including subnormals.
 uint3 v=f32tof16(src.Load(int3(id.xy*8+4,0)));
 dst[id.xy]=(v.x>>4)|((v.y>>4)<<11)|((v.z>>5)<<22);
})";
  auto lib=GetModuleHandleW(L"d3dcompiler_47.dll");if(!lib)return false;
  auto compile=reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(lib,"D3DCompile"));
  ComPtr<ID3DBlob> b;
  if(!compile||FAILED(compile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&b,nullptr)))return false;
  t.Usage=D3D11_USAGE_DEFAULT;t.CPUAccessFlags=t.MiscFlags=0;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  if(FAILED(dev->CreateTexture2D(&t,nullptr,&hudCopy167))||
     FAILED(dev->CreateShaderResourceView(hudCopy167.Get(),nullptr,&hudInput167)))return false;
  t.Width=480;t.Height=270;t.Format=DXGI_FORMAT_R32_UINT;t.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
  if(FAILED(dev->CreateTexture2D(&t,nullptr,&hudSmall167))||
     FAILED(dev->CreateUnorderedAccessView(hudSmall167.Get(),nullptr,&hudOutput167)))return false;
  t.BindFlags=0;t.Usage=D3D11_USAGE_STAGING;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  for(auto& stage:hud166)if(FAILED(dev->CreateTexture2D(&t,nullptr,&stage)))return false;
  return SUCCEEDED(dev->CreateDeferredContext(0,&hudCommands167))&&
         SUCCEEDED(dev->CreateComputeShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&hudShader167));
 }
 bool sampleHud167(ID3D11DeviceContext* dc,ID3D11Texture2D* tex,UINT slot){
  auto c=hudCommands167.Get();
  c->CopyResource(hudCopy167.Get(),tex);
  c->CSSetShader(hudShader167.Get(),nullptr,0);
  c->CSSetShaderResources(0,1,hudInput167.GetAddressOf());
  c->CSSetUnorderedAccessViews(0,1,hudOutput167.GetAddressOf(),nullptr);
  c->Dispatch(60,34,1);
  c->ClearState();
  c->CopyResource(hud166[slot].Get(),hudSmall167.Get());
  ComPtr<ID3D11CommandList> list;
  if(FAILED(c->FinishCommandList(FALSE,&list)))return false;
  dc->ExecuteCommandList(list.Get(),TRUE);return true;
 }
 void startHud166(ID3D11DeviceContext* dc,ID3D11Texture2D* tex,D3D11_TEXTURE2D_DESC t){
  hudReady166=false;hudTarget166.Reset();
  if(t.Width!=3840||t.Height!=2160||t.Format!=DXGI_FORMAT_R11G11B10_FLOAT)return;
  if(!hudShader167){
   ComPtr<ID3D11Device> dev;dc->GetDevice(&dev);
   if(!initHud167(dev.Get(),t)){log("V167 HUD sample initialization failed");return;}
  }
  if(sampleHud167(dc,tex,0))hudTarget166=tex;
 }
 void endHud166(ID3D11DeviceContext* dc){
  if(!hudTarget166)return;
  hudReady166=sampleHud167(dc,hudTarget166.Get(),1);
  hudTarget166.Reset();
 }
 void publishHud166(ID3D11DeviceContext* dc,UINT* data){
  *data=0;if(!hudReady166)return;hudReady166=false;
  for(UINT i=0;i<2;i++){
   D3D11_MAPPED_SUBRESOURCE m{};
   if(FAILED(dc->Map(hud166[i].Get(),0,D3D11_MAP_READ,0,&m)))return;
   for(UINT y=0;y<270;y++)
    memcpy(data+1+i*129600+y*480,(BYTE*)m.pData+y*m.RowPitch,480*4);
   dc->Unmap(hud166[i].Get(),0);
  }
  *data=1;
 }
