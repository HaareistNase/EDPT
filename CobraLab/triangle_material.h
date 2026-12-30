#pragma once
#include "gpu_feed.h"
#include "gpu_phase.h"
#include <map>
#include <tuple>
namespace feed {
#include "variants.inl"
// One material index per primitive. The atlas is rebuilt from the current
// frame's bound SRVs. Only registered shader pairs are accepted.
struct TriangleMaterials {
 Shared layerAtlas,atlas,index,uv;
 ComPtr<ID3D11UnorderedAccessView> layerPixels,pixels,links,coords;
 ComPtr<ID3D11ComputeShader> bake;
 ComPtr<ID3D11Buffer> params;
 ComPtr<ID3DDeviceContextState> bakeState;
 bool bakeBound=false;
 using Key=std::tuple<ID3D11ShaderResourceView*,ID3D11ShaderResourceView*,ID3D11ShaderResourceView*,bool>;
 struct Tile {UINT x,y,w,h; ComPtr<ID3D11ShaderResourceView> metal,color,detailMap;};
 std::map<Key,Tile> tiles;
 // The bake shader reads Texture2DArray. Expose a plain view as one
 // slice of the same resource, preserving its typed format and mip range.
 using View=ComPtr<ID3D11ShaderResourceView>;
 struct ViewPair { View original,array; };
 std::map<ID3D11ShaderResourceView*,ViewPair> arrayViews;
 bool bindArray(View& view){
  auto found=arrayViews.find(view.Get());
  if(found!=arrayViews.end()){view=found->second.array;return true;}
  D3D11_SHADER_RESOURCE_VIEW_DESC src{};view->GetDesc(&src);
  if(src.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2DARRAY)return true;
  if(src.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2D)return false;
  ComPtr<ID3D11Resource> resource;view->GetResource(&resource);
  ComPtr<ID3D11Device> device;resource->GetDevice(&device);
  D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
  desc.Format=src.Format;
  desc.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
  desc.Texture2DArray={src.Texture2D.MostDetailedMip,src.Texture2D.MipLevels,0,1};
  View array;
  if(FAILED(device->CreateShaderResourceView(resource.Get(),&desc,&array)))return false;
  arrayViews.emplace(view.Get(),ViewPair{view,array});
  view=array;
  return true;
 }

