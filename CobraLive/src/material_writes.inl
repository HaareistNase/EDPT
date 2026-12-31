#pragma once
// Included once after the main census observers. Never install on shared
// tables: a different immediate context or a deferred context is not covered.
namespace {
namespace material_writes {
using Context=ID3D11DeviceContext;
using Hook=edpe::VTableHook;
static std::atomic<void**> installed{nullptr};

template<size_t slot,class Signature> struct Write;
template<size_t slot,class C,class D,class... Args>
struct Write<slot,void(STDMETHODCALLTYPE C::*)(D,Args...)> {
    using Fn=void(STDMETHODCALLTYPE*)(C*,D,Args...);
    inline static std::atomic<Fn> forward{nullptr};
    static void STDMETHODCALLTYPE call(C* context,D dst,Args... args) {
        const auto next=forward.load(std::memory_order_acquire);
        {
            if constexpr(slot==136) {
                // CopyTiles can write to the buffer instead of the tiled texture.
                feed::Events::beforeWrite(context,nullptr);
            } else if constexpr(std::is_convertible_v<D,ID3D11Resource*>) {
                feed::Events::beforeWrite(context,dst);
            } else {
                Microsoft::WRL::ComPtr<ID3D11Resource> res;
                if(dst) dst->GetResource(&res);
                feed::Events::beforeWrite(context,res.Get());
            }
        }
        next(context,dst,args...);
    }
    static void arm(Hook& hook) {
        forward.store(reinterpret_cast<Fn>(hook.liveStubForSlot(slot)),std::memory_order_release);
    }
};
struct Entry { size_t slot; void* callback; void (*arm)(Hook&); };
#define MATERIAL_WRITE(index,api,method) { index, reinterpret_cast<void*>(&Write<index,decltype(&api::method)>::call), &Write<index,decltype(&api::method)>::arm }
static const Entry methods[]={
    {kMap,reinterpret_cast<void*>(&observedMap),nullptr},
    {kUnmap,reinterpret_cast<void*>(&observedUnmap),nullptr},
    {kUpdateSubresource,reinterpret_cast<void*>(&observedUpdateSubresource),nullptr},
    {kExecuteCommandList,reinterpret_cast<void*>(&observedExecuteCommandList),nullptr},
    MATERIAL_WRITE(46,Context,CopySubresourceRegion),
    MATERIAL_WRITE(47,Context,CopyResource),
    MATERIAL_WRITE(49,Context,CopyStructureCount),
    MATERIAL_WRITE(54,Context,GenerateMips),
    MATERIAL_WRITE(55,Context,SetResourceMinLOD),
    MATERIAL_WRITE(57,Context,ResolveSubresource),
    MATERIAL_WRITE(115,ID3D11DeviceContext1,CopySubresourceRegion1),
    MATERIAL_WRITE(116,ID3D11DeviceContext1,UpdateSubresource1),
    MATERIAL_WRITE(117,ID3D11DeviceContext1,DiscardResource),
    MATERIAL_WRITE(118,ID3D11DeviceContext1,DiscardView),
    MATERIAL_WRITE(132,ID3D11DeviceContext1,ClearView),
    MATERIAL_WRITE(133,ID3D11DeviceContext1,DiscardView1),
    MATERIAL_WRITE(136,ID3D11DeviceContext2,CopyTiles),
    MATERIAL_WRITE(137,ID3D11DeviceContext2,UpdateTiles)
};
#undef MATERIAL_WRITE
template<class Interface> bool same(Context* c) {
    Microsoft::WRL::ComPtr<Interface> p;
    return SUCCEEDED(c->QueryInterface(IID_PPV_ARGS(&p)))&&p.Get()==c;
}
static bool complete(void** table) noexcept {
    for(const auto& item:methods) if(table[item.slot]!=item.callback)return false;
    return true;
}
static void install(Context* c,Hook& hook) {
    feed::TextureWrites::revoke();
    installed.store(nullptr,std::memory_order_release);
    if(hook.mode()!=edpe::HookMode::LiveCopy || !same<ID3D11DeviceContext>(c) ||
       !same<ID3D11DeviceContext1>(c)||!same<ID3D11DeviceContext2>(c)||
       !same<ID3D11DeviceContext3>(c)||!same<ID3D11DeviceContext4>(c))return;
    void** table=hook.activeTable();
    if(!table||table!=*reinterpret_cast<void***>(c))return;
    for(const auto& item:methods){
        if(!hook.isValidStubSlot(item.slot)||!hook.liveStubForSlot(item.slot))return;
        if(table[item.slot]!=item.callback && table[item.slot]!=hook.liveStubForSlot(item.slot))return;
    }
    for(const auto& item:methods){
        // Existing census observers own their own forwarding slots and may
        // be armed later. The complete() gate stays closed until then.
        if(!item.arm||table[item.slot]==item.callback)continue;
        if(item.arm)item.arm(hook);
        if(!hook.hook(c,item.slot,item.callback,nullptr,edpe::HookMode::LiveCopy))return;
    }
    installed.store(table,std::memory_order_release);
}
}
}
bool feed::batchWritesTracked(ID3D11DeviceContext* c) noexcept {
    if(!c||s_primary_hook_ctx.load(std::memory_order_acquire)!=c)return false;
    void** table=material_writes::installed.load(std::memory_order_acquire);
    if(!table)return false;
    if(*reinterpret_cast<void***>(c)==table&&material_writes::complete(table))return true;
    feed::TextureWrites::revoke();
    return false;
}
