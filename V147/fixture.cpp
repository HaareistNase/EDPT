#include "src/full120.h"
#include <cassert>
using namespace full120;
int main(){
 ComPtr<ID3D11Device> dev;ComPtr<ID3D11DeviceContext> c;
 assert(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&c)));
 cap.ctx=c;cap.dir="fixture";std::filesystem::create_directories(cap.dir);
 cap.out.open(cap.dir/"draws.csv");cap.out<<"seq,api,count,instances,start,base,first,topology,vs,ps,vb0,vb1,stride0,stride1,off0,off1,ib,ifmt,io,rt0,rt1,rt2,rt3,depth,blend,ds,layout,vpW,vpH,vs33,first33,vs38,first38,cb1,cbOffset,group\n";
 D3D11_TEXTURE2D_DESC t{768,432,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};
 ID3D11RenderTargetView* views[4]{};
 float colors[4][4]={{.5,.5,.5,1},{.45,.22,.11,1},{.04,.04,.04,1},{0,0,0,0}};
 for(int i=0;i<4;i++){ComPtr<ID3D11Texture2D> tex;assert(SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&tex)));assert(SUCCEEDED(dev->CreateRenderTargetView(tex.Get(),nullptr,&views[i])));c->ClearRenderTargetView(views[i],colors[i]);}
 t.BindFlags=D3D11_BIND_DEPTH_STENCIL;t.Format=DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
 ComPtr<ID3D11Texture2D> z;ComPtr<ID3D11DepthStencilView> d;
 assert(SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&z)));assert(SUCCEEDED(dev->CreateDepthStencilView(z.Get(),nullptr,&d)));
 c->ClearDepthStencilView(d.Get(),D3D11_CLEAR_DEPTH,0.f,0);c->OMSetRenderTargets(4,views,d.Get());
 D3D11_VIEWPORT vp{0,0,768,432,0,1};c->RSSetViewports(1,&vp);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 UINT verts[60]={1},stride=40,offset=0;
 USHORT ix[]={0,1,2,3,4,5};
 D3D11_BUFFER_DESC bd{sizeof verts,D3D11_USAGE_IMMUTABLE,D3D11_BIND_VERTEX_BUFFER};
 D3D11_SUBRESOURCE_DATA data{verts};ComPtr<ID3D11Buffer> vb,ib;
 assert(SUCCEEDED(dev->CreateBuffer(&bd,&data,&vb)));c->IASetVertexBuffers(1,1,vb.GetAddressOf(),&stride,&offset);
 bd.ByteWidth=sizeof ix;bd.BindFlags=D3D11_BIND_INDEX_BUFFER;data.pSysMem=ix;
 assert(SUCCEEDED(dev->CreateBuffer(&bd,&data,&ib)));c->IASetIndexBuffer(ib.Get(),DXGI_FORMAT_R16_UINT,0);
 target=c.Get();for(UINT i=0;i<4;i++)draw(c.Get(),i,6,1,0,0,0);
 t.BindFlags=D3D11_BIND_RENDER_TARGET;t.Format=DXGI_FORMAT_R11G11B10_FLOAT;
 ComPtr<ID3D11Texture2D> lightTex;ComPtr<ID3D11RenderTargetView> lightView;
 assert(SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&lightTex)));
 assert(SUCCEEDED(dev->CreateRenderTargetView(lightTex.Get(),nullptr,&lightView)));
 ID3D11RenderTargetView* lights[]={lightView.Get(),nullptr};
 c->ClearRenderTargetView(lights[0],colors[3]);
 cap.volume(0xc6e6e419da9f6fadull,lights,vb.Get(),40,0,6,0);
 c->ClearRenderTargetView(lights[0],colors[1]);
 cap.endLight();
 cap.observeHud(lights[0],true,false);
 float change[4]={1,.5f,.5f,1};c->ClearRenderTargetView(lights[0],change);
 assert(hologram140(0x8F0406C30FE7F2DCull,0xF98A4172A82672DDull));
 assert(hologram140(0x8F0406C30FE7F2DCull,0xE6E29EE4A860F7BEull));
 assert(!hologram140(0x8F0406C30FE7F2DCull,0));
 cap.observeHud(lights[0],true,true);
 float green[4]={1,1,.5f,1};c->ClearRenderTargetView(lights[0],green);
 cap.observeHud(lights[0],true,false);
 float blue[4]={1,1,1,1};c->ClearRenderTargetView(lights[0],blue);
 boundary(c.Get());target=nullptr;
 // Alternating far planet / cockpit depths in the actual 64-bit DSV layout.
 static float dataZ[432][768][2]{};
 for(auto& row:dataZ)for(int x=0;x<768;x++)row[x][0]=(x%2)?0.025f:1e-8f;
 D3D11_TEXTURE2D_DESC desc{};
 cap.g[4].stage->GetDesc(&desc);
 D3D11_SUBRESOURCE_DATA init{dataZ,sizeof(dataZ[0]),0};
 cap.g[4].stage.Reset();
 assert(SUCCEEDED(dev->CreateTexture2D(&desc,&init,&cap.g[4].stage)));
 cap.finish();
 for(auto v:views)v->Release();
 assert(cap.copies==1&&cap.seq==4);
}
