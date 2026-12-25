#include <initializer_list>
#include <d3d11_4.h>
#pragma comment(lib,"d3d11.lib")
#include <windows.h>
#include <cstdio>
#include <cstddef>
#include "channel.h"
#include "../src/receiver167.h"
#include <vector>
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
int main(){
 ID3D11Device* dev=nullptr;ID3D11DeviceContext* dc=nullptr;ID3D11Device1* d1=nullptr;ID3D11Texture2D* tex=nullptr;
 if(FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&dc))||FAILED(dev->QueryInterface(IID_PPV_ARGS(&d1))))return 11;
 Receiver167 receiver;
 Microsoft::WRL::ComPtr<ID3D11DeviceContext4> dc4;
 if(FAILED(dc->QueryInterface(IID_PPV_ARGS(&dc4))))return 23;
 D3D11_TEXTURE2D_DESC ret{};ret.Width=3840;ret.Height=2160;ret.MipLevels=ret.ArraySize=ret.SampleDesc.Count=1;
 ret.Format=DXGI_FORMAT_R8G8B8A8_UNORM;ret.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 Microsoft::WRL::ComPtr<ID3D11Texture2D> dst,stage;
 if(FAILED(dev->CreateTexture2D(&ret,nullptr,&dst)))return 24;
 ret.Usage=D3D11_USAGE_STAGING;ret.BindFlags=0;ret.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 if(FAILED(dev->CreateTexture2D(&ret,nullptr,&stage)))return 25;
 std::vector<unsigned char> check(sync100::imageBytes);
 unsigned char raw[712];
 FILE* file=fopen("poses.bin","rb");if(!file)return 1;
 double d[]={0,1,0},rgb[]={1200,1650,900};
 // All 24 submissions use the same camera, shared 4K geometry and light mask.
 std::vector<unsigned char> compact191(2476804);
 auto mask=fopen("mask203.bin","rb");
 if(!mask||fread(compact191.data(),1,compact191.size(),mask)!=compact191.size())return 40;
 fclose(mask);
 int n=0,ok=0;unsigned long long exterior=0;
 while(fread(raw,1,712,file)==712){
  static unsigned char fixed188[712];
  if(!n)memcpy(fixed188,raw,sizeof(raw));
  memcpy(raw,fixed188,sizeof(raw));
  auto& c=sync100::channel;
  if(!c.open())return 6;
  if(!n){
   auto f=fopen("surface.bin","rb");if(!f||fread(c.data->surface,1,sizeof(c.data->surface),f)!=sizeof(c.data->surface))return 7;
   fclose(f);
   HRESULT hr=sync100::openGrid(d1,c.data,&tex);
   printf("GPU share %08x\n",hr);if(FAILED(hr))return 12;
   D3D11_TEXTURE2D_DESC desc164{};tex->GetDesc(&desc164);
   if(desc164.Format!=DXGI_FORMAT_R8G8B8A8_UINT)return 44;
   Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> typed198;
   if(FAILED(dev->CreateUnorderedAccessView(tex,nullptr,&typed198)))return 45;
   puts("V198 shared grid UAV PASS");
   desc164.MiscFlags=0;desc164.BindFlags=D3D11_BIND_UNORDERED_ACCESS;desc164.Format=DXGI_FORMAT_R8G8B8A8_UINT;
   ID3D11Texture2D* local=nullptr;
   if(FAILED(dev->CreateTexture2D(&desc164,nullptr,&local)))return 14;
   dc->UpdateSubresource(local,0,nullptr,c.data->surface,61440,0);
   dc->CopyResource(tex,local);
   desc164.Width=desc164.Height=1;desc164.Usage=D3D11_USAGE_STAGING;desc164.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc164.BindFlags=0;
   ID3D11Texture2D* tiny=nullptr;if(FAILED(dev->CreateTexture2D(&desc164,nullptr,&tiny)))return 15;
   D3D11_BOX box{0,0,0,1,1,1};dc->CopySubresourceRegion(tiny,0,0,0,0,tex,0,&box);
   D3D11_MAPPED_SUBRESOURCE mapped{};if(FAILED(dc->Map(tiny,0,D3D11_MAP_READ,0,&mapped)))return 16;
   dc->Unmap(tiny,0);
   D3D11_QUERY_DESC desc{D3D11_QUERY_EVENT,0};ID3D11Query* done=nullptr;
   if(FAILED(dev->CreateQuery(&desc,&done)))return 13;
   dc->End(done);dc->Flush();while(dc->GetData(done,nullptr,0,0)==S_FALSE)Sleep(1);
  }
  memcpy(c.data->surface,compact191.data(),compact191.size());
  c.data->world=0x191;
  auto before=exterior;if(c.submit(raw,d,rgb)){
   if(!receiver.copy(dev,dc4.Get(),dst.Get(),c.data->frame,c.data->request))return 26;
   timing190::stamp(timing190::ReturnQueued);
   // Verification only. Read the actual destination after the D3D11 GPU copy.
   dc->CopyResource(stage.Get(),dst.Get());
   D3D11_MAPPED_SUBRESOURCE view{};
   if(FAILED(dc->Map(stage.Get(),0,D3D11_MAP_READ,0,&view)))return 27;
   for(int y=0;y<2160;++y)memcpy(check.data()+y*15360,(BYTE*)view.pData+y*view.RowPitch,15360);
   dc->Unmap(stage.Get(),0);
   {
    if(n==23 && getenv("EDPT_CAPTURE188")){
     auto image=fopen("compare188.raw","wb");if(!image)return 33;
     if(fwrite(check.data(),1,sync100::imageBytes,image)!=sync100::imageBytes)return 34;
     fclose(image);
    }
    BYTE hash[32];
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,check.data(),sync100::imageBytes,hash,32))return 28;
    printf("FrameSHA ");for(BYTE b:hash)printf("%02x",b);puts("");
   }
   if(c.data->status!=5)return 5;unsigned hits=0;
   for(unsigned j=3;j<sync100::imageBytes;j+=4)hits+=check.data()[j]&1;
   for(unsigned j=3;j<sync100::imageBytes;j+=4){
    unsigned v=check.data()[j];if(v==69){exterior++;continue;}if(v>=128)continue;
    if(v&&(!(v&1)||v<3||v>67))return 3;
   }
   if(before==exterior)return 17;
   if(hits>0){ok++;c.data->applied++;}
  }
  n++;
 }
 printf("accepted %d of %d\n",ok,n);
 printf("DXR exterior pixels %llu\n",exterior);return ok!=24||!exterior;
}
