#define NOMINMAX
#include <algorithm>
#include <numeric>
#include "gpu_feed.h"
#include "feed_generated/convert.h"
using namespace feed;
int main()try{
 ComPtr<ID3D11Device> a;ComPtr<ID3D11DeviceContext> c;
 GPU(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&a,nullptr,&c));
 ComPtr<ID3D12Device> d;GPU(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&d)));
 ComPtr<ID3DBlob> b;GPU(D3DCreateBlob(sizeof(convertShader),&b));
 memcpy(b->GetBufferPointer(),convertShader,sizeof(convertShader));
 Stream s;s.init(a.Get(),d.Get(),4096,b.Get());
 s.count=15404364;
 std::vector<std::array<float,4>> pos(s.capacity);
 for(UINT i=0;i<pos.size();i++)pos[i]={float(int(i%2048)-1024)*.001f,float(int(i%4096)-2048)*.0004f,1.f,1.f+float(i%711)};
 c->UpdateSubresource(s.positions.Get(),0,nullptr,pos.data(),0,0);
 c->UpdateSubresource(s.uvStream.Get(),0,nullptr,pos.data(),0,0);
 pos.clear();pos.shrink_to_fit();
 ComPtr<ID3D11Buffer> view;
 D3D11_BUFFER_DESC cb{16,D3D11_USAGE_IMMUTABLE,D3D11_BIND_CONSTANT_BUFFER};
 float size[4]={3840,2160};
 D3D11_SUBRESOURCE_DATA init{size};
 GPU(a->CreateBuffer(&cb,&init,&view));
 c->CSSetConstantBuffers(3,1,view.GetAddressOf());
 D3D11_TEXTURE2D_DESC t{};s.geometry.texture->GetDesc(&t);t.MiscFlags=0;
 ComPtr<ID3D11Texture2D> uv,stage;GPU(a->CreateTexture2D(&t,nullptr,&uv));
 ComPtr<ID3D11UnorderedAccessView> out;GPU(a->CreateUnorderedAccessView(uv.Get(),nullptr,&out));
 t.BindFlags=0;t.Usage=D3D11_USAGE_STAGING;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 GPU(a->CreateTexture2D(&t,nullptr,&stage));
 auto snapshot=[&](ID3D11Texture2D* tex){
  c->CopyResource(stage.Get(),tex);
  D3D11_MAPPED_SUBRESOURCE map;GPU(c->Map(stage.Get(),0,D3D11_MAP_READ,0,&map));
  std::vector<UINT> ret(s.count*4);
  for(UINT j=0;j<s.count;j+=4096)memcpy(ret.data()+4*j,(BYTE*)map.pData+(j/4096)*map.RowPitch,std::min(s.count-j,4096u)*16);
  c->Unmap(stage.Get(),0);return ret;
 };
 auto dispatch=[&](StaticLinks* ranges,bool check=false){
  c->CSSetUnorderedAccessViews(3,1,out.GetAddressOf(),nullptr);
  s.publish(c.Get(),check,ranges);
  ID3D11UnorderedAccessView* none=nullptr;c->CSSetUnorderedAccessViews(3,1,&none,nullptr);
 };
 StaticLinks l;l.committed=true;
 UINT sum=0;
 for(unsigned i=0;i<22;i++){
  unsigned n=i<21?150000:3300632-sum;
  l.add(3+i*230123,n,i);sum+=n;
 }
 auto words=Stream::makeMask(&l,s.count);
 UINT muted=0;
 auto skip=[&](UINT i){return (words[i/2048]>>(i/64%32))&1u;};
 for(UINT i=0;i<s.count/3;i++)if(skip(i)){
  ++muted;
  if(!std::any_of(l.current.begin(),l.current.end(),[&](const auto& r){return i>=r.first&&i<r.first+r.count;}))return 26;
 }
 std::cout<<"triangle count "<<s.count/3<<", static "<<sum<<", skipped "<<muted<<std::endl;
 dispatch(nullptr);auto xyz=snapshot(s.geometry.texture.Get()),coords=snapshot(uv.Get());
 float poison[4]={-100000,-100000,-100000,-100000};
 for(bool check:{false,true}){
  c->ClearUnorderedAccessViewFloat(out.Get(),poison);
  c->ClearUnorderedAccessViewFloat(s.dest.Get(),poison);
  dispatch(&l,check);
  if(xyz!=snapshot(s.geometry.texture.Get()))return 27;
  auto current=snapshot(uv.Get());
  for(UINT i=0;i<s.count;i++){
   if(skip(i/3)){if(memcmp(poison,current.data()+i*4,16))return 28;}
   else if(memcmp(coords.data()+i*4,current.data()+i*4,16))return 29;
  }
  std::cout<<"bit exact all positions, all sampled UV, poison retained for static groups. checked="<<check<<std::endl;
 }
 StaticLinks empty;empty.committed=true;
 dispatch(&empty,true);
 if(coords!=snapshot(uv.Get()))return 30;
 puts("PASS static to textured restored on identical AS");
 return 0;
}catch(...){return 1;}
