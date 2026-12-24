#pragma once
#include "edpt_geometry.h"
namespace edpt_v31 {
using Microsoft::WRL::ComPtr;
struct Part { std::string name; ComPtr<ID3D11Buffer> staging; UINT size=0; };
struct Draw { std::string meta; std::vector<Part> parts; };
inline std::mutex lock;
inline std::atomic<bool> armed{false};
inline std::atomic<bool> down{false};
inline std::atomic<bool> requested{false};
inline HWND window=nullptr;
inline unsigned long long frame=0, used=0, skipped=0, matched=0;
inline constexpr unsigned long long budget=4096ull*1024*1024;
inline ComPtr<ID3D11DeviceContext> context;
inline std::vector<Draw> draws;
inline bool copy(ID3D11DeviceContext* ctx,Draw& draw,ID3D11Buffer* src,const char* name,UINT begin,UINT size){
    if(!src || !size || used+size>budget)return false;
    D3D11_BUFFER_DESC sd{};src->GetDesc(&sd);if(begin>sd.ByteWidth || size>sd.ByteWidth-begin)return false;
    D3D11_BUFFER_DESC d{};d.ByteWidth=size;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Device> dev;ctx->GetDevice(dev.GetAddressOf());Part p{};p.name=name;p.size=size;
    if(FAILED(dev->CreateBuffer(&d,nullptr,p.staging.GetAddressOf())))return false;
    D3D11_BOX box{begin,0,0,begin+size,1,1};if(begin==0 && size==sd.ByteWidth)ctx->CopyResource(p.staging.Get(),src);else ctx->CopySubresourceRegion(p.staging.Get(),0,0,0,0,src,0,&box);
    draw.parts.push_back(std::move(p));used+=size;return true;
}
__declspec(noinline) inline void draw(ID3D11DeviceContext* ctx,UINT count,UINT instances,UINT start,INT base,UINT first) noexcept {
    if(!armed.load())return;
    try {std::lock_guard<std::mutex> guard(lock);if(!armed.load())return;
    ComPtr<ID3D11VertexShader> vs;ctx->VSGetShader(vs.GetAddressOf(),nullptr,nullptr);uint64_t hash=0;UINT n=sizeof(hash);
    if(!vs || FAILED(vs->GetPrivateData(kEdpeShaderHashGuid,&n,&hash)) || hash!=edpt_geometry::target)return;
    ++matched;
    if((context && context.Get()!=ctx)||draws.size()>=1024||!count||count%3||!instances||base<0){++skipped;return;}
    ID3D11Buffer* raw[2]{};UINT stride[2]{},off[2]{};ctx->IAGetVertexBuffers(0,2,raw,stride,off);
    ComPtr<ID3D11Buffer> v0,v1,ib,cb,model;v0.Attach(raw[0]);v1.Attach(raw[1]);DXGI_FORMAT fmt{};UINT io=0;ctx->IAGetIndexBuffer(ib.GetAddressOf(),&fmt,&io);
    D3D11_PRIMITIVE_TOPOLOGY topo{};ctx->IAGetPrimitiveTopology(&topo);
    if(!v0||!v1||!ib||stride[0]!=8||stride[1]!=40||fmt!=DXGI_FORMAT_R16_UINT||topo!=D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST){++skipped;return;}
    UINT cf=0,cc=0;ComPtr<ID3D11DeviceContext1> c1;
    if(SUCCEEDED(ctx->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf()))))c1->VSGetConstantBuffers1(1,1,cb.GetAddressOf(),&cf,&cc);
    else {ctx->VSGetConstantBuffers(1,1,cb.GetAddressOf());cc=4096;}
    ComPtr<ID3D11ShaderResourceView> view;ctx->VSGetShaderResources(33,1,view.GetAddressOf());if(!view||!cb||cc<275){++skipped;return;}
    D3D11_SHADER_RESOURCE_VIEW_DESC vd{};view->GetDesc(&vd);if(vd.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER){++skipped;return;}
    ComPtr<ID3D11Resource> res;view->GetResource(res.GetAddressOf());if(!res||FAILED(res.As(&model))){++skipped;return;}
    D3D11_BUFFER_DESC a{},b{},c{},e{},m{};v0->GetDesc(&a);v1->GetDesc(&b);ib->GetDesc(&c);cb->GetDesc(&e);model->GetDesc(&m);
    unsigned long long p0=off[0]+8ull*first,p1=off[1]+40ull*base,pi=io+2ull*start,s0=8ull*instances,si=2ull*count,pc=16ull*cf,pm=336ull*vd.Buffer.FirstElement,sm=336ull*vd.Buffer.NumElements;
    if(m.StructureByteStride!=336||p0+s0>a.ByteWidth||p1>=b.ByteWidth||pi+si>c.ByteWidth||pc+4400>e.ByteWidth||pm+sm>m.ByteWidth||!sm){++skipped;return;}
    UINT s1=UINT((b.ByteWidth-p1)<2621440ull?(b.ByteWidth-p1):2621440ull);s1-=s1%40;
    if(!s1||used+s0+s1+si+e.ByteWidth+sm>budget){++skipped;return;}
    Draw d;auto before=used;
    if(!copy(ctx,d,v0.Get(),"vb0",UINT(p0),UINT(s0))||!copy(ctx,d,v1.Get(),"vb1",UINT(p1),s1)||!copy(ctx,d,ib.Get(),"ib",UINT(pi),UINT(si))||!copy(ctx,d,cb.Get(),"cb1",0,e.ByteWidth)||!copy(ctx,d,model.Get(),"srv33",UINT(pm),UINT(sm))){used=before;++skipped;return;}
    std::ostringstream out;out<<"count="<<count<<"\ninstances="<<instances<<"\nbase="<<base<<"\nstart="<<start<<"\nfirstInstance="<<first<<"\ncbFirst="<<cf<<"\nmodelCount="<<vd.Buffer.NumElements<<'\n';d.meta=out.str();draws.push_back(std::move(d));context=ctx;OutputDebugStringA("EDPT V3.1 draw queued\n");
    }catch(...){++skipped;}
}
__declspec(noinline) inline void present_active(IDXGISwapChain* chain,unsigned long long f,UINT flags) noexcept {
    if(!chain||(flags&DXGI_PRESENT_TEST))return;
    try {DXGI_SWAP_CHAIN_DESC d{};if(FAILED(chain->GetDesc(&d))){requested.store(false);return;}std::lock_guard<std::mutex> guard(lock);
    if(armed.load()&&window!=d.OutputWindow)return;
    if(armed.exchange(false)){
        OutputDebugStringA("EDPT V3.1 saving scene\n");
        wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);
        if(n&&n<32768){auto root=std::filesystem::path(exe).parent_path()/L"edpt-captures"/(L"scene_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(frame));std::filesystem::create_directories(root);
        std::ofstream summary(root/L"scene.txt");summary<<"begin="<<frame<<"\nend="<<f<<"\nmatched="<<matched<<"\nskipped="<<skipped<<"\nqueued="<<draws.size()<<"\nbytes="<<used<<'\n';
        unsigned complete=0;for(size_t i=0;i<draws.size();++i){auto dir=root/std::to_string(i);std::filesystem::create_directories(dir);std::ofstream meta(dir/L"draw.txt");meta<<draws[i].meta;bool all=true;
        for(auto& p:draws[i].parts){D3D11_MAPPED_SUBRESOURCE map{};bool ok=false;if(SUCCEEDED(context->Map(p.staging.Get(),0,D3D11_MAP_READ,0,&map))){try{std::ofstream out(dir/(p.name+".bin"),std::ios::binary);out.write(static_cast<const char*>(map.pData),p.size);out.close();ok=bool(out);}catch(...){}context->Unmap(p.staging.Get(),0);}meta<<p.name<<"_saved="<<ok<<'\n';all=all&&ok;}meta<<"complete="<<all<<'\n';if(all)++complete;}
        summary<<"complete="<<complete<<'\n';}
        draws.clear();context.Reset();used=skipped=matched=0;
        OutputDebugStringA("EDPT V3.1 scene finished\n");
    }
    if(requested.exchange(false) && GetForegroundWindow()==d.OutputWindow){frame=f;window=d.OutputWindow;armed.store(true);OutputDebugStringA("EDPT V3.1 armed\n");}
    }catch(...){armed.store(false);requested.store(false);draws.clear();context.Reset();used=skipped=matched=0;}
}
inline void present(IDXGISwapChain* chain,unsigned long long f,UINT flags) noexcept {
    if(!chain || (flags & DXGI_PRESENT_TEST)) return;
    const bool pressed=(GetAsyncKeyState(VK_F11)&0x8000)!=0;
    const bool previous=down.exchange(pressed);
    const bool edge=pressed && !previous;
    if(edge && (GetAsyncKeyState(VK_CONTROL)&0x8000) && !armed.load()) requested.store(true);
    if(armed.load() || requested.load()) present_active(chain,f,flags);
}
}
