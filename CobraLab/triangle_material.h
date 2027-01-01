#pragma once
#include "gpu_feed.h"
#include "decal_decoder.h"
#include "bake_constants.h"
#include "gpu_phase.h"
#include <map>
#include <unordered_set>
#include "static_links.h"
#include "texture_writes.h"
#include "feed_generated/delta.h"
#include "feed_generated/grouped.h"
#include <tuple>
namespace feed {
#include "variants.inl"
// Immutable index, built in reverse to preserve first-match priority.
// A bucket narrows the search only. Both full digests still have to match.
struct LayoutIndex {
 static constexpr UINT n=UINT(std::size(layouts));
 static_assert(n<256);
 BYTE head[256]{},next[n]{};
 static constexpr BYTE bucket(const Digest& v,const Digest& p){return v[0]^p[1];}
 LayoutIndex(){
  for(UINT j=n;j;--j){
   auto& l=layouts[j-1];auto& start=head[bucket(l.vs,l.ps)];
   next[j-1]=start;start=BYTE(j);
  }
 }
 UINT find(const Digest& v,const Digest& p)const{
  for(UINT j=head[bucket(v,p)];j;j=next[j-1]){
   const auto& l=layouts[j-1];
   if(l.vs==v&&l.ps==p)return j-1;
  }
  return n;
 }
};
inline const LayoutIndex materialLookup{};
// One material index per primitive. Reuse only tiles whose sources, versions
// and locations match the previous committed frame. Known shaders retain priority over structural decoding.
struct TriangleMaterials {
 Shared layerAtlas,atlas,index,uv;
 ComPtr<ID3D11UnorderedAccessView> layerPixels,pixels,links,coords;
 ComPtr<ID3D11ComputeShader> bake;
 BakeConstants params;
 ComPtr<ID3DDeviceContextState> bakeState;
 bool bakeBound=false;
 ComPtr<ID3D11ComputeShader> delta,standard;
 bool deltaEnabled=false;
 void chooseDelta(bool enable){
  bool next=enable&&delta;
  if(next!=deltaEnabled){bake=next?delta:standard;deltaEnabled=next;bakeBound=false;}
 }
 std::vector<BakeConstants::Data> deferred;
 UINT combined=0;
 using Key=std::tuple<ID3D11ShaderResourceView*,ID3D11ShaderResourceView*,ID3D11ShaderResourceView*,bool>;
 TextureWrites writes;
 struct Tile {
  UINT x,y,w,h; ComPtr<ID3D11ShaderResourceView> metal,color,detailMap;bool ready=false;
  TextureWrites::Stamp metalStamp{},colorStamp{};
 };
 Tile* building=nullptr;
 std::map<Key,Tile> tiles,previousTiles;
 StaticLinks ranges;
 UINT64 savedTexels=0;
 // Never key content by an address alone. The SRVs retain their resources.
 bool reuse(const Key& key,const Tile& t){
  auto old=previousTiles.find(key);
  if(old==previousTiles.end()||t.detailMap)return false;
  auto& v=old->second;
  return v.x==t.x&&v.y==t.y&&v.w==t.w&&v.h==t.h&&
         t.metalStamp&&t.colorStamp&&v.metalStamp==t.metalStamp&&v.colorStamp==t.colorStamp;
 }
 // The bake shader reads Texture2DArray. Expose a plain view as one
 // slice of the same resource, preserving its typed format and mip range.
 using View=ComPtr<ID3D11ShaderResourceView>;
 struct ViewPair {
  View original,array;
  bool persistent=false,tracked=false,used=true;
 };
 std::map<ID3D11ShaderResourceView*,ViewPair> arrayViews;
 bool bindArray(View& view){
  auto found=arrayViews.find(view.Get());
  if(found!=arrayViews.end()){found->second.used=true;view=found->second.array;return true;}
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
  ViewPair pair{view,array};
  ComPtr<ID3D11Texture2D> texture;
  if(SUCCEEDED(resource.As(&texture))){
   D3D11_TEXTURE2D_DESC d;texture->GetDesc(&d);
   pair.persistent=TextureWrites::immutable(d);
   pair.tracked=TextureWrites::eligible(d);
  }
  arrayViews.emplace(view.Get(),std::move(pair));
  view=array;
  return true;
 }

