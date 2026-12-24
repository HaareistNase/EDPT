 // Only retain measurements from the previous completed native HUD pass.
 ComPtr<ID3D11Texture2D> hud166[2],hudTarget166;
 bool hudReady166=false;
 void startHud166(ID3D11DeviceContext* dc,ID3D11Texture2D* tex,D3D11_TEXTURE2D_DESC t){
  hudReady166=false;hudTarget166.Reset();
  if(t.Width!=3840||t.Height!=2160||t.Format!=DXGI_FORMAT_R11G11B10_FLOAT)return;
  ComPtr<ID3D11Device> dev;dc->GetDevice(&dev);
  t.Usage=D3D11_USAGE_STAGING;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;t.MiscFlags=t.BindFlags=0;
  for(auto& stage:hud166)if(!stage&&FAILED(dev->CreateTexture2D(&t,nullptr,&stage)))return;
  hudTarget166=tex;dc->CopyResource(hud166[0].Get(),tex);
 }
 void endHud166(ID3D11DeviceContext* dc){
  if(!hudTarget166)return;
  dc->CopyResource(hud166[1].Get(),hudTarget166.Get());
  hudTarget166.Reset();hudReady166=true;
 }
 void publishHud166(ID3D11DeviceContext* dc,UINT* data){
  *data=0;if(!hudReady166)return;hudReady166=false;
  for(UINT i=0;i<2;i++){
   D3D11_MAPPED_SUBRESOURCE m{};
   if(FAILED(dc->Map(hud166[i].Get(),0,D3D11_MAP_READ,0,&m)))return;
   for(UINT y=0;y<270;y++){
    auto row=(UINT*)((BYTE*)m.pData+(8*y+4)*m.RowPitch);
    for(UINT x=0;x<480;x++)data[1+i*129600+y*480+x]=row[8*x+4];
   }
   dc->Unmap(hud166[i].Get(),0);
  }
  *data=1;
 }
