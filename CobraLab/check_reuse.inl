 {
  auto& m=run->tri;
  ComPtr<ID3D11ComputeShader> old;
  GPU(a->CreateComputeShader(baseline65::bakeShader,sizeof(baseline65::bakeShader),nullptr,&old));
  auto selectKernel=[&](bool prior){
   m.bake.Swap(old);m.bakeBound=false;
  };
  auto read=[&](ID3D11Texture2D* texture,UINT width){
   D3D11_TEXTURE2D_DESC desc;texture->GetDesc(&desc);
   desc.Width=width;desc.Height=1;desc.BindFlags=desc.MiscFlags=0;
   desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
   ComPtr<ID3D11Texture2D> staging;GPU(a->CreateTexture2D(&desc,nullptr,&staging));
   D3D11_BOX box{0,0,0,width,1,1};
   c->CopySubresourceRegion(staging.Get(),0,0,0,0,texture,0,&box);
   D3D11_MAPPED_SUBRESOURCE map{};GPU(c->Map(staging.Get(),0,D3D11_MAP_READ,0,&map));
   std::vector<UINT> words(width*(desc.Format==DXGI_FORMAT_R32G32B32A32_UINT?4:2));
   memcpy(words.data(),map.pData,words.size()*4);c->Unmap(staging.Get(),0);return words;
  };
  auto finish=[&](){m.finish(c.Get(),run->stream.idSource.Get());};
  const UINT zero[4]{};
  UINT poison[4]={77,77,77,77};
  selectKernel(true);
  c->ClearUnorderedAccessViewUint(m.links.Get(),zero);
  m.data={6,0,0,0,0,33,0,256};finish();
  m.data={6,0,0,0,33,96,0,256};finish();
  m.data={28,0,0,0,133,2,0,256};finish();
  auto expected=read(m.index.texture.Get(),136);
  selectKernel(false);
  c->ClearUnorderedAccessViewUint(m.links.Get(),poison);
  auto links=[&](){
   m.begin();m.ranges.add(0,33,6);m.ranges.add(33,96,6);
   m.ranges.add(129,4,~0u);m.ranges.add(133,2,28);
   // No palette bound. Path64 relied on the initial clear for this return.
   m.data={0,0,0,0,135,1,0,16};finish();
   m.publishLinks(c.Get());
   return read(m.index.texture.Get(),136)==expected;
  };
  if(!links()||m.ranges.dispatches!=3)return 71;
  if(!links()||m.ranges.reused!=135||m.ranges.dispatches)return 72;
  m.begin();m.ranges.add(0,135,29);m.publishLinks(c.Get());
  if(m.ranges.reused||!links())return 73;
  m.begin();c->ClearUnorderedAccessViewUint(m.links.Get(),poison);
  if(!links()||m.ranges.reused)return 74;
  auto makeView=[&](D3D11_USAGE usage){
   D3D11_TEXTURE2D_DESC desc{2,2,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},usage,D3D11_BIND_SHADER_RESOURCE};
   UINT pixels[4]={0xff010203,0xff884421,0x51325521,0x00345678};
   D3D11_SUBRESOURCE_DATA src{pixels,8,0};
   ComPtr<ID3D11Texture2D> tex;GPU(a->CreateTexture2D(&desc,&src,&tex));
   TriangleMaterials::View v;GPU(a->CreateShaderResourceView(tex.Get(),nullptr,&v));
   if(!m.bindArray(v))throw std::runtime_error("array view");
   return v;
  };
  for(auto usage:{D3D11_USAGE_IMMUTABLE,D3D11_USAGE_DEFAULT}){
   m.begin();m.metal=makeView(usage);m.color=makeView(usage);
   auto key=TriangleMaterials::Key{m.metal.Get(),m.color.Get(),nullptr,false};
   TriangleMaterials::Tile tile{0,0,2,2,m.metal,m.color,{}};
   auto mark=[&](auto& view){
    ComPtr<ID3D11Resource> res;view->GetResource(&res);
    ComPtr<ID3D11Texture2D> tex;GPU(res.As(&tex));D3D11_TEXTURE2D_DESC desc;tex->GetDesc(&desc);
    return m.writes.observe(res.Get(),desc);
   };
   tile.metalStamp=mark(m.metal);tile.colorStamp=mark(m.color);
   m.building=&m.tiles.emplace(key,tile).first->second;m.data={0,0,2,2,0,1,1,0};
   auto building=m.building;m.building=nullptr;
   selectKernel(true);finish();auto ref=read(m.atlas.texture.Get(),5);selectKernel(false);
   if(!ref[0])return 75;
   m.building=building;finish();m.publishLinks(c.Get());m.begin();
   if(m.reuse(key,tile)!=(usage==D3D11_USAGE_IMMUTABLE))return 76;
   tile.x=1;if(m.reuse(key,tile))return 77;
   m.data[6]=usage==D3D11_USAGE_DEFAULT;finish();
   if(read(m.atlas.texture.Get(),5)!=ref)return 78;
  }
  m.begin();m.metal.Reset();m.color.Reset();
  auto imm=makeView(D3D11_USAGE_IMMUTABLE),mut=makeView(D3D11_USAGE_DEFAULT);
  ID3D11ShaderResourceView* pair[]={imm.Get(),mut.Get()};
  c->PSSetShaderResources(0,2,pair);
  for(int pass=0;pass<3;pass++){
   m.begin();
   if(m.captureLayers(c.Get(),21,0,1)!=9||m.pending.size()!=(pass==0?2:1))return 79;
   if(m.savedTexels!=(pass?5:0))return 80;
   finish();m.publishLinks(c.Get());
   auto layer=read(m.layerAtlas.texture.Get(),10);
   if(!layer[0]||memcmp(layer.data(),layer.data()+10,40))return 81;
  }
  if(!m.delta)return 83;
  auto before=read(m.layerAtlas.texture.Get(),10);
  auto meta=read(m.atlas.texture.Get(),11);
  auto ids=read(m.index.texture.Get(),1);
  m.chooseDelta(true);
  for(int iteration=0;iteration<3;++iteration){
   m.begin();
   if(m.captureLayers(c.Get(),21,0,1)!=9||m.defer())return 84;
   finish();
   if(m.combined!=1)return 85;
   if(m.captureLayers(c.Get(),21,1,1)!=9||!m.defer())return 86;
   m.publishLinks(c.Get(),run->stream.idSource.Get());
   auto both=read(m.index.texture.Get(),2);
   if(both[4]!=21||both[5]!=0xfffffffeu||both[6]!=14||both[7]!=25)return 90;
   if(read(m.atlas.texture.Get(),11)!=meta||read(m.index.texture.Get(),1)!=ids)return 87;
   auto layer=read(m.layerAtlas.texture.Get(),10);
   if(iteration==1&&layer==before)return 88;
   if(iteration!=1&&layer!=before)return 89;
   ComPtr<ID3D11Resource> res;mut->GetResource(&res);
   UINT pixels[4]={iteration?0xff010203u:0xff010204u,0xff884421,0x51325521,0x00345678};
   c->UpdateSubresource(res.Get(),0,nullptr,pixels,8,0);
  }
  m.chooseDelta(false);
  puts("PASS delta atlas change and revert, merged and deferred layers");
  std::swap(pair[0],pair[1]);c->PSSetShaderResources(0,2,pair);
  m.begin();if(m.captureLayers(c.Get(),21,0,1)!=9||m.pending.size()!=2)return 82;
  pair[0]=pair[1]=nullptr;c->PSSetShaderResources(0,2,pair);
  m.begin();
  if(frameWidth==3840){
   // Compare regular output against the previous kernel, including every mip.
   constexpr UINT dim=2048;
   D3D11_TEXTURE2D_DESC desc{dim,dim,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
   std::vector<UINT> pix(dim*dim);
   for(UINT i=0;i<pix.size();i++)pix[i]=i*2654435761u;
   D3D11_SUBRESOURCE_DATA src{pix.data(),dim*4,0};
   ComPtr<ID3D11Texture2D> tex;GPU(a->CreateTexture2D(&desc,&src,&tex));
   GPU(a->CreateShaderResourceView(tex.Get(),nullptr,&m.metal));
   if(!m.bindArray(m.metal))return 91;
   m.color=m.metal;m.data={0,0,dim,dim,0,0,1,32};
   auto snapshot=[&](){
    constexpr UINT w=16384;
    auto n=m.footprint(dim,dim);
    D3D11_TEXTURE2D_DESC s;m.atlas.texture->GetDesc(&s);s.Height=(n+w-1)/w;
    s.Usage=D3D11_USAGE_STAGING;s.CPUAccessFlags=D3D11_CPU_ACCESS_READ;s.MiscFlags=s.BindFlags=0;
    ComPtr<ID3D11Texture2D> temp;GPU(a->CreateTexture2D(&s,nullptr,&temp));
    D3D11_BOX b{0,0,0,w,s.Height,1};
    c->CopySubresourceRegion(temp.Get(),0,0,0,0,m.atlas.texture.Get(),0,&b);
    D3D11_MAPPED_SUBRESOURCE mapped{};GPU(c->Map(temp.Get(),0,D3D11_MAP_READ,0,&mapped));
    std::vector<UINT64> result(n);
    for(UINT y=0;y<s.Height;y++)memcpy(result.data()+y*w,(BYTE*)mapped.pData+y*mapped.RowPitch,8*std::min(w,n-y*w));
    c->Unmap(temp.Get(),0);return result;
   };
   selectKernel(true);finish();auto reference=snapshot();selectKernel(false);
   finish();if(snapshot()!=reference)return 92;
   m.chooseDelta(true);finish();if(snapshot()!=reference)return 93;
   UINT other=~pix[0];D3D11_BOX spot{0,0,0,1,1,1};
   c->UpdateSubresource(tex.Get(),0,&spot,&other,4,0);finish();
   auto changed=snapshot();if(reference==changed)return 94;
   m.chooseDelta(false);selectKernel(true);finish();if(snapshot()!=changed)return 95;selectKernel(false);
   puts("PASS 2048x2048 complete packed mip chain and live edit vs Path65");
   std::vector<double> samples[3];
   ComPtr<ID3D11Query> dis,x,z;
   D3D11_QUERY_DESC query{D3D11_QUERY_TIMESTAMP_DISJOINT};
   GPU(a->CreateQuery(&query,&dis));query.Query=D3D11_QUERY_TIMESTAMP;
   GPU(a->CreateQuery(&query,&x));GPU(a->CreateQuery(&query,&z));
   for(UINT i=0;i<120;i++){
    UINT mode=UINT(std::array<int,6>{0,1,2,2,1,0}[i%6]);m.chooseDelta(mode==2);
    if(!mode)selectKernel(true);
    c->Begin(dis.Get());c->End(x.Get());
    for(int j=0;j<4;j++)finish();
    c->End(z.Get());c->End(dis.Get());c->Flush();
    auto fetch=[&](auto& obj,auto& out){
     HRESULT hr;while((hr=c->GetData(obj.Get(),&out,sizeof(out),0))==S_FALSE)Sleep(0);
     GPU(hr);
    };
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT f{};UINT64 lo,hi;
    fetch(dis,f);fetch(x,lo);fetch(z,hi);
    if(!mode)selectKernel(false);
    if(i>=24&&!f.Disjoint)samples[mode].push_back((hi-lo)*250./f.Frequency);
   }
   for(auto& v:samples){
    if(v.empty())return 96;
    std::sort(v.begin(),v.end());printf("Atlas synthetic 0=Path65 1=Path66 2=delta mode=%d median %.6f ms p95 %.6f ms\n",int(&v-samples),v[v.size()/2],v[v.size()*95/100]);
   }
   m.chooseDelta(false);m.metal.Reset();m.color.Reset();
   // Non-square, odd and truncated chains, including one dimension clamped to 1.
   for(auto wh:{std::pair{127u,31u},std::pair{1u,257u},std::pair{65u,128u}}){
    auto [w,h]=wh;desc.Width=w;desc.Height=h;
    for(UINT levels:{1u,4u}){
     desc.MipLevels=levels;
     D3D11_SUBRESOURCE_DATA init[4]{};
     for(UINT j=0;j<levels;j++)init[j]={pix.data()+j*1234,std::max(1u,w>>j)*4,0};
     tex.Reset();GPU(a->CreateTexture2D(&desc,init,&tex));
     GPU(a->CreateShaderResourceView(tex.Get(),nullptr,&m.metal));
     if(!m.bindArray(m.metal))return 97;
     m.color=m.metal;m.data={0,0,w,h,0,0,1,32};
     selectKernel(true);finish();
     auto ref=read(m.atlas.texture.Get(),m.footprint(w,h));
     selectKernel(false);finish();
     if(read(m.atlas.texture.Get(),m.footprint(w,h))!=ref)return 98;
     m.metal.Reset();m.color.Reset();
    }
   }
   puts("PASS odd and truncated mip chains vs Path65");
  }
  // Same number of links, same final bytes, isolated immediate context.
  if(frameWidth==3840){
   Timeline timeline;timeline.init(a.Get(),d.Get());
   LARGE_INTEGER freq;QueryPerformanceFrequency(&freq);
   for(int mode=0;mode<2;mode++){
    std::vector<double> cpu,signal,flush;
    if(!mode)selectKernel(true);
    for(int k=0;k<36;k++){
     m.begin();auto t0=PipelineProbe::now();
     for(UINT j=0;j<1500;j++){
      if(!mode){m.data={6,0,0,0,j*64,64,0,256};finish();}
      else m.ranges.add(j*64,64,6);
     }
     if(mode)m.publishLinks(c.Get());
     auto t1=PipelineProbe::now();UINT64 id=mode*36+k+1;
     GPU(c->Signal(timeline.first.Get(),id));auto t2=PipelineProbe::now();
     c->Flush();auto t3=PipelineProbe::now();
     GPU(timeline.second->SetEventOnCompletion(id,nullptr));
     if(k>=6){
      double scale=1000./freq.QuadPart;
      cpu.push_back((t1-t0)*scale);signal.push_back((t2-t1)*scale);flush.push_back((t3-t2)*scale);
     }
    }
    auto med=[](auto& v){std::sort(v.begin(),v.end());return v[v.size()/2];};
    printf("Static links synthetic cached=%d median CPU %.5f Signal %.5f Flush %.5f ms\n",mode,med(cpu),med(signal),med(flush));
    if(!mode)selectKernel(false);
   }
  }
  puts("PASS Path65 byte comparison, link reuse, rejected capture, palette fallback, immutable and mutable atlas");
 }