 static UINT footprint(UINT w,UINT h){
  UINT size=0;
  do{size+=std::max(w,1u)*std::max(h,1u);w>>=1;h>>=1;}while(w||h);
  return size;
 }
 UINT cursor=0,layerCursor=0;
 Shared detailBC4;
 ComPtr<ID3D11UnorderedAccessView> detailPixels;
 ComPtr<ID3D11ShaderResourceView> sourceBC4,sourceColor;
 void begin(){missing={};arrayViews.clear();sourceBC4.Reset();sourceColor.Reset();layerCursor=0;layers.clear();tiles.clear();cursor=0;}
 void init(ID3D11Device* a,ID3D12Device* d,ID3DBlob* shader){
  auto make=[&](Shared& s,auto& u,UINT w,UINT h,DXGI_FORMAT f){
   s.init(a,d,w,h,f,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
   GPU(a->CreateUnorderedAccessView(s.texture.Get(),nullptr,&u));
  };
  make(detailBC4,detailPixels,2048,1024,DXGI_FORMAT_R16G16B16A16_FLOAT);
  make(layerAtlas,layerPixels,16384,12288,DXGI_FORMAT_R16G16B16A16_UINT);
  make(atlas,pixels,16384,12288,DXGI_FORMAT_R16G16B16A16_UINT);
  make(index,links,4096,1366,DXGI_FORMAT_R32G32B32A32_UINT);
  make(uv,coords,4096,4096,DXGI_FORMAT_R32G32B32A32_FLOAT);
  GPU(a->CreateComputeShader(shader->GetBufferPointer(),shader->GetBufferSize(),nullptr,&bake));
  D3D11_BUFFER_DESC b{};b.ByteWidth=224;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  GPU(a->CreateBuffer(&b,nullptr,&params));
 }
 Digest lastVS{},lastPS{};
 UINT rejectAt=0;
 struct Loss {UINT triangles=0;Digest vs{},ps{};UINT largest=0;};
 std::array<Loss,512> missing{};
 UINT miss(UINT line){rejectAt=line;return 0;}
 void tally(UINT triangles){
  if(!rejectAt||rejectAt>=missing.size())return;
  auto& x=missing[rejectAt];x.triangles+=triangles;
  if(triangles>x.largest){x.largest=triangles;x.vs=lastVS;x.ps=lastPS;}
 }
 UINT capture(ID3D11DeviceContext4* c,ID3DDeviceContextState* isolated,UINT first,UINT count,ID3D11VertexShader* vs){
  lastVS={};lastPS={};rejectAt=0;
  ComPtr<ID3D11PixelShader> ps;
  c->PSGetShader(&ps,nullptr,nullptr);
  if(!ps&&vs){
   data={0,0,0,0,first,count,0,0x100};
   metal.Reset();color.Reset();tint.Reset();mod.Reset();detailMap.Reset();volA.Reset();volB.Reset();gains.Reset();
   return 11;
  }
  Digest& v=lastVS;Digest& p=lastPS;UINT n=16,m=16;
  if(!vs||!ps||FAILED(ps->GetPrivateData(kEdpeDxbcDigestGuid,&n,p.data()))||
     FAILED(vs->GetPrivateData(kEdpeDxbcDigestGuid,&m,v.data())))return miss(__LINE__);
  UINT type=0;
  while(type<std::size(layouts)&&(layouts[type].vs!=v||layouts[type].ps!=p))++type;
  if(type==std::size(layouts))return miss(__LINE__);
  auto& layout=layouts[type];
  volA.Reset();volB.Reset();mod.Reset();detailMap.Reset();tint.Reset();metal.Reset();color.Reset();gains.Reset();offset=size=0;
  if(type==6||type==28||type==29){data={type,0,0,0,first,count,0,0x100};return 1;}
  if(layout.palette){
   c->PSGetShaderResources(layout.palette,1,&tint);
   if(!tint)return miss(__LINE__);
   if(type!=1)c->PSGetShaderResources(0,1,&mod);
  }
  if(type==1){
   ComPtr<ID3D11ShaderResourceView> detail;c->PSGetShaderResources(5,1,&detail);
   if(!detail)return miss(__LINE__);
   ComPtr<ID3D11Resource> res;detail->GetResource(&res);ComPtr<ID3D11Texture2D> t;
   if(FAILED(res.As(&t)))return miss(__LINE__);
   D3D11_TEXTURE2D_DESC desc;t->GetDesc(&desc);
   if(desc.Width!=1||desc.Height!=1)return miss(__LINE__);
  }
  metal.Reset();color.Reset();
  c->PSGetShaderResources(layout.metal,1,&metal);c->PSGetShaderResources(layout.color,1,&color);
  gains.Reset();offset=size=0;
  c->PSGetConstantBuffers1(2,1,&gains,&offset,&size);
  if(type==27||type==25||type==21||type==20||(type>=10&&type<=13)||type==15||type==18||type>=30)return captureLayers(c,type,first,count);
  if(!metal||!color||!gains||size<=layout.gain)return miss(__LINE__);
  if(type==4){
   c->PSGetShaderResources(3,1,&detailMap);
   if(!detailMap||size<3)return miss(__LINE__);
   D3D11_SHADER_RESOURCE_VIEW_DESC view{};detailMap->GetDesc(&view);
   if(view.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2D)return miss(__LINE__);
  }
  if(!bindArray(metal))return miss(__LINE__);
  if(!bindArray(color))return miss(__LINE__);
  auto key=Key{metal.Get(),color.Get(),detailMap.Get(),(type==7||type==14)};
  bool fresh=!tiles.contains(key);
  if(fresh){
   UINT w=0,h=0;
   for(auto view:{metal.Get(),color.Get()}){
    D3D11_SHADER_RESOURCE_VIEW_DESC s{};view->GetDesc(&s);
    if(s.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2DARRAY)return miss(__LINE__);
    ComPtr<ID3D11Resource> res;view->GetResource(&res);ComPtr<ID3D11Texture2D> t;
    if(FAILED(res.As(&t)))return miss(__LINE__);
    D3D11_TEXTURE2D_DESC desc;t->GetDesc(&desc);
    UINT mip=s.Texture2DArray.MostDetailedMip;
    w=std::max(w,desc.Width>>mip);h=std::max(h,desc.Height>>mip);
   }
   if(!w||!h||w>16384||h>16384)return miss(__LINE__);
   if(detailMap){
    ComPtr<ID3D11Resource> res;detailMap->GetResource(&res);ComPtr<ID3D11Texture2D> tex;
    if(FAILED(res.As(&tex)))return miss(__LINE__);
    D3D11_TEXTURE2D_DESC desc;tex->GetDesc(&desc);
    D3D11_SHADER_RESOURCE_VIEW_DESC view;detailMap->GetDesc(&view);
    if((desc.Width>>view.Texture2D.MostDetailedMip)!=w||(desc.Height>>view.Texture2D.MostDetailedMip)!=h)return miss(__LINE__);
   }
   if(footprint(w,h)>16384*12288-cursor)return miss(__LINE__);
   tiles.emplace(key,Tile{cursor%16384,cursor/16384,w,h,metal,color,detailMap});
   cursor+=footprint(w,h);
  }
  auto& t=tiles.at(key);
  data={t.x,t.y,t.w,t.h,first,count,UINT(fresh),layout.gain|(layout.palette?16u:0u)|((type==7||type==14)?32u:0u)|(type<<16)};
  if(type==4){
   if(count*4>16384*12288-cursor)return miss(__LINE__);
   if(!sourceBC4){
    D3D11_SHADER_RESOURCE_VIEW_DESC view{};detailMap->GetDesc(&view);
    ComPtr<ID3D11Resource> res;detailMap->GetResource(&res);
    ComPtr<ID3D11Texture2D> tex;GPU(res.As(&tex));
    D3D11_TEXTURE2D_DESC desc;tex->GetDesc(&desc);
    if(view.Format==DXGI_FORMAT_BC4_UNORM && desc.Width==1024 && desc.Height==1024 &&
       desc.MipLevels==11 && desc.ArraySize==1 && !view.Texture2D.MostDetailedMip && view.Texture2D.MipLevels>=11){

     sourceBC4=detailMap;sourceColor=color;
    }
   }
   data[9]=sourceBC4.Get()==detailMap.Get()&&sourceColor.Get()==color.Get();
   data[7]|=64;data[8]=cursor;cursor+=count*4;return 3;
  }
  if(mod){
   if(count*3>16384*12288-cursor)return miss(__LINE__);
   data[7]|=128;data[8]=cursor;cursor+=count*3;
  }
  return type==14?6:type==17?7:layout.palette?2:1;
 }
 // b1 includes a per-draw table of independent map origins and dimensions.
 std::array<UINT,56> data{};
 struct Layer {UINT start,w,h,lastMip;bool array;ComPtr<ID3D11ShaderResourceView> view;};
 std::map<ID3D11ShaderResourceView*,Layer> layers;
 std::vector<Layer> pending;
 UINT captureLayers(ID3D11DeviceContext4* c,UINT type,UINT first,UINT count){
  const UINT used=type==10?7:type==11?0x6e0:type==12?0x3fc:type==13?6:type==15?0x1fe:type==18?15:type==20?6:type==21?3:type==27?0xd:type==25?0x68:type==30?0xdf:17;
  if(type>=31){
   c->PSGetShaderResources(1,1,&volA);c->PSGetShaderResources(3,1,&volB);
   if(!volA||!volB)return miss(__LINE__);
  }
  UINT registers=type==10?8:type==11?22:(type==12||type==15)?58:type==13?5:type==30?15:type>=31?20:type==20||type==21?0:8;
  if(size<(type>=31?12:registers))return miss(__LINE__);
  pending.clear();
  UINT next=layerCursor;
  data={type,registers,0,0,first,count,0,512};
  for(UINT j=0;j<11;j++)if(used&(1u<<j)){
   ComPtr<ID3D11ShaderResourceView> view;c->PSGetShaderResources(j,1,&view);
   if(!view&&((type==12&&j>=5&&j<=8)||(type==15&&j>=4&&j<=7)))continue;
   if(!view)return miss(__LINE__);
   Layer tile{};
   auto cached=layers.find(view.Get());
   if(cached!=layers.end())tile=cached->second;
   else{
    D3D11_SHADER_RESOURCE_VIEW_DESC s{};view->GetDesc(&s);
    bool array=s.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
    if(!array&&s.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2D)return miss(__LINE__);
    ComPtr<ID3D11Resource> res;view->GetResource(&res);ComPtr<ID3D11Texture2D> t;
    if(FAILED(res.As(&t)))return miss(__LINE__);
    D3D11_TEXTURE2D_DESC desc;t->GetDesc(&desc);
    UINT mip=array?s.Texture2DArray.MostDetailedMip:s.Texture2D.MostDetailedMip;
    UINT w=std::max(1u,desc.Width>>mip),h=std::max(1u,desc.Height>>mip);
    if(footprint(w,h)>16384*12288-next)return miss(__LINE__);
    const UINT levels=std::min(desc.MipLevels-mip,array?s.Texture2DArray.MipLevels:s.Texture2D.MipLevels);
    if(!levels||levels>16)return miss(__LINE__);
    tile={next,w,h,levels-1,array,view};pending.push_back(tile);next+=footprint(w,h);
   }
   UINT dest=type==15?j+1:j;
   data[12+4*dest]=(tile.start%16384)|((tile.lastMip&3)<<14);data[13+4*dest]=(tile.start/16384)|((tile.lastMip>>2)<<14);
   data[14+4*dest]=tile.w;data[15+4*dest]=tile.h;
  }
  if(11+registers+3*count>16384*12288-cursor)return miss(__LINE__);
  layerCursor=next;data[8]=cursor;cursor+=11+registers+3*count;
  for(auto& l:pending)layers.emplace(l.view.Get(),l);
  return (type==25||type==27)?1:type==12||type==15?4:type==13?5:type==20?8:type==21?9:type>=31?10:3;
 }
 ComPtr<ID3D11ShaderResourceView> tint,metal,color,detailMap,mod,volA,volB;
 ComPtr<ID3D11Buffer> gains;
 UINT offset=0,size=0;
 void finish(ID3D11DeviceContext4* c,ID3D11ShaderResourceView* ids){
  auto count=data[5];
  ComPtr<ID3DDeviceContextState> prev;c->SwapDeviceContextState(bakeState.Get(),&prev);
  // Only this pass uses bakeState. Keep immutable bindings across draw calls.
  if(!bakeBound){
   c->CSSetShader(bake.Get(),nullptr,0);
   c->CSSetConstantBuffers(1,1,params.GetAddressOf());
   ID3D11UnorderedAccessView* targets[]={pixels.Get(),links.Get(),layerPixels.Get(),detailPixels.Get()};
   c->CSSetUnorderedAccessViews(1,4,targets,nullptr);
   bakeBound=true;
  }
  if(!gains)c->CSSetConstantBuffers(2,1,gains.GetAddressOf());
  else if(!offset && size%16)c->CSSetConstantBuffers(2,1,gains.GetAddressOf());
  else c->CSSetConstantBuffers1(2,1,gains.GetAddressOf(),&offset,&size);
  ID3D11ShaderResourceView* src[]={metal.Get(),color.Get(),tint.Get(),ids,detailMap.Get(),mod.Get(),volA.Get(),volB.Get()};
  c->CSSetShaderResources(1,8,src);
  if(data[7]==512){
   for(auto& l:pending){
    auto upload=data;
    upload[0]=l.start;upload[1]=l.array;upload[2]=l.w;upload[3]=l.h;upload[7]=1024;
    c->UpdateSubresource(params.Get(),0,nullptr,upload.data(),0,0);
    c->CSSetShaderResources(l.array?2:5,1,l.view.GetAddressOf());
    UINT groups=(footprint(l.w,l.h)+63)/64;
    c->Dispatch(std::min(1024u,groups),(groups+1023)/1024,1);
   }
   count=std::max(count,11+data[1]);
  }
  c->UpdateSubresource(params.Get(),0,nullptr,data.data(),0,0);
  // One group per 64 triangles followed by one per 64 texels across all mip levels.
  UINT groups=(count+63)/64+(data[6]?(footprint(data[2],data[3])+63)/64:0u);
  c->Dispatch(std::min(1024u,groups),(groups+1023)/1024,1);
  ID3D11ShaderResourceView* empty[8]{};
  c->CSSetShaderResources(1,8,empty);
  c->SwapDeviceContextState(prev.Get(),nullptr);
 }
};
}