 static UINT footprint(UINT w,UINT h){
  UINT size=0;
  do{size+=std::max(w,1u)*std::max(h,1u);w>>=1;h>>=1;}while(w||h);
  return size;
 }
 // Total occupied size is still checked against the original atlas capacity.
 // Keep per-draw records at the high end so changing primitive counts do
 // not displace unrelated images. Lock the layout for the entire frame.
 UINT cursor=0,layerCursor=0,metadata=0;
 bool split=false;
 UINT reserveMeta(UINT n){
  UINT start=cursor;cursor+=n;
  if(!split)return start;
  metadata+=n;return 16384*12288-metadata;
 }
 Shared detailBC4;
 ComPtr<ID3D11UnorderedAccessView> detailPixels;
 ComPtr<ID3D11ShaderResourceView> sourceBC4,sourceColor;
 void begin(){
  discardBatch();deferred.clear();combined=0;
  if(ranges.committed){previousTiles.swap(tiles);previousLayers.swap(layers);}
  else {previousTiles.clear();previousLayers.clear();}
  writes.begin();metadata=0;split=writes.active;
  // Retaining the array wrapper preserves view identity. Content needs its own revision check.
  if(arrayViews.size()>1024)arrayViews.clear();
  else for(auto i=arrayViews.begin();i!=arrayViews.end();){
   // Never pin streaming DEFAULT sources beyond a one-frame absence.
   auto& pair=i->second;
   if(!pair.persistent&&(!writes.active||!pair.tracked||!pair.used))i=arrayViews.erase(i);
   else {pair.used=false;++i;}
  }
  std::erase_if(previousTiles,[](const auto& pair){
   auto& t=pair.second;
   return !t.ready||t.detailMap||!t.metalStamp||!t.colorStamp;
  });
  std::erase_if(previousLayers,[](const auto& pair){return !pair.second.stamp;});
  building=nullptr;ranges.begin();savedTexels=0;missing={};sourceBC4.Reset();sourceColor.Reset();layerCursor=0;layers.clear();tiles.clear();cursor=0;}
 UINT triangleCapacity=0;
 void init(ID3D11Device* a,ID3D12Device* d,ID3DBlob* shader,UINT vertexRows=4096){
  auto make=[&](Shared& s,auto& u,UINT w,UINT h,DXGI_FORMAT f){
   s.init(a,d,w,h,f,D3D11_BIND_UNORDERED_ACCESS|D3D11_BIND_SHADER_RESOURCE);
   GPU(a->CreateUnorderedAccessView(s.texture.Get(),nullptr,&u));
  };
  make(detailBC4,detailPixels,1,1,DXGI_FORMAT_R16G16B16A16_FLOAT);
  make(layerAtlas,layerPixels,16384,12288,DXGI_FORMAT_R16G16B16A16_UINT);
  // LIT needs at most two words per draw. Keep the old logical capacity
  // checks unchanged so a failed material cannot turn into a different hit.
  triangleCapacity=4096u*vertexRows/3u;
  const UINT triangles=triangleCapacity;
  const UINT rows=(1u+22u*((triangles+10u)/11u)+16383u)/16384u;
  make(atlas,pixels,16384,rows,DXGI_FORMAT_R16G16B16A16_UINT);
  make(index,links,4096,(vertexRows+2)/3,DXGI_FORMAT_R32G32B32A32_UINT);
  make(uv,coords,4096,vertexRows,DXGI_FORMAT_R32G32B32A32_FLOAT);
  GPU(a->CreateComputeShader(shader->GetBufferPointer(),shader->GetBufferSize(),nullptr,&bake));
  standard=bake;
  D3D11_FEATURE_DATA_FORMAT_SUPPORT2 fmt{DXGI_FORMAT_R16G16B16A16_UINT};
  if(SUCCEEDED(a->CheckFeatureSupport(D3D11_FEATURE_FORMAT_SUPPORT2,&fmt,sizeof(fmt)))&&
     (fmt.OutFormatSupport2&D3D11_FORMAT_SUPPORT2_UAV_TYPED_LOAD))
   a->CreateComputeShader(deltaShader,sizeof(deltaShader),nullptr,&delta);
  spans.reserve(4096);params.init(a);
  D3D11_BUFFER_DESC b{(4096*56+131072)*4,D3D11_USAGE_DYNAMIC,D3D11_BIND_SHADER_RESOURCE,D3D11_CPU_ACCESS_WRITE};
  D3D11_SHADER_RESOURCE_VIEW_DESC view{};view.Format=DXGI_FORMAT_R32G32B32A32_UINT;
  view.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;view.Buffer.NumElements=b.ByteWidth/16;
  if(SUCCEEDED(a->CreateBuffer(&b,nullptr,&table))&&SUCCEEDED(a->CreateShaderResourceView(table.Get(),&view,&tableView)))
   a->CreateComputeShader(groupedShader,sizeof(groupedShader),nullptr,&grouped);

 }
 decal::Cache decoder;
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
  terrainSurface=false;building=nullptr;lastVS={};lastPS={};rejectAt=0;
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
  UINT type=materialLookup.find(v,p);
  if(type==std::size(layouts)){
   auto plan=decoder.lookup(v,p,[&]{
    if(p==layouts[20].ps&&decal::textStream(decal::read(vs,kEdpeVertexBytecodeGuid)))return decal::Plan{20};
    auto pixel=decal::read(ps.Get(),kEdpePixelBytecodeGuid);
    if(pixel.empty())return decal::Plan{};
    if(decal::groundSurface(pixel))return decal::Plan{decal::groundKind};
    return decal::decode(decal::read(vs,kEdpeVertexBytecodeGuid),pixel);
   });
   if(plan.kind==decal::groundKind){terrainSurface=true;return 0;}
   if(plan.kind==20)type=20;
   else {
   if(!plan.kind||!decal::stateOK(c,plan.kind))return miss(__LINE__);
   if(plan.kind==40||plan.kind==41){
    data={43,0,0,0,first,count,0,256};return 11;
   }
   metal.Reset();color.Reset();detailMap.Reset();tint.Reset();mod.Reset();volA.Reset();volB.Reset();gains.Reset();
   offset=size=0;
   c->PSGetConstantBuffers1(2,1,&gains,&offset,&size);
   if(!gains)return miss(__LINE__);
   return captureLayers(c,plan.kind,first,count,&plan);
   }
  }
  // Primary colour is already blended in the MRTs. Only coverage tests
  // need atlas coordinates. Preserve glass, masked geometry and prepasses.
  if(type!=13&&type!=27&&type!=42){
   bool overlay=type==7||type==14||type==20||type==21||(type>=30&&type<=41);
   UINT kind=overlay?43u:(type==6||type==28||type==29)?type:~0u;
   data={kind,0,0,0,first,count,0,256};
   return 11;
  }
  auto& layout=layouts[type];
  volA.Reset();volB.Reset();mod.Reset();detailMap.Reset();tint.Reset();metal.Reset();color.Reset();gains.Reset();offset=size=0;
  if(type==6||type==28||type==29){data={type,0,0,0,first,count,0,0x100};return 1;}
  if(type==27||type==25||type==21||type==20||(type>=10&&type<=13)||type==15||type==18||type>=30){
   c->PSGetConstantBuffers1(2,1,&gains,&offset,&size);
   return captureLayers(c,type,first,count);
  }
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
   TextureWrites::Stamp revisions[2]{};
   UINT sourceIndex=0;
   for(auto view:{metal.Get(),color.Get()}){
    D3D11_SHADER_RESOURCE_VIEW_DESC s{};view->GetDesc(&s);
    if(s.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2DARRAY)return miss(__LINE__);
    ComPtr<ID3D11Resource> res;view->GetResource(&res);ComPtr<ID3D11Texture2D> t;
    if(FAILED(res.As(&t)))return miss(__LINE__);
    D3D11_TEXTURE2D_DESC desc;t->GetDesc(&desc);
    if(!detailMap)revisions[sourceIndex++]=writes.observe(res.Get(),desc);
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
   tiles.emplace(key,Tile{(cursor-metadata)%16384,(cursor-metadata)/16384,w,h,metal,color,detailMap,false,revisions[0],revisions[1]});
   cursor+=footprint(w,h);
  }
  auto& t=tiles.at(key);
  if(fresh&&reuse(key,t)){fresh=false;t.ready=true;savedTexels+=footprint(t.w,t.h);}
  if(fresh)building=&t;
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
   data[7]|=64;data[8]=reserveMeta(count*4);return 3;
  }
  if(mod){
   if(count*3>16384*12288-cursor)return miss(__LINE__);
   data[7]|=128;data[8]=reserveMeta(count*3);
  }
  return type==14?6:type==17?7:layout.palette?2:1;
 }
 // b1 includes a per-draw table of independent map origins and dimensions.
 bool terrainSurface=false;
 std::array<UINT,56> data{};
 struct Layer {UINT start,w,h,lastMip;bool array;ComPtr<ID3D11ShaderResourceView> view;TextureWrites::Stamp stamp{};};
 std::map<ID3D11ShaderResourceView*,Layer> layers,previousLayers;
 std::vector<Layer> pending,added;
 UINT captureLayers(ID3D11DeviceContext4* c,UINT type,UINT first,UINT count,const decal::Plan* plan=nullptr){
  const UINT used=type==42?13:type==40?3:type==41?15:type==10?7:type==11?0x6e0:type==12?0x3fc:type==13?6:type==15?0x1fe:type==18?15:type==20?6:type==21?3:type==27?0xd:type==25?0x68:type==30?0xdf:17;
  if(!plan&&type>=31){
   c->PSGetShaderResources(1,1,&volA);c->PSGetShaderResources(3,1,&volB);
   if(!volA||!volB)return miss(__LINE__);
  }
  UINT registers=type==27?4:type==42?3:type==40?9:type==41?5:type==10?8:type==11?22:(type==12||type==15)?58:type==13?5:type==30?15:type>=31?20:type==20||type==21?0:8;
  if(size<(!plan&&type>=31?12:registers))return miss(__LINE__);
  pending.clear();added.clear();
  UINT next=layerCursor;
  data={type,registers,0,0,first,count,0,512};
  for(UINT j=0;j<11;j++)if(used&(1u<<j)){
   ComPtr<ID3D11ShaderResourceView> view;c->PSGetShaderResources(plan?plan->slot[j]:j,1,&view);
   if(plan&&view){D3D11_SHADER_RESOURCE_VIEW_DESC desc{};view->GetDesc(&desc);
    if(!decal::textureOK(type,j,desc))return miss(__LINE__);}
   if(!view&&((type==12&&j>=5&&j<=8)||(type==15&&j>=4&&j<=7)))continue;
   if(!view)return miss(__LINE__);
   Layer tile{};
   auto cached=layers.find(view.Get());
   if(cached!=layers.end())tile=cached->second;
   // Slots within this same draw may point to the exact same SRV.
   // added is local to this capture until the full draw passes validation.
   else if(auto same=std::find_if(added.begin(),added.end(),[&](const Layer& l){return l.view.Get()==view.Get();});same!=added.end())tile=*same;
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
    tile={next,w,h,levels-1,array,view,writes.observe(res.Get(),desc)};added.push_back(tile);next+=footprint(w,h);
   }
   UINT dest=type==15?j+1:j;
   data[12+4*dest]=(tile.start%16384)|((tile.lastMip&3)<<14);data[13+4*dest]=(tile.start/16384)|((tile.lastMip>>2)<<14);
   data[14+4*dest]=tile.w;data[15+4*dest]=tile.h;
  }
  if(11+registers+3*count>16384*12288-cursor)return miss(__LINE__);
  // Active LIT path only. No materialAt() and no t12 detail lookup.
  // Pairs are 11 texels apart as required by accepts(). Type 13 reads
  // only z+12, so shift its base down one and leave the first word unused.
  if((type!=13&&type!=27&&type!=42)||!count||first>=triangleCapacity)
   throw std::logic_error("unexpected LIT coverage layout");
  layerCursor=next;reserveMeta(11+registers+3*count);
  data[8]=1+22*(first/11)+first%11-(type==13?1u:0u);
  for(auto& l:added){
   layers.emplace(l.view.Get(),l);
   auto old=previousLayers.find(l.view.Get());
   if(old!=previousLayers.end()&&old->second.start==l.start&&l.stamp&&old->second.stamp==l.stamp)
    savedTexels+=footprint(l.w,l.h);
   else pending.push_back(l);
  }
  // LIT glass coverage uses only distance and the fade constants.
  return type==13?11:1;
 }
 ComPtr<ID3D11ShaderResourceView> tint,metal,color,detailMap,mod,volA,volB;
 ComPtr<ID3D11Buffer> gains;
 UINT offset=0,size=0;
 void enter(ID3D11DeviceContext4* c,ComPtr<ID3DDeviceContextState>& prev){
  c->SwapDeviceContextState(bakeState.Get(),&prev);
  // Only this pass uses bakeState. Keep immutable bindings across draw calls.
  if(!bakeBound){
   c->CSSetShader(bake.Get(),nullptr,0);
   ID3D11UnorderedAccessView* targets[]={pixels.Get(),links.Get(),layerPixels.Get(),detailPixels.Get()};
   c->CSSetUnorderedAccessViews(1,4,targets,nullptr);
   bakeBound=true;
  }
 }
 // CB-free draws only. SO has already captured IDs in non-overlapping ranges.
 bool defer(){
  if(data[7]!=512||data[1]||!pending.empty()||(data[0]!=20&&data[0]!=21))return false;
  deferred.push_back(data);return true;
 }
 // group.x + 1024*group.y is linear for any width when y is zero.
 // Only multi-row dispatches require the shader's 1024-group stride.
 static void dispatchBake(ID3D11DeviceContext4* c,UINT groups){
  if(groups<=D3D11_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION)c->Dispatch(groups,1,1);
  else c->Dispatch(1024,(groups+1023)/1024,1);
 }
 void publishLinks(ID3D11DeviceContext4* c,ID3D11ShaderResourceView* ids=nullptr){
  flushBatch(c,ids);
  ComPtr<ID3DDeviceContextState> prev;
  ranges.publish([&](StaticLinks::Run r){
   if(!ranges.dispatches)enter(c,prev);
   BakeConstants::Data cmd{r.type,0,0,0,r.first,r.count,0,256};
   params.upload(c,cmd);
   UINT groups=(r.count+63)/64;
   dispatchBake(c,groups);
  });
  if(!deferred.empty()){
   if(!ranges.dispatches)enter(c,prev);
   c->CSSetShaderResources(4,1,&ids);
   for(auto& cmd:deferred){
    params.upload(c,cmd);
    UINT groups=(std::max(11u,cmd[5])+63)/64;
    dispatchBake(c,groups);
   }
   ID3D11ShaderResourceView* empty=nullptr;c->CSSetShaderResources(4,1,&empty);
  }
  if(ranges.dispatches||!deferred.empty())c->SwapDeviceContextState(prev.Get(),nullptr);
 }
 struct BakeJob {
  BakeConstants::Data data;
  ComPtr<ID3D11Buffer> gains;
  UINT offset,size;
  View metal,color,tint,detailMap,mod,volA,volB;
  size_t first,last;
 };
 std::vector<BakeJob> jobs;
 std::vector<Layer> batchLayers;
 std::unordered_set<ID3D11Resource*> reads;
 bool batching=false,flushing=false;
 void discardBatch(){jobs.clear();batchLayers.clear();reads.clear();}
 bool track(ID3D11Resource* r){
  if(!r||reads.contains(r))return true;
  D3D11_RESOURCE_DIMENSION dim;r->GetType(&dim);
  UINT bind=0,misc=0,usage=0;
  auto inspect=[&](auto desc){bind=desc.BindFlags;misc=desc.MiscFlags;usage=desc.Usage;};
  if(dim==D3D11_RESOURCE_DIMENSION_BUFFER){
   D3D11_BUFFER_DESC b;static_cast<ID3D11Buffer*>(r)->GetDesc(&b);inspect(b);
  }else if(dim==D3D11_RESOURCE_DIMENSION_TEXTURE2D){
   D3D11_TEXTURE2D_DESC t;static_cast<ID3D11Texture2D*>(r)->GetDesc(&t);inspect(t);
  }else if(dim==D3D11_RESOURCE_DIMENSION_TEXTURE3D){
   D3D11_TEXTURE3D_DESC t;static_cast<ID3D11Texture3D*>(r)->GetDesc(&t);inspect(t);
  }else return false;
  if((bind&~(D3D11_BIND_CONSTANT_BUFFER|D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_VERTEX_BUFFER|D3D11_BIND_INDEX_BUFFER))||
     (misc&~(D3D11_RESOURCE_MISC_BUFFER_STRUCTURED|D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS|D3D11_RESOURCE_MISC_TEXTURECUBE)))return false;
  if(!batching&&usage!=D3D11_USAGE_IMMUTABLE)return false;
  reads.insert(r);return true;
 }
 bool trackView(ID3D11ShaderResourceView* v){
  if(!v)return true;
  ComPtr<ID3D11Resource> r;v->GetResource(&r);return track(r.Get());
 }
 void issue(ID3D11DeviceContext4* c,ID3D11ShaderResourceView* ids,BakeJob& job){
  auto& [data,gains,offset,size,metal,color,tint,detailMap,mod,volA,volB,first,last]=job;
  auto count=data[5];
  if(!gains)c->CSSetConstantBuffers(2,1,gains.GetAddressOf());
  else if(!offset && size%16)c->CSSetConstantBuffers(2,1,gains.GetAddressOf());
  else c->CSSetConstantBuffers1(2,1,gains.GetAddressOf(),&offset,&size);
  ID3D11ShaderResourceView* src[]={data[6]?metal.Get():nullptr,data[6]?color.Get():nullptr,tint.Get(),
    (data[7]==512||(data[7]&(16u|64u)))?ids:nullptr,data[6]?detailMap.Get():nullptr,mod.Get(),volA.Get(),volB.Get()};
  c->CSSetShaderResources(1,8,src);
  UINT extra=0;
  if(data[7]==512){
   data[9]=data[10]=data[11]=0;
   for(size_t i=first;i<last;i++){auto& l=batchLayers[i];
    auto upload=data;
    upload[0]=l.start;upload[1]=l.array;upload[2]=l.w;upload[3]=l.h;upload[7]=1024;

    c->CSSetShaderResources(l.array?2:5,1,l.view.GetAddressOf());
    UINT groups=(footprint(l.w,l.h)+63)/64;
    if(i+1==last){
     data[9]=l.start;data[10]=l.w|(l.h<<16);data[11]=l.array;
     extra=groups;++combined;
    }else{
     params.upload(c,upload);
     dispatchBake(c,groups);
    }
   }
   count=std::max(count,11+data[1]);
  }
  params.upload(c,data);
  // One group per 64 triangles followed by one per 64 texels across all mip levels.
  UINT groups=extra+(count+63)/64+(data[6]?(footprint(data[2],data[3])+63)/64:0u);
  dispatchBake(c,groups);
 }
 void finish(ID3D11DeviceContext4* c,ID3D11ShaderResourceView* ids){
  const size_t first=batchLayers.size();
  if(data[7]==512)batchLayers.insert(batchLayers.end(),pending.begin(),pending.end());
  jobs.push_back({data,gains,offset,size,data[6]?metal:nullptr,data[6]?color:nullptr,tint,
    data[6]?detailMap:nullptr,mod,volA,volB,first,batchLayers.size()});
  auto& j=jobs.back();
  bool safe=batching&&track(j.gains.Get());
  for(auto v:{j.metal.Get(),j.color.Get(),j.tint.Get(),j.detailMap.Get(),j.mod.Get(),j.volA.Get(),j.volB.Get()})
   if(safe&&!trackView(v))safe=false;
  for(size_t i=first;safe&&i<j.last;++i)safe=trackView(batchLayers[i].view.Get());
  if(building){building->ready=true;building=nullptr;}
  if(!safe||jobs.size()>=4096||!ids)flushBatch(c,ids);
 }
 ComPtr<ID3D11Buffer> table;
 View tableView;
 ComPtr<ID3D11ComputeShader> grouped;
 // Up to 12 original b2 ranges per batch, with no CPU reads of mapped game memory.
 // A thread group belongs to one draw. Its triangles, links and atlas cells
 // are disjoint from every other draw in this batch.
 struct Span {
  UINT begin,end,base,groups,n;
  std::array<ID3D11Buffer*,12> cb;
  std::array<UINT,12> offset,size;
 };
 std::vector<Span> spans;
 static UINT blocks(const BakeJob& j){
  return (std::max(j.data[5],j.data[7]==512?11u+j.data[1]:0u)+63)/64;
 }
 static bool mergeable(const BakeJob& j){
  return !j.data[6]&&j.first==j.last&&blocks(j)>0&&blocks(j)<=65536&&
    (!j.gains||(j.offset%16==0&&j.size%16==0&&j.size>0&&j.size<=4096));
 }
 void executeJobs(ID3D11DeviceContext4* c,ID3D11ShaderResourceView* ids){
  auto original=[&](){for(auto& j:jobs)issue(c,ids,j);};
  if(!grouped||jobs.size()<2||!ids){original();return;}
  D3D11_MAPPED_SUBRESOURCE mapped{};
  spans.clear();
  if(FAILED(c->Map(table.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped))){original();return;}
  auto out=static_cast<UINT*>(mapped.pData);
  UINT base=0;
  for(UINT first=0;first<jobs.size();){
   auto& seed=jobs[first];
   Span span{first,first,base};
   while(span.end<jobs.size()){
    auto& j=jobs[span.end];
    if(!mergeable(j)||j.tint!=seed.tint||j.mod!=seed.mod||j.volA!=seed.volA||j.volB!=seed.volB||
       base+span.groups+blocks(j)>131072)break;
    UINT slot=0;
    for(;slot<span.n;slot++)
     if(span.cb[slot]==j.gains.Get()&&span.offset[slot]==j.offset&&span.size[slot]==j.size)break;
    if(slot==12)break;
    if(slot==span.n){
     span.cb[slot]=j.gains.Get();span.offset[slot]=j.offset;span.size[slot]=j.size;++span.n;
    }
    memcpy(out+56*span.end,j.data.data(),sizeof(j.data));
    const UINT n=blocks(j);
    for(UINT k=0;k<n;k++)out[4096*56+base+span.groups+k]=span.end|(slot<<12)|(k<<16);
    span.groups+=n;++span.end;
   }
   if(span.end==first)++span.end;
   base+=span.groups;first=span.end;spans.push_back(span);
  }
  c->Unmap(table.Get(),0);
  bool alt=false;
  for(auto& span:spans){
   auto& j=jobs[span.begin];
   if(span.end==span.begin+1){
    if(alt){c->CSSetShader(bake.Get(),nullptr,0);alt=false;}
    issue(c,ids,j);continue;
   }
   if(!alt){c->CSSetShader(grouped.Get(),nullptr,0);alt=true;}
   c->CSSetConstantBuffers1(2,span.n,span.cb.data(),span.offset.data(),span.size.data());
   ID3D11ShaderResourceView* src[]={nullptr,nullptr,j.tint.Get(),ids,nullptr,j.mod.Get(),j.volA.Get(),j.volB.Get(),tableView.Get()};
   c->CSSetShaderResources(1,9,src);
   BakeConstants::Data cmd{span.base,span.groups};params.upload(c,cmd);
   dispatchBake(c,span.groups);
  }
  if(alt)c->CSSetShader(bake.Get(),nullptr,0);
  ID3D11Buffer* none[12]{};c->CSSetConstantBuffers(2,12,none);
  ID3D11ShaderResourceView* blank=nullptr;c->CSSetShaderResources(9,1,&blank);
 }
 void flushBatch(ID3D11DeviceContext4* c,ID3D11ShaderResourceView* ids){
  if(jobs.empty()||flushing)return;
  flushing=true;
  ComPtr<ID3DDeviceContextState> prev;enter(c,prev);
  struct Restore {
   TriangleMaterials& owner;
   ID3D11DeviceContext4* c;
   ID3DDeviceContextState* prev;
   ~Restore(){c->SwapDeviceContextState(prev,nullptr);owner.flushing=false;}
  } restore{*this,c,prev.Get()};
  executeJobs(c,ids);
  discardBatch();
  ID3D11ShaderResourceView* empty[8]{};
  c->CSSetShaderResources(1,8,empty);

 }
};
}
