#pragma once
#include <cstdio>
namespace feed {
// Markers are issued on the immediate context. Never wait for profiling data.
struct PipelineProbe {
 enum Mark {start,geometry,seal,inputs,grid,panels,stream,signal,resume,hdr,end,N};
 enum Cpu {capture,setup,draw,bake,flush,retire,submit,wait,signalCpu,joinCpu,C};
 static constexpr UINT capacity=600,ring=16;
 static long long now(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
 struct Row {
  long long at=0,elapsed=0,cpu[C]{};
  UINT64 gpu[N]{},hz=0,texels=0;
  UINT mask=0,vertices=0,lights=0,bits=0,draws=0,bakes=0,layers=0;
  UINT64 cached=0;UINT staticRuns=0,reused=0,emitted=0;
  UINT terrain=0,instanced=0,unmapped=0,constant=0,layered=0,ordinary=0,merged=0,deferred=0,asyncRecord=0,recordUs=0,behind=0;
  UINT ground=0,reason=0,dirtyRows=0,witness=0,drawId=0,kind=0,vsTag=0,psTag=0;
  UINT reuseAS=0,path=0,block=0,warm=0;int different=-1;
  bool native=false,valid=false;
 };
 struct Slot {
  ComPtr<ID3D11Query> dis,q[N];
  Row* pending=nullptr;
 };
 Slot pool[ring];
 Row rows[capacity]{};
 Row* active=nullptr;
 ID3D11DeviceContext* ctx=nullptr;
 UINT count=0,target=0,tail=0;
 bool native=false;
 void mark(Mark m){
  if(!active||active->mask&(1u<<m))return;
  active->mask|=1u<<m;ctx->End(pool[count%ring].q[m].Get());
 }
 static constexpr UINT blockSize=50,settle=5;
 static UINT pathAt(UINT i){
  UINT b=(i/blockSize)%4;
  return b==0||b==3?77:78;
 }
 void open(){
  auto& slot=pool[count%ring];
  if(slot.pending)return;
  active=&rows[count];*active=Row{};active->native=native;
  if(!native){
   active->path=pathAt(count);active->block=count/blockSize+1;active->warm=count%blockSize<settle;
  }
  active->at=now();ctx->Begin(slot.dis.Get());mark(start);
 }
 void close(bool valid){
  if(!active)return;
  mark(end);auto& s=pool[count%ring];ctx->End(s.dis.Get());
  active->elapsed=now()-active->at;active->valid=valid;
  s.pending=active;active=nullptr;++count;
 }
 bool arm(ID3D11DeviceContext* c,bool base,UINT frames=capacity){
  if(target||!frames||frames>capacity||!c)return false;
  ComPtr<ID3D11Device> d;c->GetDevice(&d);
  for(auto& s:pool){
   D3D11_QUERY_DESC a{D3D11_QUERY_TIMESTAMP_DISJOINT};
   if(!s.dis&&FAILED(d->CreateQuery(&a,&s.dis)))return false;
   a.Query=D3D11_QUERY_TIMESTAMP;
   for(auto& q:s.q)if(!q&&FAILED(d->CreateQuery(&a,&q)))return false;
  }
  ctx=c;count=tail=0;native=base;target=frames;open();return true;
 }
 bool poll(){
  bool busy=false;
  for(auto& s:pool)if(auto p=s.pending){
   D3D11_QUERY_DATA_TIMESTAMP_DISJOINT a{};
   auto read=[&](ID3D11Query* q,auto& out){return ctx->GetData(q,&out,sizeof(out),D3D11_ASYNC_GETDATA_DONOTFLUSH);};
   auto h=read(s.dis.Get(),a);
   if(h==S_FALSE){busy=true;continue;}
   if(h==S_OK&&!a.Disjoint&&a.Frequency){
    for(UINT i=0;i<N&&h==S_OK;i++)if(p->mask&(1u<<i))h=read(s.q[i].Get(),p->gpu[i]);
    if(h==S_FALSE){busy=true;continue;}
    if(h==S_OK)p->hz=a.Frequency;
   }
   s.pending=nullptr;
  }
  return busy;
 }
 void save(){
  wchar_t file[1024]{};auto n=GetModuleFileNameW(nullptr,file,1024);
  if(!n||n>=1024)return;
  auto p=wcsrchr(file,L'\\');if(!p||p-file>980)return;
  wcscpy_s(p+1,1024-(p+1-file),L"EDPT-pipeline78.tsv");
  FILE* f=nullptr;if(_wfopen_s(&f,file,L"ab"))return;
  LARGE_INTEGER freq;QueryPerformanceFrequency(&freq);double k=1000./freq.QuadPart;
  fprintf(f,"qpc\tnative\tvalid\tflags\tvertices\tlights\tdraws\tbakes\tlayers\ttexels\tframe_ms\tcapture_cpu\tsetup_cpu\tdraw_cpu\tbake_cpu\tflush_cpu\tretire_cpu\tsubmit_cpu\twait_cpu\tsignal_cpu\tjoin_cpu\tterrain\tinstanced\tunmapped\tconstant\tlayered\tordinary\tmerged\tdeferred\tasync_record\trecord_us\tbehind\tcached_texels\tstatic_runs\treused_links\tlink_dispatches\tspan_gpu\tpre_gpu\tgeometry_gpu\tinputs_gpu\tlighting_gpu\tgrid_gpu\tpanels_gpu\tstream_gpu\tbridge_gpu\thdr_gpu\tpost_gpu\tpath\tblock\twarmup\thdr_diff_pixels\tas_reused\twidth\theight\tground\tas_state\tdirty_rows\ttriangle1\tdraw1\tkind\tvs_tag\tps_tag\n");
  for(UINT j=0;j<count;j++){
   auto& r=rows[j];
   fprintf(f,"%lld\t%d\t%d\t%u\t%u\t%u\t%u\t%u\t%u\t%llu\t%.6f",r.at,r.native,r.valid,r.bits,r.vertices,r.lights,r.draws,r.bakes,r.layers,r.texels,r.elapsed*k);
   for(auto x:r.cpu)fprintf(f,"\t%.6f",x*k);
   fprintf(f,"\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u",r.terrain,r.instanced,r.unmapped,r.constant,r.layered,r.ordinary,r.merged,r.deferred,r.asyncRecord,r.recordUs,r.behind);
   fprintf(f,"\t%llu\t%u\t%u\t%u",r.cached,r.staticRuns,r.reused,r.emitted);
   auto span=[&](UINT i,UINT b){
    if(r.hz&&(r.mask&(1u<<i))&&(r.mask&(1u<<b))&&r.gpu[b]>=r.gpu[i])
     fprintf(f,"\t%.6f",(r.gpu[b]-r.gpu[i])*1000./r.hz);
    else fprintf(f,"\tNA");
   };
   span(start,end);for(UINT i=1;i<N;i++)span(i-1,i);
   fprintf(f,"\t%u\t%u\t%u\t%d\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",r.path,r.block,r.warm,r.different,r.reuseAS,frameWidth,frameHeight,r.ground,r.reason,r.dirtyRows,r.witness,r.drawId,r.kind,r.vsTag,r.psTag);
  }
  fclose(f);
 }
 void finish(){
  save();target=0;for(auto& s:pool)if(s.pending)s=Slot{};
 }
 void boundary(bool valid,bool cancel=false){
  if(!target)return;
  close(valid);
  bool busy=poll();
  if(cancel||((count==target||!active&&pool[count%ring].pending)&&busy&&++tail>60)){finish();return;}
  if(count<target){open();if(active)tail=0;}
  else if(!busy)finish();
 }
};
}
