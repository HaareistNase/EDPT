#pragma once
#include <cstdio>
namespace feed {
// Separate immediate-context timestamps: DX12 queue times exclude this pass.
struct AOTimes {
 struct Row { long long qpc=0; UINT mode=0,foot=0; double ms=-1; };
 struct Slot {
  ComPtr<ID3D11Query> clock,a,b;
  Row* row=nullptr;
  void end(ID3D11DeviceContext* c){c->End(b.Get());c->End(clock.Get());}
  void read(ID3D11DeviceContext* c){
   if(!row)return;
   D3D11_QUERY_DATA_TIMESTAMP_DISJOINT freq{};
   UINT64 x=0,y=0;
   const UINT wait=D3D11_ASYNC_GETDATA_DONOTFLUSH;
   HRESULT hr=c->GetData(clock.Get(),&freq,sizeof(freq),wait);
   if(hr==S_FALSE)return;
   if(hr==S_OK&&!freq.Disjoint&&freq.Frequency){
    HRESULT h1=c->GetData(a.Get(),&x,sizeof(x),wait),h2=c->GetData(b.Get(),&y,sizeof(y),wait);
    if(h1==S_FALSE||h2==S_FALSE)return;
    if(h1==S_OK&&h2==S_OK&&y>=x)row->ms=1000.*(y-x)/freq.Frequency;
   }
   row=nullptr;
  }
 } slots[12];
 static constexpr UINT capacity=160;
 Row rows[capacity];
 UINT used=0;
 bool recording=false,sampled=false;
 void start(ID3D11DeviceContext* c){
  if(recording)return;
  ComPtr<ID3D11Device> d;c->GetDevice(&d);
  D3D11_QUERY_DESC clock{D3D11_QUERY_TIMESTAMP_DISJOINT,0},stamp{D3D11_QUERY_TIMESTAMP,0};
  for(auto& s:slots){
   if(!s.clock&&FAILED(d->CreateQuery(&clock,&s.clock)))return;
   if(!s.a&&FAILED(d->CreateQuery(&stamp,&s.a)))return;
   if(!s.b&&FAILED(d->CreateQuery(&stamp,&s.b)))return;
  }
  used=0;recording=true;sampled=true; // Skip the Present that armed the capture.
 }
 Row& append(UINT mode,bool foot,double ms){
  LARGE_INTEGER t;QueryPerformanceCounter(&t);
  auto& r=rows[used++];r={t.QuadPart,mode,UINT(foot),ms};sampled=true;return r;
 }
 Slot* begin(ID3D11DeviceContext* c,UINT mode,bool foot){
  if(!recording||sampled||used>=capacity)return nullptr;
  auto& r=append(mode,foot,-1);
  for(auto& s:slots)if(!s.row){
   s.row=&r;c->Begin(s.clock.Get());c->End(s.a.Get());return &s;
  }
  return nullptr;
 }
 void poll(ID3D11DeviceContext* c,UINT mode,bool foot){
  if(!recording)return;
  if(!sampled&&used<capacity)append(mode,foot,0);
  sampled=false;
  bool pending=false;
  for(auto& s:slots){s.read(c);pending|=s.row!=nullptr;}
  if(used<capacity||pending)return;
  recording=false;
  wchar_t file[1024]{};
  DWORD len=GetModuleFileNameW(nullptr,file,1024);if(!len||len>=1024)return;
  auto p=wcsrchr(file,L'\\');if(!p||p-file>990)return;
  wcscpy_s(p+1,1024-(p+1-file),L"EDPT-ao060.tsv");
  FILE* f=nullptr;if(_wfopen_s(&f,file,L"ab"))return;
  fprintf(f,"qpc\tmode\ton_foot\tao_ms\n");
  for(auto& r:rows)fprintf(f,"%lld\t%u\t%u\t%.6f\n",r.qpc,r.mode,r.foot,r.ms);
  fclose(f);
 }
};
}
