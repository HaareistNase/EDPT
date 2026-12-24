#pragma once
// Included inside full120. The producer publishes immutable RGB data before signaling.
struct Native144 {
 struct Header {
  UINT magic,w,h,pid;
  volatile LONG running,frames,mismatch,format;
  UINT64 vs,ps,light;
  float camera[32];
  volatile LONG screen,draws;
 };
 static_assert(sizeof(Header)==192);
 static constexpr UINT side=3840,rows=2160,bytes=side*rows*4;
 HANDLE signal=nullptr,mapping=nullptr;
 Header* shared=nullptr;
 ComPtr<ID3D11DeviceContext> ctx;
 ComPtr<ID3D11Texture2D> image;
 ComPtr<ID3D11Buffer> camera;
 IDXGISwapChain* chain=nullptr;
 ULONGLONG until=0;
 bool submitted=false,uploaded=false,seen=false;
 UINT draws=0;
 void close(){
  if(shared){InterlockedExchange(&shared->running,0);UnmapViewOfFile(shared);shared=nullptr;}
  if(mapping){CloseHandle(mapping);mapping=nullptr;}
  image.Reset();ctx.Reset();camera.Reset();chain=nullptr;uploaded=submitted=seen=false;
 }
 ~Native144(){close();if(signal)CloseHandle(signal);}
 void screenGrab(IDXGISwapChain* sc){
  ComPtr<ID3D11Texture2D> back,staging;
  if(FAILED(sc->GetBuffer(0,IID_PPV_ARGS(&back))))return;
  D3D11_TEXTURE2D_DESC t{};back->GetDesc(&t);
  if(t.Width!=side||t.Height!=rows||t.SampleDesc.Count!=1||t.ArraySize!=1||t.MipLevels!=1)return;
  if(t.Format!=28&&t.Format!=29&&t.Format!=87&&t.Format!=91&&t.Format!=24)return;
  t.Usage=D3D11_USAGE_STAGING;t.BindFlags=t.MiscFlags=0;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  ComPtr<ID3D11Device> dev;ctx->GetDevice(&dev);
  if(FAILED(dev->CreateTexture2D(&t,nullptr,&staging)))return;
  ctx->CopyResource(staging.Get(),back.Get());
  D3D11_MAPPED_SUBRESOURCE m{};
  if(FAILED(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&m)))return;
  for(UINT y=0;y<rows;y++)memcpy((char*)shared+256+bytes+y*side*4,(char*)m.pData+y*m.RowPitch,side*4);
  ctx->Unmap(staging.Get(),0);
  InterlockedExchange(&shared->screen,t.Format);
 }
 bool open(ID3D11Device* dev,UINT pid){
  auto name=std::wstring(L"Local\\EDPT144.Frame.")+std::to_wstring(pid);
  mapping=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,name.c_str());
  if(!mapping)return false;
  shared=(Header*)MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,256+2*bytes);
  if(!shared||shared->magic!=0x144ed001||shared->pid!=pid||shared->w!=side||shared->h!=rows||shared->running!=1)return false;
  if(!isHud121(shared->vs,shared->ps)||!shared->light)return false;
  D3D11_TEXTURE2D_DESC t{side,rows,1,1,DXGI_FORMAT_R11G11B10_FLOAT,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
  D3D11_SUBRESOURCE_DATA data{(char*)shared+256,side*4,0};
  if(FAILED(dev->CreateTexture2D(&t,&data,&image)))return false;
  D3D11_BUFFER_DESC b{};b.ByteWidth=784;b.Usage=D3D11_USAGE_STAGING;b.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  if(FAILED(dev->CreateBuffer(&b,nullptr,&camera)))return false;
  dev->GetImmediateContext(&ctx);
  until=GetTickCount64()+12000;
  return true;
 }
 void present(IDXGISwapChain* sc){
  if(chain&&chain!=sc)return;
  DXGI_SWAP_CHAIN_DESC sd{};
  if(FAILED(sc->GetDesc(&sd))||sd.OutputWindow!=GetForegroundWindow()){close();return;}
  if(!signal)signal=CreateEventW(nullptr,FALSE,FALSE,L"Local\\EDPT144.Show");
  if(shared){
   if(submitted){
    InterlockedExchange(&shared->draws,draws);
    LONG frames=InterlockedIncrement(&shared->frames);
    if(frames==5)screenGrab(sc);
   }
   submitted=uploaded=seen=false;draws=0;
   if(GetTickCount64()>=until||shared->running!=1||(GetAsyncKeyState(VK_ESCAPE)&0x8000))close();
  }else if(signal&&WaitForSingleObject(signal,0)==WAIT_OBJECT_0){
   ComPtr<ID3D11Device> dev;
   if(FAILED(sc->GetDevice(IID_PPV_ARGS(&dev)))||!open(dev.Get(),GetCurrentProcessId()))close();
   else chain=sc;
  }
 }
 void stageView(ID3D11DeviceContext* c){
  ComPtr<ID3D11Buffer> cb;
  ComPtr<ID3D11DeviceContext1> c1;
  UINT first=0,count=4096;
  if(SUCCEEDED(c->QueryInterface(IID_PPV_ARGS(&c1))))c1->VSGetConstantBuffers1(2,1,&cb,&first,&count);
  else c->VSGetConstantBuffers(2,1,&cb);
  if(!cb||first||count<8)return;
  D3D11_BUFFER_DESC desc{};cb->GetDesc(&desc);
  if(desc.ByteWidth!=784)return;
  // CopyResource for constant buffers requires the entire resource.
  c->CopyResource(camera.Get(),cb.Get());uploaded=true;
 }
 bool matches(ID3D11DeviceContext* c){
  if(!uploaded)return false;
  D3D11_MAPPED_SUBRESOURCE m{};
  if(FAILED(c->Map(camera.Get(),0,D3D11_MAP_READ,0,&m)))return false;
  // View and projection. Ignore tiny subpixel jitter and floating origin roundoff.
  const float* v=(float*)m.pData;
  bool ok=true;
  for(int j=0;j<32;j++){
   float ref=shared->camera[j];
   float value=v[(j<16?8:24)+j];
   float tol=(j%4==3)?.025f:.00045f;
   if(!(std::abs(value-ref)<=tol))ok=false;
  }
  c->Unmap(camera.Get(),0);return ok;
 }
 void before(ID3D11DeviceContext* c,UINT64 vs,UINT64 ps){
  if(submitted){if(isHud121(vs,ps)||hologram140(vs,ps))++draws;return;}
  if(!uploaded&&ps==shared->light)stageView(c);
  if(!uploaded||seen||vs!=shared->vs||ps!=shared->ps)return;
  seen=true;
  if(!matches(c)){InterlockedIncrement(&shared->mismatch);return;}
  ComPtr<ID3D11RenderTargetView> rt;c->OMGetRenderTargets(1,&rt,nullptr);
  if(!rt)return;
  D3D11_RENDER_TARGET_VIEW_DESC view{};rt->GetDesc(&view);
  InterlockedExchange(&shared->format,view.Format);
  if(view.Format!=DXGI_FORMAT_R11G11B10_FLOAT||view.ViewDimension!=D3D11_RTV_DIMENSION_TEXTURE2D||view.Texture2D.MipSlice)return;
  ComPtr<ID3D11Resource> res;rt->GetResource(&res);
  ComPtr<ID3D11Texture2D> color;if(FAILED(res.As(&color)))return;
  D3D11_TEXTURE2D_DESC t{};color->GetDesc(&t);
  if(t.Width!=side||t.Height!=rows||t.Format!=view.Format||t.MipLevels!=1||t.ArraySize!=1||t.SampleDesc.Count!=1)return;
  UINT n=1;D3D11_VIEWPORT vp{};c->RSGetViewports(&n,&vp);
  if(n!=1||vp.Width!=side||vp.Height!=rows||vp.TopLeftX||vp.TopLeftY)return;
  if(shared->running!=1||GetTickCount64()>=until)return;
  c->CopyResource(color.Get(),image.Get());submitted=true;draws=1;
 }
};
inline Native144 preview;
