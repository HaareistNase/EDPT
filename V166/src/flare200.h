// Private stencil. Never overwrite the game's depth or stencil to mask sprites.
ComPtr<ID3D11DepthStencilView> stencil200;
ComPtr<ID3D11DepthStencilState> mark200,test200;
bool prepared200=false;
unsigned candidates200=0,masked200=0,early200=0,skipped200=0;
bool prepare200(){
 if(prepared200)return true;
 if(!stencil200){
  D3D11_TEXTURE2D_DESC t{};
  t.Width=3840;t.Height=2160;t.ArraySize=t.MipLevels=t.SampleDesc.Count=1;
  t.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;
  ComPtr<ID3D11Texture2D> tex;
  if(FAILED(dev->CreateTexture2D(&t,nullptr,&tex)))return false;
  D3D11_DEPTH_STENCIL_DESC d{};depth->GetDesc(&d);
  d.StencilEnable=TRUE;d.FrontFace.StencilPassOp=d.BackFace.StencilPassOp=D3D11_STENCIL_OP_REPLACE;
  if(FAILED(dev->CreateDepthStencilState(&d,mark200.ReleaseAndGetAddressOf())))return false;
  d.StencilWriteMask=0;d.FrontFace.StencilPassOp=d.BackFace.StencilPassOp=D3D11_STENCIL_OP_KEEP;
  d.FrontFace.StencilFunc=d.BackFace.StencilFunc=D3D11_COMPARISON_EQUAL;
  if(FAILED(dev->CreateDepthStencilState(&d,test200.ReleaseAndGetAddressOf()))||
     FAILED(dev->CreateDepthStencilView(tex.Get(),nullptr,&stencil200)))return false;
 }
 auto c=deferred.Get();c->ClearState();
 c->ClearDepthStencilView(stencil200.Get(),D3D11_CLEAR_STENCIL,0,0);
 c->OMSetRenderTargets(0,nullptr,stencil200.Get());c->OMSetDepthStencilState(mark200.Get(),1);
 D3D11_VIEWPORT vp{0,0,3840,2160,0,1};c->RSSetState(raster.Get());c->RSSetViewports(1,&vp);
 c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(mask197.Get(),nullptr,0);
 auto in=srv.Get();c->PSSetShaderResources(0,1,&in);c->Draw(3,0);
 ComPtr<ID3D11CommandList> cmds;
 if(FAILED(c->FinishCommandList(FALSE,&cmds)))return false;
 ctx->ExecuteCommandList(cmds.Get(),TRUE);prepared200=true;return true;
}
void report200(){
 if(candidates200 && (!reported200 || ++period200>=120)){
  char buf[192];sprintf_s(buf,"V200 flare candidates=%u beforeComposite=%u masked=%u incompatible=%u",candidates200,early200,masked200,skipped200);
  log(buf);reported200=true;period200=candidates200=early200=masked200=skipped200=0;
 }
 prepared200=false;
}
bool reported200=false;
unsigned period200=0;
