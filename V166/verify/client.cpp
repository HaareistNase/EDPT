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
 double d[]={0,1,0},rgb[]={1200,1100,900};
 int n=0,ok=0;unsigned long long exterior=0;
 while(fread(raw,1,712,file)==712){
  auto& c=sync100::channel;
  if(!c.open())return 6;
  if(!n){
   auto f=fopen("surface.bin","rb");if(!f||fread(c.data->surface,1,sizeof(c.data->surface),f)!=sizeof(c.data->surface))return 7;
   fclose(f);
   if(getenv("EDPT_MARKER185")){
    // Two source intensities over distant geometry must resolve identically.
    unsigned* hdr=reinterpret_cast<unsigned*>(c.data->surface)+2560*1440*6;
    for(int y=330;y<360;y++)for(int x=1200;x<1202;x++)
     hdr[y*2560+x]=((y<345?16u:18u)<<27)|(64u<<9)|256u;
   }
   HRESULT hr=sync100::openGrid(d1,c.data,&tex);
   printf("GPU share %08x\n",hr);if(FAILED(hr))return 12;
   D3D11_TEXTURE2D_DESC desc164{};tex->GetDesc(&desc164);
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
  c.data->world=n%3==2?0x164:n%3?0x160:0;
  // Two CPU-transport frames. A green emissive patch crosses a blue sky.
  // Leave the shared GPU fixture unchanged for the interleaved frames.
  const bool moving=(n==19||n==22);
  if(moving){
   unsigned* grid=reinterpret_cast<unsigned*>(c.data->surface);
   for(int y=380;y<580;y++)for(int x=980;x<1580;x++){
    int i=y*2560+x;
    unsigned *v=grid+i*6;
    memset(v,0,24);
    grid[2560*1440*6+i]=(16u<<27)|(256u<<18);
    if(abs(x-(n==19?1100:1460))<60 && abs(y-480)<60){
     float depth=.025f/2;
     memcpy(v,&depth,4);
     v[1]=512|(512<<10)|(512u<<20);
     v[4]=(18u<<27)|(256u<<9);
    }
   }
  }
  auto before=exterior;if(c.submit(raw,d,rgb)){
   if(!receiver.copy(dev,dc4.Get(),dst.Get(),c.data->frame,c.data->request))return 26;
   // Verification only. Read the actual destination after the D3D11 GPU copy.
   dc->CopyResource(stage.Get(),dst.Get());
   D3D11_MAPPED_SUBRESOURCE view{};
   if(FAILED(dc->Map(stage.Get(),0,D3D11_MAP_READ,0,&view)))return 27;
   for(int y=0;y<2160;++y)memcpy(check.data()+y*15360,(BYTE*)view.pData+y*view.RowPitch,15360);
   dc->Unmap(stage.Get(),0);
   if(n%3){
    if(getenv("EDPT_MARKER185")){
     for(int y:{504,528}){
      auto px=check.data()+4*(y*3840+1800);
      if(px[0]!=235 || px[1]!=179 || px[2]!=11){
       fprintf(stderr,"marker frame %d y %d RGB %u %u %u\n",n,y,px[0],px[1],px[2]);return 32;
      }
     }
    }
    BYTE hash[32];
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,check.data(),sync100::imageBytes,hash,32))return 28;
    printf("FrameSHA ");for(BYTE b:hash)printf("%02x",b);puts("");
   }
   if(c.data->status!=5)return 5;unsigned hits=0;
   for(unsigned j=3;j<sync100::imageBytes;j+=4)hits+=check.data()[j]&1;
   for(unsigned j=3;j<sync100::imageBytes;j+=4){
    unsigned v=check.data()[j];if(v==69){if(!(n%3))return 8;exterior++;continue;}if(v&&(!(v&1)||v<3||v>67))return 3;
   }
   if(n%3&&before==exterior)return 17;
   if(moving){
    for(int x:{1100,1460}){
     auto p=check.data()+4*(720*3840+x*3/2);
     bool object=x==(n==19?1100:1460);
     printf("motion %d x=%d RGB=%u/%u/%u id=%u\n",n,x,p[0],p[1],p[2],p[3]);
     if(object ? (p[3]!=69 || p[1]<=p[2]) : (p[3]!=0 || p[2]<=p[1]))return 21;
    }
   }
   if(n==2){auto out=fopen("example.raw","wb");if(out){fwrite(check.data(),1,sync100::imageBytes,out);fclose(out);}}
   if(hits>0){ok++;c.data->applied++;}
  }
  n++;
 }
 printf("accepted %d of %d\n",ok,n);
 printf("DXR exterior pixels %llu\n",exterior);return ok!=24||!exterior;
}
