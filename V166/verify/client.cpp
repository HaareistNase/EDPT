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
 // Preserve the unmodified GPU fixture for the full-light reference too.
 std::vector<unsigned> patch191(900*300*7);
 std::vector<unsigned char> original191,compact191;
 if(getenv("EDPT_COMPACT191")){
  auto f=fopen(getenv("EDPT_GPU199")?"mask203.bin":"compact191.bin","rb");if(!f)return 40;
  fseek(f,0,SEEK_END);auto sz=ftell(f);rewind(f);
  if(sz<1440004 || sz>4585732)return 41;
  compact191.resize(sz);if(fread(compact191.data(),1,sz,f)!=sz)return 42;
  fclose(f);original191.resize(sz);
 }
 int n=0,ok=0;unsigned long long exterior=0;
 while(fread(raw,1,712,file)==712){
  static unsigned char fixed188[712];
  if(!n)memcpy(fixed188,raw,sizeof(raw));
  if(getenv("EDPT_STATIC188"))memcpy(raw,fixed188,sizeof(raw));
  auto& c=sync100::channel;
  if(!c.open())return 6;
  if(!n){
   auto f=fopen("surface.bin","rb");if(!f||fread(c.data->surface,1,sizeof(c.data->surface),f)!=sizeof(c.data->surface))return 7;
   fclose(f);
   // Stress dense views with sloping, textured panels behind the fixture.
   // Requires full lighting transport because compact191.bin is for the original.
   if(getenv("EDPT_FILLED193")){
    if(getenv("EDPT_COMPACT191"))return 43;
    auto grid=reinterpret_cast<unsigned*>(c.data->surface);
    for(int y=0;y<2160;++y)for(int x=0;x<3840;++x){
     auto v=grid+6*(3840*y+x);
     float rawZ;memcpy(&rawZ,v,4);
     if(rawZ>=.025f/100000 && rawZ<=1 && (v[2]|v[3]|v[4]|v[5]))continue;
     float invZ=.025f*(1.f+.0001f*(x%192)+.0002f*(y%120))/((x/192+y/120)%2?150.f:200.f);
     memcpy(v,&invZ,4);v[1]=(512u<<20)|(512u<<10)|800;
     v[2]=((x/5+y/5)%2)?0x804020:0x204080;v[3]=0x101010;v[4]=v[5]=0;
    }
   }
   if(getenv("EDPT_AMBER186")){
    // An isolated amber light and two line intensities must escape the old fixed RGB override.
    unsigned* hdr=reinterpret_cast<unsigned*>(c.data->surface)+3840*2160*6;
    hdr[480*3840+1800]=(16u<<27)|(64u<<9)|256u;
    for(int y=495;y<540;y++)for(int x=1800;x<1803;x++)
     hdr[y*3840+x]=((y<518?16u:18u)<<27)|(64u<<9)|256u;
   }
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
  c.data->world=n%3==2?0x164:n%3?0x160:0;
  // Two CPU-transport frames. A green emissive patch crosses a blue sky.
  // Leave the shared GPU fixture unchanged for the interleaved frames.
  // Alternate a CPU frame with changing coverage and the original shared GPU surface.
  const bool moving=(n==19||n==22||(getenv("EDPT_DYNAMIC189") && n%3==1));
  const int center189=(n/3)%2==0?1650:2190;
  auto patchRows191=[&](bool save){
   auto grid=reinterpret_cast<unsigned*>(c.data->surface);
   for(int y=570;y<870;y++){
    unsigned i=y*3840+1470;
    auto row=patch191.data()+(y-570)*900*7;
    auto transfer=[&](unsigned* src,unsigned* buf,size_t bytes){
     if(save)memcpy(buf,src,bytes);else memcpy(src,buf,bytes);
    };
    transfer(grid+i*6,row,900*24);
    transfer(grid+3840*2160*6+i,row+900*6,900*4);
   }
  };
  if(moving){
   patchRows191(true);
   unsigned* grid=reinterpret_cast<unsigned*>(c.data->surface);
   if(getenv("EDPT_SMALL189") && n!=19 && n!=22){
    // Isolate a small coverage change, retain the two large motion checks.
    for(int y=712;y<728;y++)for(int x=1912;x<1928;x++)memset(grid+6*(y*3840+x),0,24);
   }else for(int y=570;y<870;y++)for(int x=1470;x<2370;x++){
    int i=y*3840+x;
    unsigned *v=grid+i*6;
    memset(v,0,24);
    grid[3840*2160*6+i]=(16u<<27)|(256u<<18);
    if(abs(x-center189)<90 && abs(y-720)<90){
     float depth=.025f/2;
     memcpy(v,&depth,4);
     v[1]=512|(512<<10)|(512u<<20);
     v[4]=(18u<<27)|(256u<<9);
    }
   }
  }
  if(n%3==2 && !compact191.empty()){
   memcpy(original191.data(),c.data->surface,compact191.size());
   memcpy(c.data->surface,compact191.data(),compact191.size());
   c.data->world=0x191;
  }
  auto before=exterior;if(c.submit(raw,d,rgb)){
   if(!receiver.copy(dev,dc4.Get(),dst.Get(),c.data->frame,c.data->request))return 26;
   timing190::stamp(timing190::ReturnQueued);
   // Verification only. Read the actual destination after the D3D11 GPU copy.
   dc->CopyResource(stage.Get(),dst.Get());
   D3D11_MAPPED_SUBRESOURCE view{};
   if(FAILED(dc->Map(stage.Get(),0,D3D11_MAP_READ,0,&view)))return 27;
   for(int y=0;y<2160;++y)memcpy(check.data()+y*15360,(BYTE*)view.pData+y*view.RowPitch,15360);
   dc->Unmap(stage.Get(),0);
   if(n%3){
    if(getenv("EDPT_AMBER186")){
     for(int y:{480,504,528}){
      auto px=check.data()+4*(y*3840+1800);
      if(px[0]==235 && px[1]==179 && px[2]==11){
       fprintf(stderr,"marker frame %d y %d RGB %u %u %u\n",n,y,px[0],px[1],px[2]);return 32;
      }
     }
    }
    if(getenv("EDPT_CAPTURE193")){
     auto image=fopen("frames193.raw",n==1?"wb":"ab");if(!image)return 33;
     if(fwrite(check.data(),1,sync100::imageBytes,image)!=sync100::imageBytes)return 34;
     fclose(image);
    }
    if(n==5 && getenv("EDPT_CAPTURE188")){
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
    unsigned v=check.data()[j];if(v==69){if(!(n%3))return 8;exterior++;continue;}if(n%3 && getenv("EDPT_LIVE_TAGS198") && v>=128)continue;
    if(v&&(!(v&1)||v<3||v>67))return 3;
   }
   if(n%3&&before==exterior)return 17;
   if(moving && (!getenv("EDPT_SMALL189") || n==19 || n==22)){
    for(int x:{1650,2190}){
     auto p=check.data()+4*(720*3840+x);
     bool object=x==center189;
     printf("motion %d x=%d RGB=%u/%u/%u id=%u\n",n,x,p[0],p[1],p[2],p[3]);
     if(object ? (p[3]!=69 || p[1]<=p[2]) : (p[3]!=0 || p[2]<=p[1]))return 21;
    }
   }
   if(n==2){auto out=fopen("example.raw","wb");if(out){fwrite(check.data(),1,sync100::imageBytes,out);fclose(out);}}
   if(hits>0){ok++;c.data->applied++;}
  }
  if(moving)patchRows191(false);
  if(n%3==2 && !compact191.empty())memcpy(c.data->surface,original191.data(),original191.size());
  n++;
 }
 printf("accepted %d of %d\n",ok,n);
 printf("DXR exterior pixels %llu\n",exterior);return ok!=24||!exterior;
}
