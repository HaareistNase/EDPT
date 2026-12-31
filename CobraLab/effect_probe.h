#pragma once
#include "gpu_phase.h"
#include <cstdio>
namespace feed {
// One minute, opt-in. Observe one complete draw stream per stable switch state.
// Reads shader identifiers only. No texture copies, waits or rendering changes.
struct EffectProbe {
 struct Row { Digest vs,ps; UINT count,instances,state; };
 static constexpr UINT capacity=32768,mask=256u|(1u<<28);
 std::unique_ptr<Row[]> rows;
 UINT used=0,flags=0;
 bool recording=false,pending=false,overflow=false;
 ULONGLONG until=0,due=0;
 bool burst=false;
 void armBurst(ULONGLONG now,UINT bits) noexcept {
  arm(now,bits);burst=true;until=now+12000;due=now;
 }
 void arm(ULONGLONG now,UINT bits) noexcept {
  burst=false;until=now+60000;due=now+350;flags=bits&mask;pending=true;
 }
 void tick(ULONGLONG now,UINT bits) noexcept {
  if(!until)return;
  if(now>=until){burst=false;until=0;pending=false;rows.reset();return;}
  bits&=mask;
  if(burst){flags=bits;pending=true;}
  else if(bits!=flags){flags=bits;pending=true;due=now+350;return;}
  if(pending&&now>=due){
   if(!rows)rows.reset(new(std::nothrow) Row[capacity]);
   if(burst)due=now+200;
   recording=bool(rows);used=0;overflow=false;pending=false;
  }
 }
 void observe(ID3D11DeviceContext* c,UINT n,UINT instances,UINT state) noexcept {
  if(burst && state<2)return;
  if(used==capacity){overflow=true;return;}
  auto& r=rows[used++];r={{},{},n,instances,state};
  ComPtr<ID3D11PixelShader> ps;ComPtr<ID3D11VertexShader> vs;
  c->PSGetShader(&ps,nullptr,nullptr);c->VSGetShader(&vs,nullptr,nullptr);
  UINT bytes=16;
  if(ps)ps->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,r.ps.data());
  bytes=16;
  if(vs)vs->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,r.vs.data());
 }
 void finish(bool verified) noexcept {
  if(!recording)return;
  recording=false;
  wchar_t file[1024]{};
  DWORD len=GetModuleFileNameW(nullptr,file,1024);
  if(!len||len>=990)return;
  auto path=wcsrchr(file,L'\\');if(!path)return;
  wcscpy_s(path+1,1024-(path+1-file),burst?L"EDPT-weapons.tsv":L"EDPT-effects.tsv");
  FILE* f=nullptr;if(_wfopen_s(&f,file,L"ab"))return;
  fprintf(f,"frame\t%llu\tlights=%u\tnight=%u\tverified=%u\tdraws=%u\toverflow=%u\n",
   GetTickCount64(),(flags>>8)&1,(flags>>28)&1,UINT(verified),used,UINT(overflow));
  auto hex=[](const Digest& hash,char* out){
   const char* digits="0123456789abcdef";
   for(auto b:hash){*out++=digits[b>>4];*out++=digits[b&15];}*out=0;
  };
  for(UINT i=0;i<used;i++){
   auto& r=rows[i];char v[33],p[33];hex(r.vs,v);hex(r.ps,p);
   fprintf(f,"%u\t%u\t%u\t%s\t%s\n",r.state,r.count,r.instances,v,p);
  }
  fclose(f);
 }
};
}
