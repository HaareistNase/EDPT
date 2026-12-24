 {
  auto f=fopen("volumes.bin","rb");assert(f);
  std::vector<unsigned char> expected(2097152),actual(2097152);
  size_t end=fread(expected.data(),1,expected.size(),f);fclose(f);
  UINT offset=0;
  while(offset<end){
   UINT stride=0,count=0;
   auto src=&expected[offset];memcpy(&stride,src,4);memcpy(&count,src+4,4);
   assert(offset+232+stride*count<=end);
   D3D11_BUFFER_DESC b{};b.ByteWidth=224;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
   D3D11_SUBRESOURCE_DATA init{src+8};
   ComPtr<ID3D11Buffer> cb,vb;
   assert(SUCCEEDED(d->CreateBuffer(&b,&init,&cb)));
   c->VSSetConstantBuffers(2,1,cb.GetAddressOf());
   b.ByteWidth=count*stride;init.pSysMem=src+232;
   if(stride==32)b.BindFlags=D3D11_BIND_VERTEX_BUFFER;
   else {b.BindFlags=D3D11_BIND_SHADER_RESOURCE;b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;b.StructureByteStride=stride;}
   assert(SUCCEEDED(d->CreateBuffer(&b,&init,&vb)));
   UINT zero=0;
   if(stride==32)c->IASetVertexBuffers(1,1,vb.GetAddressOf(),&stride,&zero);
   else{
    ComPtr<ID3D11ShaderResourceView> srv;
    assert(SUCCEEDED(d->CreateShaderResourceView(vb.Get(),nullptr,&srv)));
    c->VSSetShaderResources(0,1,srv.GetAddressOf());
   }
   s.surface.capture166(c.Get(),stride==32?0x81812ef97fb4a361ull:stride==48?0xc6e6e419da9f6fadull:0x50364c9d994141d5ull,count,0);
   offset+=232+stride*count;
  }
  s.surface.publish166(c.Get(),actual.data());
  assert(end&&s.surface.volumeBytes==end&&!memcmp(actual.data()+4,expected.data(),end));
  printf("D3D11 volume roundtrip %u batches PASS\n",s.surface.volumeCount);
  D3D11_TEXTURE2D_DESC t=desc;t.Format=DXGI_FORMAT_R11G11B10_FLOAT;
  ComPtr<ID3D11Texture2D> scene;ComPtr<ID3D11RenderTargetView> hud;
  assert(SUCCEEDED(d->CreateTexture2D(&t,nullptr,&scene)));
  assert(SUCCEEDED(d->CreateRenderTargetView(scene.Get(),nullptr,&hud)));
  c->ClearRenderTargetView(hud.Get(),black);s.surface.startHud166(c.Get(),scene.Get(),t);
  float glow[]={.8f,.2f,0,1};c->ClearRenderTargetView(hud.Get(),glow);
  s.surface.endHud166(c.Get());std::vector<UINT> sample(259201);
  s.surface.publishHud166(c.Get(),sample.data());assert(sample[0]&&sample[1]==0&&sample.back()!=0);
  std::vector<UINT> pattern(3840*2160);
  for(unsigned j=0;j<pattern.size();++j)
   pattern[j]=(j%1984)|(((j/17)%1984)<<11)|(((j/31)%992)<<22);
  c->UpdateSubresource(scene.Get(),0,nullptr,pattern.data(),3840*4,0);
  s.surface.startHud166(c.Get(),scene.Get(),t);
  c->ClearRenderTargetView(hud.Get(),black);s.surface.endHud166(c.Get());
  s.surface.publishHud166(c.Get(),sample.data());assert(sample[0]);
  for(unsigned y=0;y<270;y++)for(unsigned x=0;x<480;x++){
   assert(sample[1+y*480+x]==pattern[(8*y+4)*3840+8*x+4]);
   assert(sample[1+129600+y*480+x]==0);
  }
  puts("D3D11 HUD 259200 exact samples PASS");
 }
