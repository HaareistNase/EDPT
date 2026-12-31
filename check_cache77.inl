 {
  auto shader=[&](const char* text,const char* profile){
   ComPtr<ID3DBlob> code;
   GPU(D3DCompile(text,strlen(text),nullptr,nullptr,nullptr,"main",profile,0,0,&code,nullptr));return code;
  };
  auto vp=shader("float4 main(uint v:SV_VertexID):SV_Position{return float4(0,0,0,1);}","vs_5_0");
  auto pp=shader("float4 main():SV_Target{return float4(0,0,0,1);}","ps_5_0");
  ComPtr<ID3D11VertexShader> vs;
  ComPtr<ID3D11PixelShader> ps;
  GPU(a->CreateVertexShader(vp->GetBufferPointer(),vp->GetBufferSize(),nullptr,&vs));
  GPU(a->CreatePixelShader(pp->GetBufferPointer(),pp->GetBufferSize(),nullptr,&ps));
  GPU(vs->SetPrivateData(kEdpeDxbcDigestGuid,16,layouts[0].vs.data()));
  GPU(ps->SetPrivateData(kEdpeDxbcDigestGuid,16,layouts[0].ps.data()));
  c->PSSetShader(ps.Get(),nullptr,0);
  c->PSSetConstantBuffers(2,1,other.GetAddressOf());
  D3D11_TEXTURE2D_DESC desc{2,2,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
  UINT src[4]={0xff010203,0xff884421,0x51325521,0x00345678};
  D3D11_SUBRESOURCE_DATA sub{src,8,0};
  ComPtr<ID3D11Texture2D> metal,color,extra;
  GPU(a->CreateTexture2D(&desc,&sub,&metal));
  GPU(a->CreateTexture2D(&desc,&sub,&color));
  GPU(a->CreateTexture2D(&desc,&sub,&extra));
  ComPtr<ID3D11ShaderResourceView> mv,cv;
  GPU(a->CreateShaderResourceView(metal.Get(),nullptr,&mv));
  GPU(a->CreateShaderResourceView(color.Get(),nullptr,&cv));
  ID3D11ShaderResourceView* pair[]={mv.Get(),cv.Get(),cv.Get()};
  c->PSSetShaderResources(0,3,pair);
  D3D11_TEXTURE2D_DESC st{10,1,1,1,DXGI_FORMAT_R16G16B16A16_UINT,{1,0},D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ};
  ComPtr<ID3D11Texture2D> staging;GPU(a->CreateTexture2D(&st,nullptr,&staging));
  auto frame=[&](UINT expected,UINT offset=0){
   router.state=Router::geometry;mat.writes.enable(batchWritesTracked(c.Get()));mat.begin();
   mat.cursor=mat.layerCursor=offset;
   if(mat.capture(c.Get(),run->isolated.Get(),0,1,vs.Get())!=1)throw std::runtime_error("capture");
   mat.finish(c.Get(),run->stream.idSource.Get());
   if(mat.captureLayers(c.Get(),21,1,1)!=9)throw std::runtime_error("captureLayers");
   if(!mat.defer())mat.finish(c.Get(),run->stream.idSource.Get());
   mat.publishLinks(c.Get(),run->stream.idSource.Get());
   if(mat.savedTexels!=expected){
    printf("cache expected %u observed %llu\n",expected,mat.savedTexels);
    throw std::runtime_error("cache decision");
   }
   router.state=Router::overlay;
   std::array<UINT64,15> image{};
   auto read=[&](auto& tex,UINT start,UINT num){
    D3D11_BOX bb{offset,0,0,offset+num,1,1};
    c->CopySubresourceRegion(staging.Get(),0,0,0,0,tex.Get(),0,&bb);
    D3D11_MAPPED_SUBRESOURCE mapped{};GPU(c->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped));
    memcpy(&image[start],mapped.pData,num*8);
    c->Unmap(staging.Get(),0);
   };
   read(mat.atlas.texture,0,5);read(mat.layerAtlas.texture,5,10);
   return image;
  };
  auto ref=frame(0);
  if(!ref[0]||!ref[5]||!ref[10]||ref!=frame(15))return 20;
  // Source views survive across the gap. Mutate the underlying texture directly.
  src[0]=0xff605012;
  c->UpdateSubresource(color.Get(),0,nullptr,src,8,0);
  auto changed=frame(5);
  if(changed[0]==ref[0]||changed[10]==ref[10]||changed[5]!=ref[5]||frame(15)!=changed)return 21;
  c->CopyResource(color.Get(),extra.Get());
  if(frame(5)!=ref)return 22;
  c->UpdateSubresource1(metal.Get(),0,nullptr,src,8,0,0);
  auto metallic=frame(5);
  if(metallic[0]==ref[0]||metallic[5]==ref[5]||metallic[10]!=ref[10])return 23;
  c->CopySubresourceRegion1(metal.Get(),0,0,0,0,extra.Get(),0,nullptr,0);
  if(frame(5)!=ref||frame(0,1)!=ref||frame(15,1)!=ref||frame(0)!=ref)return 24;
  c->CopySubresourceRegion(metal.Get(),0,0,0,0,extra.Get(),0,nullptr);
  if(frame(5)!=ref)return 25;
  std::thread([&]{c->UpdateSubresource(color.Get(),0,nullptr,src,8,0);}).join();
  if(frame(0)!=changed)return 26;
  ComPtr<ID3D11DeviceContext> deferred;GPU(a->CreateDeferredContext(0,&deferred));
  deferred->CopyResource(color.Get(),extra.Get());
  ComPtr<ID3D11CommandList> recorded;GPU(deferred->FinishCommandList(FALSE,&recorded));
  c->ExecuteCommandList(recorded.Get(),TRUE);
  if(frame(0)!=ref||frame(15)!=ref)return 27;
  mat.begin(); // Simulate an interrupted capture with no publish.
  if(frame(0)!=ref||frame(15)!=ref)return 28;
  h.hook(c.Get(),47,h.liveStubForSlot(47),nullptr,mode);
  if(batchWritesTracked(c.Get()))return 29;
  c->UpdateSubresource(extra.Get(),0,nullptr,src,8,0);
  c->CopyResource(color.Get(),extra.Get());
  for(auto& e:material_writes::methods)if(e.slot==47&&!h.hook(c.Get(),e.slot,e.callback,nullptr,mode))return 30;
  if(!batchWritesTracked(c.Get())||frame(0)!=changed||frame(15)!=changed)return 31;
  if(mat.arrayViews.size()!=2)return 32;
  mat.begin();if(mat.arrayViews.size()!=2)return 33;
  mat.begin();if(!mat.arrayViews.empty())return 34;
  if(frame(0)!=changed||frame(15)!=changed)return 35;
  puts("PASS array wrapper retention and recovery");
  puts("PASS DEFAULT ordinary + layer cache, Update / Copy / Region / v1, changed source, moved tiles, worker thread, deferred commands, interrupted frame and tracking gap");
 }
