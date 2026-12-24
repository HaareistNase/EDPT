// Included in edpt_live_camera, under the existing identity guard.
inline bool candidate107(UINT n,UINT64 vs){
 return (vs==0x28d1b2fd91879aa8ULL && (n==2286||n==4461||n==1749||n==1062)) ||
        (vs==0x546890afbe934d6fULL && n==324) || (vs==0x1bc4d64051efdefULL && n==336);
}
inline bool slice107(ID3D11DeviceContext* ctx,ID3D11Texture2D* tex,D3D11_TEXTURE2D_DESC t,
                     UINT mip,UINT slice,UINT format,bool array){
 if(t.SampleDesc.Count!=1||t.BindFlags!=D3D11_BIND_SHADER_RESOURCE||t.Usage==D3D11_USAGE_DYNAMIC||
    mip>=t.MipLevels||mip>=32||slice>=t.ArraySize)return false;
 for(auto& q:textureJobs)if(q.source.Get()==tex&&q.mip==mip&&q.format==format&&q.slice==slice&&q.array==array)return true;
 TextureJob j;j.context=ctx;j.source=tex;j.format=format;j.mip=mip;j.slice=slice;j.array=array;
 j.w=std::max(1u,t.Width>>mip);j.h=std::max(1u,t.Height>>mip);
 j.row=(j.w+3)/4;j.rows=(j.h+3)/4;
 switch(format){
 case 71:case 72:case 80:case 81:j.row*=8;break;
 case 74:case 75:case 77:case 78:case 83:case 84:case 95:case 96:case 98:case 99:j.row*=16;break;
 case 28:case 29:case 87:case 91:j.row=j.w*4;j.rows=j.h;break;
 case 61:j.row=j.w;j.rows=j.h;break;
 case 49:j.row=j.w*2;j.rows=j.h;break;
 default:return false;
 }
 uint64_t bytes=uint64_t(j.row)*j.rows;
 if(!bytes||bytes>16ull*1024*1024||textureJobs.size()>=256||textureBytes+bytes>256ull*1024*1024)return false;
 j.address=uintptr_t(tex);j.sourceSub=D3D11CalcSubresource(mip,slice,t.MipLevels);
 textureJobs.push_back(std::move(j));textureBytes+=bytes;return true;
}
inline void capture107(ID3D11DeviceContext* c,UINT n,UINT instances,UINT start,INT base,UINT first,UINT64 vs) noexcept {
 try{
 static UINT64 session=0,anchor=~0ull;static UINT instance=0;static std::map<UINT,UINT> seen;
 if(!edpt_compositor74::state.active||instances!=1||!startTick)return;
 if(session!=startTick){session=startTick;seen.clear();anchor=~0ull;}
 if(n==186915&&vs==0x1393c4a69e90b3f7ULL){anchor=frame;instance=first;}
 bool material=(vs==0x1393c4a69e90b3f7ULL || vs==0x2778ca603b194db9ULL);
 bool trim=vs==0x4b621c3d293a069cULL&&(n==127629||n==2550);
 if(!trim||base<0||seen[n])return;
 ComPtr<ID3D11Buffer> vb,ib;UINT stride=0,off=0,io=0;DXGI_FORMAT fmt{};
 c->IAGetVertexBuffers(1,1,&vb,&stride,&off);c->IAGetIndexBuffer(&ib,&fmt,&io);
 if(!vb||!ib||stride!=40||fmt!=DXGI_FORMAT_R16_UINT)return;
 ComPtr<ID3D11PixelShader> ps;c->PSGetShader(&ps,nullptr,nullptr);if(!ps)return;
 UINT64 hash=0;UINT len=8;ps->GetPrivateData(kEdpeShaderHashGuid,&len,&hash);
 wchar_t exe[32768]{};auto size=GetModuleFileNameW(nullptr,exe,32768);if(!size||size>=32768)return;
 auto dir=std::filesystem::path(exe).parent_path()/L"edpt-trim-v110"/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(startTick));
 std::filesystem::create_directories(dir);
 auto stem=dir/std::to_string(n);std::ofstream f(stem.string()+".csv");if(!f)return;
 f<<"draw,"<<frame<<","<<n<<","<<start<<","<<base<<","<<first<<","<<vs<<","<<hash<<"\n";
 ExtractionScope scope;ComPtr<ID3D11Device> dev;c->GetDevice(&dev);
 auto copy=[&](ID3D11Buffer* b,UINT64 offset,UINT bytes,std::string name){
  D3D11_BUFFER_DESC bd{};b->GetDesc(&bd);
  if(offset>=bd.ByteWidth||emJobs.size()>=64)return;
  bytes=std::min(bytes,bd.ByteWidth-UINT(offset));if(!bytes||emBytes+bytes>16ull*1024*1024)return;
  D3D11_BUFFER_DESC sd{};sd.ByteWidth=bytes;sd.Usage=D3D11_USAGE_STAGING;sd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  EmJob j;j.ctx=c;j.bytes=bytes;j.path=stem.string()+"_"+name+".bin";
  if(FAILED(dev->CreateBuffer(&sd,nullptr,&j.staging)))return;
  D3D11_BOX box{UINT(offset),0,0,UINT(offset)+bytes,1,1};
  if(bd.BindFlags&D3D11_BIND_CONSTANT_BUFFER){if(offset||bytes!=bd.ByteWidth)return;c->CopyResource(j.staging.Get(),b);}
  else c->CopySubresourceRegion(j.staging.Get(),0,0,0,0,b,0,&box);
  emJobs.push_back(std::move(j));emBytes+=bytes;f<<"buffer,"<<name<<","<<bytes<<"\n";
 };
 if(!material){copy(ib.Get(),io+2ull*start,2*n,"ib");copy(vb.Get(),off+40ull*base,40*std::min(n,65536u),"vb");}

 if(trim){
  auto capture=[&](bool vsStage,UINT slot,UINT stride){
   ComPtr<ID3D11ShaderResourceView> view;
   if(vsStage)c->VSGetShaderResources(slot,1,&view);else c->PSGetShaderResources(slot,1,&view);
   if(!view)return;
   D3D11_SHADER_RESOURCE_VIEW_DESC d{};view->GetDesc(&d);
   if(d.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER)return;
   ComPtr<ID3D11Resource> res;view->GetResource(&res);
   ComPtr<ID3D11Buffer> b;if(FAILED(res.As(&b)))return;
   D3D11_BUFFER_DESC bd{};b->GetDesc(&bd);
   if(bd.StructureByteStride!=stride)return;
   std::string name=std::string(vsStage?"vs":"ps")+std::to_string(slot);
   UINT idx=vsStage?first:0;
   if(idx>=d.Buffer.NumElements)return;
   UINT count=vsStage?1:std::min(d.Buffer.NumElements,4194304u/stride);
   f<<"structured,"<<name<<","<<stride<<","<<idx<<","<<count<<","<<d.Buffer.NumElements<<"\n";
   copy(b.Get(),(UINT64(d.Buffer.FirstElement)+idx)*stride,count*stride,name);
  };
  capture(true,33,336);
  for(UINT i=0;i<16;i++){
   ComPtr<ID3D11ShaderResourceView> srv;c->PSGetShaderResources(i,1,&srv);
   if(!srv)continue;
   ComPtr<ID3D11Resource> res;srv->GetResource(&res);ComPtr<ID3D11Buffer> buf;
   if(FAILED(res.As(&buf)))continue;
   D3D11_BUFFER_DESC bd{};buf->GetDesc(&bd);
   if(bd.StructureByteStride)capture(false,i,bd.StructureByteStride);
  }
 }
 ComPtr<ID3D11DeviceContext1> c1;c->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf()));
 for(UINT i=0;i<14;i++){
  ComPtr<ID3D11Buffer> cb;UINT from=0,total=0;
  if(c1)c1->PSGetConstantBuffers1(i,1,&cb,&from,&total);else c->PSGetConstantBuffers(i,1,&cb);
  if(cb){f<<"cb,"<<i<<","<<from<<","<<total<<"\n";if(i==2)copy(cb.Get(),0,65536,"cb2");}
 }
 for(UINT i=0;i<128;i++){
  ComPtr<ID3D11ShaderResourceView> view;c->PSGetShaderResources(i,1,&view);if(!view)continue;
  D3D11_SHADER_RESOURCE_VIEW_DESC d{};view->GetDesc(&d);
  ComPtr<ID3D11Resource> res;view->GetResource(&res);ComPtr<ID3D11Texture2D> t;
  f<<"srv,"<<i<<","<<UINT(d.Format)<<","<<UINT(d.ViewDimension)<<"\n";
  if(FAILED(res.As(&t)))continue;
  D3D11_TEXTURE2D_DESC td{};t->GetDesc(&td);bool array=d.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
  if(!array&&d.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2D)continue;
  UINT mip=d.Texture2D.MostDetailedMip,lo=array?d.Texture2DArray.FirstArraySlice:0,num=array?d.Texture2DArray.ArraySize:1;
  f<<"view,"<<i<<","<<lo<<","<<num<<","<<mip<<","<<td.Width<<","<<td.Height<<","<<td.BindFlags<<"\n";
  for(UINT j=0;j<num&&j<64&&lo+j<td.ArraySize;j++){
   bool queued=slice107(c,t.Get(),td,mip,lo+j,UINT(d.Format),array);
   f<<"texture,"<<i<<","<<uintptr_t(t.Get())<<","<<mip<<","<<UINT(d.Format)<<","<<(array?int(lo+j):-1)<<","<<queued<<"\n";
  }
 }
 f.close();seen[n]=1;
 surface_dump(c,ps.Get(),100000+n);material_state_dump(c,100000+n);
 char msg[170];sprintf_s(msg,"V107 candidate indices=%u VS=%llu PS=%llu frame=%llu",n,vs,hash,(unsigned long long)frame);edpt_compositor74::log(msg);
 }catch(...){edpt_compositor74::log("V107 capture exception");}
}
