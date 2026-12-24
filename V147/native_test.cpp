#include "src/full120.h"
#include <d3dcompiler.h>
#include <cassert>
#pragma comment(lib,"d3dcompiler.lib")
using namespace full120;
int main(){
 ComPtr<ID3D11Device> dev;ComPtr<ID3D11DeviceContext> c;
 assert(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&c)));
 Native144 test;
 const UINT n=Native144::bytes;
 UINT pid=GetCurrentProcessId();
 auto name=std::wstring(L"Local\\EDPT144.Frame.")+std::to_wstring(pid);
 HANDLE mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,256+2*n,name.c_str());
 auto h=(Native144::Header*)MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,256+2*n);
 assert(h);
 h->magic=0x144ed001;h->w=3840;h->h=2160;h->pid=pid;h->running=1;
 h->vs=0x9a80f437cc6c9d3cull;h->ps=0x2a24ab58f7a95816ull;h->light=17;
 auto source=(UINT*)((char*)h+256);
 std::fill(source,source+n/4,960u);
 assert(test.open(dev.Get(),pid));
 D3D11_TEXTURE2D_DESC t{3840,2160,1,1,DXGI_FORMAT_R11G11B10_FLOAT,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};
 ComPtr<ID3D11Texture2D> tex,read;ComPtr<ID3D11RenderTargetView> rt;
 assert(SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&tex)));
 assert(SUCCEEDED(dev->CreateRenderTargetView(tex.Get(),nullptr,&rt)));
 t.Usage=D3D11_USAGE_STAGING;t.BindFlags=0;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 assert(SUCCEEDED(dev->CreateTexture2D(&t,nullptr,&read)));
 c->OMSetRenderTargets(1,rt.GetAddressOf(),nullptr);
 float black[4]={};c->ClearRenderTargetView(rt.Get(),black);
 D3D11_VIEWPORT vp{0,0,3840,2160,0,1};c->RSSetViewports(1,&vp);
 float constants[196]={};
 D3D11_BUFFER_DESC b{};b.ByteWidth=784;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
 D3D11_SUBRESOURCE_DATA data{constants};ComPtr<ID3D11Buffer> cb;
 assert(SUCCEEDED(dev->CreateBuffer(&b,&data,&cb)));c->VSSetConstantBuffers(2,1,cb.GetAddressOf());
 test.before(c.Get(),0,17);
 h->camera[0]=1;
 test.before(c.Get(),h->vs,h->ps);
 assert(!test.submitted&&h->mismatch==1);
 h->camera[0]=0;test.seen=false;
 test.before(c.Get(),h->vs,h->ps);
 assert(test.submitted);
 const char* code="float4 vs(uint id:SV_VertexID):SV_Position{return float4(id==2?3:-1,id==1?3:-1,0,1);}float4 ps(float4 p:SV_Position):SV_Target{if(p.x>16)discard;return float4(0,1,0,1);}";
 ComPtr<ID3DBlob> v,f;
 assert(SUCCEEDED(D3DCompile(code,strlen(code),nullptr,nullptr,nullptr,"vs","vs_5_0",0,0,&v,nullptr)));
 assert(SUCCEEDED(D3DCompile(code,strlen(code),nullptr,nullptr,nullptr,"ps","ps_5_0",0,0,&f,nullptr)));
 ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;
 assert(SUCCEEDED(dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs)));
 assert(SUCCEEDED(dev->CreatePixelShader(f->GetBufferPointer(),f->GetBufferSize(),nullptr,&ps)));
 c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);
 c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 c->Draw(3,0);
 test.before(c.Get(),h->vs,h->ps);
 c->CopyResource(read.Get(),tex.Get());
 D3D11_MAPPED_SUBRESOURCE m{};assert(SUCCEEDED(c->Map(read.Get(),0,D3D11_MAP_READ,0,&m)));
 auto px=(UINT*)m.pData;
 printf("D3D11: HUD=%u DXR=%u calls=%u\n",px[0],px[20],test.draws);
 if(px[0]!=(960u<<11)||px[20]!=960||test.draws!=2)return 1;
 c->Unmap(read.Get(),0);
 test.close();UnmapViewOfFile(h);CloseHandle(mapping);
}

