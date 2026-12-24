 {
  ComPtr<ID3D11RenderTargetView> rt[4];ID3D11RenderTargetView* arr[4];
  ComPtr<ID3D11DepthStencilView> ds;
  for(int i=0;i<5;i++){
   char path[512];sprintf_s(path,"D:/Games/Steam/steamapps/common/Elite Dangerous/Products/elite-dangerous-odyssey-64/edpt-full-v140/16544_37366_4556296/%d.raw",i);
   auto f=fopen(path,"rb");unsigned h[4];assert(f&&fread(h,4,4,f)==4);
   std::vector<unsigned char> data(h[3]*h[1]);assert(fread(data.data(),1,data.size(),f)==data.size());fclose(f);
   if(i==4)for(size_t j=0;j<data.size();j+=8){float z;memcpy(&z,data.data()+j,4);if(z>.0025f)memset(data.data()+j,0,4);}
   D3D11_TEXTURE2D_DESC t{};t.Width=h[0];t.Height=h[1];t.ArraySize=t.MipLevels=t.SampleDesc.Count=1;
   t.Format=i==4?DXGI_FORMAT_R32G8X24_TYPELESS:DXGI_FORMAT(h[2]);
   t.BindFlags=D3D11_BIND_SHADER_RESOURCE|(i==4?D3D11_BIND_DEPTH_STENCIL:D3D11_BIND_RENDER_TARGET);
   D3D11_SUBRESOURCE_DATA init{data.data(),h[3],0};ComPtr<ID3D11Texture2D> tex;
   assert(SUCCEEDED(d->CreateTexture2D(&t,&init,&tex)));
   if(i==4){
    D3D11_DEPTH_STENCIL_VIEW_DESC v{};v.Format=DXGI_FORMAT_D32_FLOAT_S8X24_UINT;v.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
    assert(SUCCEEDED(d->CreateDepthStencilView(tex.Get(),&v,&ds)));
   }else{assert(SUCCEEDED(d->CreateRenderTargetView(tex.Get(),nullptr,&rt[i])));arr[i]=rt[i].Get();}
  }
  c->OMSetRenderTargets(0,nullptr,ds.Get());
  for(int j=0;j<198;j++)s.surface.material(d.Get(),c.Get(),s.deferred.Get(),0);
  assert(!s.surface.queued);
  c->OMSetRenderTargets(4,arr,ds.Get());
  ComPtr<ID3D11Resource> albedo;arr[1]->GetResource(&albedo);
  ComPtr<ID3D11Texture2D> tex,backup;assert(SUCCEEDED(albedo.As(&tex)));
  D3D11_TEXTURE2D_DESC desc{};tex->GetDesc(&desc);
  assert(SUCCEEDED(d->CreateTexture2D(&desc,nullptr,&backup)));
  c->CopyResource(backup.Get(),tex.Get());
  float black[4]{};c->ClearRenderTargetView(arr[1],black);
  s.surface.material(d.Get(),c.Get(),s.deferred.Get(),36672105848335512ull);
  assert(s.surface.tracking&&!s.surface.queued);
  s.surface.boundary(c.Get());
  c->CopyResource(tex.Get(),backup.Get());
  s.surface.boundary(c.Get());
  assert(s.surface.snapshots==2);
  c->OMSetRenderTargets(0,nullptr,nullptr);
  c->ClearRenderTargetView(arr[1],black);
  s.surface.boundary(c.Get());
#include "volumecheck.h"
  auto energy=fopen("D:/Games/Steam/steamapps/common/Elite Dangerous/Products/elite-dangerous-odyssey-64/edpt-full-v140/16544_37366_4556296/energy0.diff","rb");
  UINT h165[3];assert(energy&&fread(h165,4,3,energy)==3&&h165[0]==3840&&h165[1]==2160);
  std::vector<float> raw165(3840*2160*3);assert(fread(raw165.data(),4,raw165.size(),energy)==raw165.size());fclose(energy);
  std::vector<USHORT> half165(3840*2160*4);
  for(UINT j=0;j<3840*2160;j++)for(UINT k=0;k<3;k++)half165[j*4+k]=DirectX::PackedVector::XMConvertFloatToHalf(raw165[j*3+k]);
  desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
  ComPtr<ID3D11Texture2D> lamp;ComPtr<ID3D11RenderTargetView> target;
  assert(SUCCEEDED(d->CreateTexture2D(&desc,nullptr,&lamp)));
  assert(SUCCEEDED(d->CreateRenderTargetView(lamp.Get(),nullptr,&target)));
  c->ClearRenderTargetView(target.Get(),black);c->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
  s.surface.lamp(c.Get(),0x81812ef97fb4a361ull);
  c->UpdateSubresource(lamp.Get(),0,nullptr,half165.data(),3840*8,0);
  s.surface.lamp(c.Get(),0);assert(s.surface.measured);
  desc.Format=DXGI_FORMAT_R11G11B10_FLOAT;
  ComPtr<ID3D11Texture2D> instrument;
  assert(SUCCEEDED(d->CreateTexture2D(&desc,nullptr,&instrument)));
  target.Reset();assert(SUCCEEDED(d->CreateRenderTargetView(instrument.Get(),nullptr,&target)));
  float testRGB[]={4,1,.25f,1};
  c->ClearRenderTargetView(target.Get(),testRGB);c->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
  assert(s.surface.finish(c.Get(),s.deferred.Get()));
  assert(s.surface.queued);
  D3D11_MAPPED_SUBRESOURCE m{};assert(SUCCEEDED(c->Map(s.surface.read.Get(),0,D3D11_MAP_READ,0,&m)));
  unsigned lit=0;for(int j=0;j<2560*1440;j++)lit+=((UINT*)m.pData)[j*6+5]!=0;assert(lit>100000);printf("measured light samples %u PASS\n",lit);
  unsigned filled=0;for(int j=0;j<2560*1440;j++)filled+=((UINT*)m.pData)[j*6+2]!=0;
  assert(filled>100000);printf("late albedo samples %u PASS\n",filled);
  assert(m.RowPitch==61440);
  UINT *plane=(UINT*)m.pData+2560*1440*6;
  UINT expected=(18u<<27)|(16u<<18)|(64u<<9)|256u;
  assert(plane[0]==expected && plane[2560*1440-1]==expected);
  puts("HDR instrument plane PASS");
  auto file=fopen("surface.bin","wb");assert(file&&fwrite(m.pData,24,2560*1440,file)==2560*1440);std::vector<UINT> dark(2560*1440);assert(fwrite(dark.data(),4,dark.size(),file)==dark.size());fclose(file);
  c->Unmap(s.surface.read.Get(),0);s.surface.reset();
  c->OMSetRenderTargets(0,nullptr,nullptr);puts("D3D11 world capture PASS");
 }
