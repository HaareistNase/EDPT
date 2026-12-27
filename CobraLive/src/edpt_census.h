#pragma once
#include "shader_probe.h"
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <filesystem>
#include <fstream>
#include <unordered_map>

namespace edpt_census {
using Microsoft::WRL::ComPtr;
struct Row {
    UINT count, instances, start, firstInstance;
    INT base;
    UINT topology, stride0, stride1, offset0, offset1, indexFormat, indexOffset;
    UINT vb0Bytes, vb1Bytes, ibBytes;
    uint64_t vsHash,psHash;
    char kind;
    UINT vb0,vb1,ib,t33,t33Stride,t33Count,t33First;
    UINT vb0Usage,vb1Usage,ibUsage,t33Usage;
};
inline std::atomic<bool> active{false};
inline std::mutex guard;
inline std::vector<Row> rows;
inline unsigned long long beginFrame = 0, dropped = 0;
inline bool keyDown = false;
inline constexpr size_t limit = 100000;
inline UINT bytes(ID3D11Buffer* b) {
    D3D11_BUFFER_DESC d{};
    if (b) b->GetDesc(&d);
    return d.ByteWidth;
}
// IDs are local to one capture. Hold strong references only during that frame.
inline std::unordered_map<ID3D11Resource*,UINT> ids;
inline std::vector<ComPtr<ID3D11Resource>> retained;
inline UINT identify(ID3D11Resource* obj){
    if(!obj)return 0;
    auto entry=ids.emplace(obj,UINT(ids.size()+1));
    if(entry.second)retained.emplace_back(obj);
    return entry.first->second;
}
inline UINT usage(ID3D11Buffer* b){
    if(!b)return UINT_MAX;
    D3D11_BUFFER_DESC d{};b->GetDesc(&d);return UINT(d.Usage);
}
inline void detail(std::ostream& out){
    out<<"kind,count,instances,start,base,firstInstance,topology,stride0,stride1,vsHash,psHash,vb0,vb1,ib,t33,t33Stride,t33Count,t33First,vb0Usage,vb1Usage,ibUsage,t33Usage\n";
    for(auto& r:rows)out<<r.kind<<','<<r.count<<','<<r.instances<<','<<r.start<<','<<r.base<<','<<r.firstInstance<<','
      <<r.topology<<','<<r.stride0<<','<<r.stride1<<','<<std::hex<<r.vsHash<<','<<r.psHash<<std::dec<<','
      <<r.vb0<<','<<r.vb1<<','<<r.ib<<','<<r.t33<<','<<r.t33Stride<<','<<r.t33Count<<','<<r.t33First<<','
      <<r.vb0Usage<<','<<r.vb1Usage<<','<<r.ibUsage<<','<<r.t33Usage<<'\n';
}
inline void draw(ID3D11DeviceContext* ctx, UINT count, UINT instances,
                 UINT start, INT base, UINT firstInstance,char kind='X') noexcept {
    if (!active.load(std::memory_order_acquire)) return;
    try {
        std::lock_guard<std::mutex> lock(guard);
        if (!active.load(std::memory_order_relaxed)) return;
        if (rows.size() >= limit) { ++dropped; return; }
        Row r{};
        r.count=count; r.instances=instances; r.start=start; r.base=base; r.firstInstance=firstInstance;
        D3D11_PRIMITIVE_TOPOLOGY topology{};
        ctx->IAGetPrimitiveTopology(&topology); r.topology=static_cast<UINT>(topology);
        ID3D11Buffer* raw[2]{}; UINT strides[2]{}, offsets[2]{};
        ctx->IAGetVertexBuffers(0,2,raw,strides,offsets);
        ComPtr<ID3D11Buffer> vb0,vb1,ib;
        vb0.Attach(raw[0]); vb1.Attach(raw[1]);
        r.stride0=strides[0]; r.stride1=strides[1]; r.offset0=offsets[0]; r.offset1=offsets[1];
        DXGI_FORMAT fmt{};
        ctx->IAGetIndexBuffer(ib.GetAddressOf(),&fmt,&r.indexOffset);
        r.indexFormat=static_cast<UINT>(fmt);
        r.vb0Bytes=bytes(vb0.Get()); r.vb1Bytes=bytes(vb1.Get()); r.ibBytes=bytes(ib.Get());
        ComPtr<ID3D11VertexShader> vs;
        ctx->VSGetShader(vs.GetAddressOf(),nullptr,nullptr);
        if (vs) { UINT n=sizeof(r.vsHash); if (FAILED(vs->GetPrivateData(kEdpeShaderHashGuid,&n,&r.vsHash))) r.vsHash=0; }
        r.kind=kind;
        r.vb0=identify(vb0.Get());r.vb1=identify(vb1.Get());r.ib=identify(ib.Get());
        r.vb0Usage=usage(vb0.Get());r.vb1Usage=usage(vb1.Get());r.ibUsage=usage(ib.Get());
        ComPtr<ID3D11PixelShader> ps;ctx->PSGetShader(&ps,nullptr,nullptr);
        if(ps){UINT n=8;if(FAILED(ps->GetPrivateData(kEdpeShaderHashGuid,&n,&r.psHash))||n!=8)r.psHash=0;}
        ComPtr<ID3D11ShaderResourceView> slot;ctx->VSGetShaderResources(33,1,&slot);
        r.t33Usage=UINT_MAX;
        if(slot){
            D3D11_SHADER_RESOURCE_VIEW_DESC d{};slot->GetDesc(&d);
            ComPtr<ID3D11Resource> res;slot->GetResource(&res);r.t33=identify(res.Get());
            ComPtr<ID3D11Buffer> buf;
            if(d.ViewDimension==D3D11_SRV_DIMENSION_BUFFER&&SUCCEEDED(res.As(&buf))){
                D3D11_BUFFER_DESC b{};buf->GetDesc(&b);
                r.t33Stride=b.StructureByteStride;r.t33Count=d.Buffer.NumElements;
                r.t33First=d.Buffer.FirstElement;r.t33Usage=UINT(b.Usage);
            }
        }
        rows.push_back(r);
    } catch (...) { active.store(false,std::memory_order_release); }
}
inline void present(IDXGISwapChain* chain, unsigned long long frame, UINT flags) noexcept {
    if (!chain || (flags & DXGI_PRESENT_TEST)) return;
    try {
        DXGI_SWAP_CHAIN_DESC desc{};
        if (FAILED(chain->GetDesc(&desc))) return;
        std::lock_guard<std::mutex> lock(guard);
        static HWND captureWindow=nullptr;
        if (active.load(std::memory_order_relaxed) && captureWindow != desc.OutputWindow) return;
        if (active.exchange(false,std::memory_order_acq_rel)) {
            wchar_t exe[32768]{};
            const DWORD n=GetModuleFileNameW(nullptr,exe,32768);
            if (n && n<32768) {
                auto dir=std::filesystem::path(exe).parent_path()/L"edpt-captures";
                std::filesystem::create_directories(dir);
                auto path=dir/(L"census_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(beginFrame)+L".csv");
                std::ofstream out(path);
                out << "# begin_present=" << beginFrame << ",end_present=" << frame << ",dropped=" << dropped << '\n';
                out << "count,instances,start,base,firstInstance,topology,stride0,stride1,offset0,offset1,indexFormat,indexOffset,vb0Bytes,vb1Bytes,ibBytes,vsHash\n";
                for (const auto& r:rows) if(r.kind=='X') out << r.count << ',' << r.instances << ',' << r.start << ',' << r.base << ',' << r.firstInstance << ',' << r.topology << ',' << r.stride0 << ',' << r.stride1 << ',' << r.offset0 << ',' << r.offset1 << ',' << r.indexFormat << ',' << r.indexOffset << ',' << r.vb0Bytes << ',' << r.vb1Bytes << ',' << r.ibBytes << ',' << std::hex << r.vsHash << std::dec << '\n';
                out.close();
                std::ofstream extra(dir/(L"drawdetail_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(beginFrame)+L".csv"));
                detail(extra);
                OutputDebugStringW(out ? L"EDPT census saved\n" : L"EDPT census write failed\n");
            }
            rows.clear();ids.clear();retained.clear();
        }
        if (GetForegroundWindow()!=desc.OutputWindow) return;
        const bool down=(GetAsyncKeyState(VK_F10)&0x8000)!=0;
        if (down && !keyDown) {
            rows.clear();ids.clear();retained.clear(); rows.reserve(limit); dropped=0; beginFrame=frame;
            captureWindow=desc.OutputWindow;
            active.store(true,std::memory_order_release);
        }
        keyDown=down;
    } catch (...) { active.store(false,std::memory_order_release); }
}
} // namespace edpt_census
