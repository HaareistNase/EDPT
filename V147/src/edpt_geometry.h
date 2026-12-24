#pragma once
#include "shader_probe.h"
#include <d3d11_1.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <dxgi.h>
#include <vector>
#include <mutex>
#include <atomic>
namespace edpt_geometry {
using Microsoft::WRL::ComPtr;
struct Buffer { const char* name; ComPtr<ID3D11Buffer> staging; D3D11_BUFFER_DESC desc{}; };
inline std::mutex mutex;
inline std::atomic<bool> armed{false};
inline bool down=false;
inline HWND window=nullptr;
inline unsigned long long frame=0;
inline ComPtr<ID3D11DeviceContext> context;
inline std::vector<Buffer> buffers;
inline std::vector<unsigned char> shader;
inline std::string metadata;
inline constexpr uint64_t target=0x375ae7c20c37ced4ull;
inline bool snapshot(ID3D11DeviceContext* ctx, ID3D11Buffer* src,const char* name) {
    if (!src) return false;
    Buffer b{}; b.name=name; src->GetDesc(&b.desc);
    uint64_t total=b.desc.ByteWidth;
    for(auto& x:buffers) total+=x.desc.ByteWidth;
    if (!b.desc.ByteWidth || total>256ull*1024*1024) return false;
    D3D11_BUFFER_DESC d{}; d.ByteWidth=b.desc.ByteWidth; d.Usage=D3D11_USAGE_STAGING; d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Device> dev; ctx->GetDevice(dev.GetAddressOf());
    if (FAILED(dev->CreateBuffer(&d,nullptr,b.staging.GetAddressOf()))) return false;
    ctx->CopyResource(b.staging.Get(),src); buffers.push_back(std::move(b)); return true;
}
inline void draw(ID3D11DeviceContext* ctx,UINT count,UINT instances,UINT start,INT base,UINT first) noexcept {
    if(!armed.load(std::memory_order_acquire)) return;
    try {
        std::lock_guard<std::mutex> lock(mutex);
        if(!armed.load() || context) return;
        ComPtr<ID3D11VertexShader> vs; ctx->VSGetShader(vs.GetAddressOf(),nullptr,nullptr);
        uint64_t hash=0; UINT n=sizeof(hash);
        if(!vs || FAILED(vs->GetPrivateData(kEdpeShaderHashGuid,&n,&hash)) || hash!=target) return;
        ID3D11Buffer* raw[2]{}; UINT stride[2]{},off[2]{};
        ctx->IAGetVertexBuffers(0,2,raw,stride,off);
        ComPtr<ID3D11Buffer> vb0,vb1,ib,cb; vb0.Attach(raw[0]); vb1.Attach(raw[1]);
        DXGI_FORMAT fmt{}; UINT io=0; ctx->IAGetIndexBuffer(ib.GetAddressOf(),&fmt,&io);
        D3D11_PRIMITIVE_TOPOLOGY topo{}; ctx->IAGetPrimitiveTopology(&topo);
        if(stride[0]!=8 || stride[1]!=40 || fmt!=DXGI_FORMAT_R16_UINT || topo!=D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST || !count || !instances) return;
        UINT cbFirst=0,cbCount=0; ComPtr<ID3D11DeviceContext1> c1;
        if(SUCCEEDED(ctx->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf())))) c1->VSGetConstantBuffers1(1,1,cb.GetAddressOf(),&cbFirst,&cbCount);
        else { ctx->VSGetConstantBuffers(1,1,cb.GetAddressOf()); if(cb){D3D11_BUFFER_DESC d{};cb->GetDesc(&d);cbCount=d.ByteWidth/16;} }
        buffers.clear(); shader.clear();
        std::ostringstream m;
        m << "vsHash=375ae7c20c37ced4\ncount="<<count<<"\ninstances="<<instances<<"\nstart="<<start<<"\nbase="<<base<<"\nfirstInstance="<<first<<"\nstride0="<<stride[0]<<"\nstride1="<<stride[1]<<"\noffset0="<<off[0]<<"\noffset1="<<off[1]<<"\nindexOffset="<<io<<"\nindexFormat="<<unsigned(fmt)<<"\ntopology="<<unsigned(topo)<<"\ncb1First="<<cbFirst<<"\ncb1Count="<<cbCount<<'\n';
        auto save=[&](ID3D11Buffer* b,const char* name){bool ok=snapshot(ctx,b,name);m<<name<<"_copied="<<ok<<'\n';};
        save(vb0.Get(),"vb0");save(vb1.Get(),"vb1");save(ib.Get(),"ib");save(cb.Get(),"cb1");
        for(UINT slot: {33u,38u}) {
            ComPtr<ID3D11ShaderResourceView> view;ctx->VSGetShaderResources(slot,1,view.GetAddressOf());
            const char* name=slot==33?"srv33":"srv38";
            if(!view){m<<name<<"_copied=0\n";continue;}
            D3D11_SHADER_RESOURCE_VIEW_DESC vd{};view->GetDesc(&vd);
            m<<name<<"_dimension="<<unsigned(vd.ViewDimension)<<'\n'<<name<<"_format="<<unsigned(vd.Format)<<'\n';
            if(vd.ViewDimension==D3D11_SRV_DIMENSION_BUFFER) m<<name<<"_first="<<vd.Buffer.FirstElement<<'\n'<<name<<"_count="<<vd.Buffer.NumElements<<'\n';
            if(vd.ViewDimension==D3D11_SRV_DIMENSION_BUFFEREX) m<<name<<"_first="<<vd.BufferEx.FirstElement<<'\n'<<name<<"_count="<<vd.BufferEx.NumElements<<'\n';
            ComPtr<ID3D11Resource> res;view->GetResource(res.GetAddressOf());ComPtr<ID3D11Buffer> b;if(res)res.As(&b);save(b.Get(),name);
        }
        n=0;if(SUCCEEDED(vs->GetPrivateData(kEdpeVertexBytecodeGuid,&n,nullptr)) && n && n<=65536){shader.resize(n);if(FAILED(vs->GetPrivateData(kEdpeVertexBytecodeGuid,&n,shader.data())))shader.clear();else shader.resize(n);}
        metadata=m.str();context=ctx;
    } catch(...) {armed.store(false);}
}
inline void present(IDXGISwapChain* chain,unsigned long long f,UINT flags) noexcept {
    if(!chain || (flags&DXGI_PRESENT_TEST))return;
    try {
        DXGI_SWAP_CHAIN_DESC d{};if(FAILED(chain->GetDesc(&d)))return;
        std::lock_guard<std::mutex> lock(mutex);
        if(armed.load() && window!=d.OutputWindow)return;
        if(armed.exchange(false)) {
            wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);
            if(n && n<32768){
                auto dir=std::filesystem::path(exe).parent_path()/L"edpt-captures"/(L"geometry_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(frame));
                std::filesystem::create_directories(dir);std::ofstream m(dir/L"geometry.txt");
                m<<"begin_present="<<frame<<"\nend_present="<<f<<"\nmatched="<<bool(context)<<'\n'<<metadata;
                if(context){
                    for(auto& b:buffers){
                        D3D11_MAPPED_SUBRESOURCE map{};HRESULT hr=context->Map(b.staging.Get(),0,D3D11_MAP_READ,0,&map);
                        bool ok=false;if(SUCCEEDED(hr)){try{std::ofstream out(dir/(std::string(b.name)+".bin"),std::ios::binary);out.write(static_cast<const char*>(map.pData),b.desc.ByteWidth);out.close();ok=bool(out);}catch(...){}context->Unmap(b.staging.Get(),0);}
                        m<<b.name<<"_saved="<<ok<<'\n'<<b.name<<"_bytes="<<b.desc.ByteWidth<<'\n'<<b.name<<"_structureStride="<<b.desc.StructureByteStride<<'\n';
                    }
                    std::ofstream out(dir/L"vs.dxbc",std::ios::binary);if(!shader.empty())out.write(reinterpret_cast<const char*>(shader.data()),shader.size());out.close();m<<"shader_saved="<<(!shader.empty()&&bool(out))<<'\n';
                }
            }
            context.Reset();buffers.clear();shader.clear();metadata.clear();
        }
        if(GetForegroundWindow()!=d.OutputWindow)return;
        bool pressed=(GetAsyncKeyState(VK_F11)&0x8000)!=0;
        if(pressed&&!down&&!(GetAsyncKeyState(VK_CONTROL)&0x8000)){frame=f;window=d.OutputWindow;armed.store(true,std::memory_order_release);}
        down=pressed;
    }catch(...){armed.store(false);context.Reset();buffers.clear();}
}
}
