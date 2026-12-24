 // Capture the exact VS ranges used by the light volume draw before buffer reuse.
 struct Volume166 {
  ComPtr<ID3D11Buffer> cb,instances;
  UINT stride,count,offset;
 };
 Volume166 volumes[128]{};
 UINT volumeCount=0,volumeBytes=0;
 void capture166(ID3D11DeviceContext* dc,UINT64 ps,UINT count,UINT first){
  if(!tracking||!snapshots||queued||measured||!count||volumeCount>=128)return;
  UINT stride=0;
  switch(ps){
   case 0x81812ef97fb4a361ull:case 0x70e6fca6cf692d2aull:stride=32;break;
   case 0xc6e6e419da9f6fadull:case 0x3d8442d2fc1dcaddull:stride=48;break;
   case 0x50364c9d994141d5ull:stride=112;break;
   default:return;
  }
  if(count>16384||volumeBytes+232+stride*count>2097148)return;
  ComPtr<ID3D11Buffer> cb,vb;UINT offset=0,len=0;
  ComPtr<ID3D11DeviceContext1> ext;
  if(SUCCEEDED(dc->QueryInterface(IID_PPV_ARGS(&ext))))ext->VSGetConstantBuffers1(2,1,&cb,&offset,&len);
  else dc->VSGetConstantBuffers(2,1,&cb);
  if(!cb)return;
  D3D11_BUFFER_DESC b{};cb->GetDesc(&b);
  if(offset*16ull+224>b.ByteWidth||b.ByteWidth>65536)return;
  UINT64 start=UINT64(first)*stride;
  if(stride==32){
   UINT step=0,base=0;dc->IAGetVertexBuffers(1,1,&vb,&step,&base);
   if(step!=32)return;start+=base;
  }else{
   ComPtr<ID3D11ShaderResourceView> view;dc->VSGetShaderResources(0,1,&view);
   if(!view)return;
   D3D11_SHADER_RESOURCE_VIEW_DESC d{};view->GetDesc(&d);
   if(d.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER&&d.ViewDimension!=D3D11_SRV_DIMENSION_BUFFEREX)return;
   start+=UINT64(d.Buffer.FirstElement)*stride;
   ComPtr<ID3D11Resource> res;view->GetResource(&res);if(FAILED(res.As(&vb)))return;
  }
  if(!vb)return;
  D3D11_BUFFER_DESC v{};vb->GetDesc(&v);if(start+stride*count>v.ByteWidth)return;
  auto& r=volumes[volumeCount];
  ComPtr<ID3D11Device> dev;dc->GetDevice(&dev);
  auto stage=[&](ComPtr<ID3D11Buffer>& buf,UINT size){
   D3D11_BUFFER_DESC old{};if(buf)buf->GetDesc(&old);
   if(old.ByteWidth==size)return true;
   buf.Reset();D3D11_BUFFER_DESC t{};t.ByteWidth=size;t.Usage=D3D11_USAGE_STAGING;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
   return SUCCEEDED(dev->CreateBuffer(&t,nullptr,&buf));
  };
  if(!stage(r.cb,b.ByteWidth)||!stage(r.instances,count*stride))return;
  dc->CopyResource(r.cb.Get(),cb.Get());
  D3D11_BOX box{UINT(start),0,0,UINT(start+stride*count),1,1};
  dc->CopySubresourceRegion(r.instances.Get(),0,0,0,0,vb.Get(),0,&box);
  r.stride=stride;r.count=count;r.offset=offset*16;
  volumeCount++;volumeBytes+=232+count*stride;
 }
 void publish166(ID3D11DeviceContext* dc,unsigned char* dst){
  UINT size=0;
  for(UINT j=0;j<volumeCount;j++){
   auto& r=volumes[j];D3D11_MAPPED_SUBRESOURCE m{};
   auto out=dst+4+size;
   if(FAILED(dc->Map(r.cb.Get(),0,D3D11_MAP_READ,0,&m)))continue;
   memcpy(out+8,(BYTE*)m.pData+r.offset,224);dc->Unmap(r.cb.Get(),0);
   if(FAILED(dc->Map(r.instances.Get(),0,D3D11_MAP_READ,0,&m)))continue;
   memcpy(out+232,m.pData,r.stride*r.count);dc->Unmap(r.instances.Get(),0);
   memcpy(out,&r.stride,4);memcpy(out+4,&r.count,4);size+=232+r.stride*r.count;
  }
  memcpy(dst,&size,4);
 }
