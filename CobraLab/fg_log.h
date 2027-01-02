#pragma once
#include <cstdio>
namespace feed {
// QPC timestamps are submission times. DXGI can still discard a submitted flip.
struct FGSample {
 long long start=0,mid=0,real=0;
 unsigned long long gpuBegin=0,gpuEnd=0,hz=0;
 double budget=0,wait=0,midMs=0,realMs=0;
 UINT midId=0,realId=0,displayId=0,refresh=0;
 long long syncQpc=0;
 HRESULT stats=E_NOTIMPL;
 int generated=0,original=0,skip=-1;
};
struct FGLog {
 FGSample row[160]{},sample{};
 IDXGISwapChain* chain=nullptr;
 unsigned count=0;
 static long long now(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
 static long long freq(){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return f.QuadPart;}
 static double elapsed(long long start){return (now()-start)*1000./freq();}
 void arm(IDXGISwapChain* sc){chain=sc;count=0;}
 void begin(IDXGISwapChain* sc){
  sample={};if(sc==chain)sample.start=now();
 }
 void finish(IDXGISwapChain* sc){
  if(chain!=sc||!sample.start)return;
  if(sample.original)sc->GetLastPresentCount(&sample.realId);
  DXGI_FRAME_STATISTICS fs{};
  sample.stats=sc->GetFrameStatistics(&fs);
  if(sample.stats==S_OK){
   sample.displayId=fs.PresentCount;sample.refresh=fs.PresentRefreshCount;
   sample.syncQpc=fs.SyncQPCTime.QuadPart;
  }
  row[count++]=sample;sample.start=0;
  if(count!=160)return;
  chain=nullptr;
  wchar_t file[1024]{};
  DWORD n=GetModuleFileNameW(nullptr,file,1024);if(!n||n>985)return;
  auto p=wcsrchr(file,L'\\');if(!p)return;
  wcscpy_s(p+1,1024-(p+1-file),L"EDPT-fg063.tsv");
  FILE* f=nullptr;if(_wfopen_s(&f,file,L"ab"))return;
  fprintf(f,"qpc\tqpc_hz\tmid_qpc\treal_qpc\tmid_ok\treal_ok\tblocked\tcpu_wait_ms\tmid_ms\treal_ms\tfg_start\tfg_end\tgpu_hz\tmid_id\treal_id\tstats_hr\tdisplay_id\trefresh\tsync_qpc\tbudget_ms\n");
  auto hz=freq();
  for(auto& a:row)fprintf(f,"%lld\t%lld\t%lld\t%lld\t%d\t%d\t%d\t%.6f\t%.6f\t%.6f\t%llu\t%llu\t%llu\t%u\t%u\t%08x\t%u\t%u\t%lld\t%.6f\n",
    a.start,hz,a.mid,a.real,a.generated,a.original,a.skip,a.wait,a.midMs,a.realMs,a.gpuBegin,a.gpuEnd,a.hz,a.midId,a.realId,unsigned(a.stats),a.displayId,a.refresh,a.syncQpc,a.budget);
  fclose(f);
 }
};
inline thread_local FGLog fgLog{};
}
