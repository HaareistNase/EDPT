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

namespace edpt_census {
using Microsoft::WRL::ComPtr;
struct Row {
    UINT count, instances, start, firstInstance;
    INT base;
    UINT topology, stride0, stride1, offset0, offset1, indexFormat, indexOffset;
    UINT vb0Bytes, vb1Bytes, ibBytes;
    uint64_t vsHash;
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
inline void draw(ID3D11DeviceContext* ctx, UINT count, UINT instances,
                 UINT start, INT base, UINT firstInstance) noexcept {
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
                for (const auto& r:rows) out << r.count << ',' << r.instances << ',' << r.start << ',' << r.base << ',' << r.firstInstance << ',' << r.topology << ',' << r.stride0 << ',' << r.stride1 << ',' << r.offset0 << ',' << r.offset1 << ',' << r.indexFormat << ',' << r.indexOffset << ',' << r.vb0Bytes << ',' << r.vb1Bytes << ',' << r.ibBytes << ',' << std::hex << r.vsHash << std::dec << '\n';
                out.close();
                OutputDebugStringW(out ? L"EDPT census saved\n" : L"EDPT census write failed\n");
            }
            rows.clear();
        }
        if (GetForegroundWindow()!=desc.OutputWindow) return;
        const bool down=(GetAsyncKeyState(VK_F10)&0x8000)!=0;
        if (down && !keyDown) {
            rows.clear(); rows.reserve(limit); dropped=0; beginFrame=frame;
            captureWindow=desc.OutputWindow;
            active.store(true,std::memory_order_release);
        }
        keyDown=down;
    } catch (...) { active.store(false,std::memory_order_release); }
}
} // namespace edpt_census
