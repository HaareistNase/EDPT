#define NOMINMAX
#include "bake_constants.h"
using namespace feed;
int main()try{
 ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> base;
 D3D_FEATURE_LEVEL level{};
 GPU(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,&level,&base));
 ComPtr<ID3D11Device1> d;GPU(device.As(&d));
 ComPtr<ID3D11DeviceContext1> c;GPU(base.As(&c));
 ComPtr<ID3DDeviceContextState> state;
 GPU(d->CreateDeviceContextState(0,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&state));
 const char shader[]="cbuffer P:register(b1){uint4 v[14];};RWStructuredBuffer<uint4> outp:register(u0);[numthreads(14,1,1)] void main(uint lane:SV_GroupIndex){outp[v[0].x*14+lane]=v[lane];}";
 ComPtr<ID3DBlob> code;
 GPU(D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&code,nullptr));
 ComPtr<ID3D11ComputeShader> cs;
 GPU(d->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&cs));
 constexpr UINT n=777;
 std::vector<BakeConstants::Data> expected(n);
 for(UINT i=0;i<n;++i){
  for(UINT j=0;j<56;++j)expected[i][j]=(i*56+j)*2654435761u;
  expected[i][0]=i;
 }
 for(int mode=0;mode<3;++mode){
  BakeConstants b;b.init(d.Get());
  if(!mode)b.enabled=false;
  if(mode&&!b.enabled){std::cerr<<"ring unavailable\n";return 2;}
  D3D11_BUFFER_DESC desc{};desc.ByteWidth=n*224;desc.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
  desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;desc.StructureByteStride=16;
  ComPtr<ID3D11Buffer> out,stage;
  GPU(d->CreateBuffer(&desc,nullptr,&out));
  ComPtr<ID3D11UnorderedAccessView> u;
  GPU(d->CreateUnorderedAccessView(out.Get(),nullptr,&u));
  desc.BindFlags=desc.MiscFlags=desc.StructureByteStride=0;
  desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  GPU(d->CreateBuffer(&desc,nullptr,&stage));
  for(UINT i=0;i<n;++i){
   ComPtr<ID3DDeviceContextState> old;c->SwapDeviceContextState(state.Get(),&old);
   if(i%37==0)c->ClearState();
   c->CSSetShader(cs.Get(),nullptr,0);
   c->CSSetUnorderedAccessViews(0,1,u.GetAddressOf(),nullptr);
   if(mode==2&&i==333)b.enabled=false;
   b.upload(c.Get(),expected[i]);
   c->Dispatch(1,1,1);
   c->SwapDeviceContextState(old.Get(),nullptr);
  }
  if(mode==1&&(!b.enabled||b.cursor!=n%256*256))return 3;
  c->CopyResource(stage.Get(),out.Get());
  D3D11_MAPPED_SUBRESOURCE m{};GPU(c->Map(stage.Get(),0,D3D11_MAP_READ,0,&m));
  bool ok=!memcmp(m.pData,expected.data(),desc.ByteWidth);c->Unmap(stage.Get(),0);
  std::cout<<"WARP mode="<<mode<<" bytes="<<desc.ByteWidth<<" equal="<<ok<<std::endl;
  if(!ok)return 4;
 }
}catch(...){return 1;}
