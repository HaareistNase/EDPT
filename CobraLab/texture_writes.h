#pragma once
#include <atomic>
#include <unordered_map>
#include <d3d11_4.h>

namespace feed {
// One ledger per renderer, touched only by the owning render thread.
// SRVs in the tile/layer maps pin all resources used in comparisons.
// Foreign-thread traffic only advances the shared epoch, never accesses
// another thread's renderer or inserts records from a write callback.
struct TextureWrites {
 struct Stamp {
  UINT64 epoch=0,serial=0;
  bool operator==(const Stamp&) const = default;
  explicit operator bool() const noexcept {return serial!=0;}
 };
 struct Record {UINT64 serial=0;bool used=false;};
 inline static std::atomic<UINT64> epoch{1};
 std::unordered_map<ID3D11Resource*,Record> records;
 UINT64 serial=0;
 bool active=false;
 static void revoke() noexcept {epoch.fetch_add(1,std::memory_order_acq_rel);}
 void enable(bool tracked) noexcept {
  if(!tracked&&active)revoke();
  active=tracked;
 }
 static bool immutable(const D3D11_TEXTURE2D_DESC& d) noexcept {
  return d.Usage==D3D11_USAGE_IMMUTABLE&&!(d.MiscFlags&(D3D11_RESOURCE_MISC_RESOURCE_CLAMP|D3D11_RESOURCE_MISC_TILED));
 }
 static bool eligible(const D3D11_TEXTURE2D_DESC& d) noexcept {
  // A local, shader-input-only resource excludes render/UAV/depth writes,
  // swap chains, CPU mappings, tiled aliasing, video and shared handles.
  return d.Usage==D3D11_USAGE_DEFAULT&&d.BindFlags==D3D11_BIND_SHADER_RESOURCE&&
         !d.MiscFlags&&!d.CPUAccessFlags&&d.SampleDesc.Count==1;
 }
 void begin() {
  std::erase_if(records,[](const auto& pair){return !pair.second.used;});
  for(auto& [key,record]:records)record.used=false;
 }
 Stamp observe(ID3D11Resource* key,const D3D11_TEXTURE2D_DESC& d) {
  if(immutable(d))return {0,1};
  if(!active||!key||!eligible(d))return {};
  auto& r=records[key];
  if(!r.serial)r.serial=++serial;
  r.used=true;
  return {epoch.load(std::memory_order_acquire),r.serial};
 }
 void write(ID3D11Resource* dst) noexcept {
  if(!dst){revoke();return;}
  auto p=records.find(dst);
  if(p!=records.end())p->second.serial=++serial;
 }
 static void external(ID3D11Resource* dst) noexcept {
  if(dst){
   D3D11_RESOURCE_DIMENSION d{};
   dst->GetType(&d);
   if(d!=D3D11_RESOURCE_DIMENSION_TEXTURE2D)return;
  }
  revoke();
 }
};
}
