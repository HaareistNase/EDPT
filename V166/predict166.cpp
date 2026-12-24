#define NOMINMAX
#include <windows.h>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <cstdint>

// Shared Windows pool, caller participates. No outstanding reads on return.
static unsigned concurrency(){
 static const unsigned limit=[](){
  const char* setting=std::getenv("EDPT_THREADS");
  unsigned available=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
  int requested=setting?std::atoi(setting):0;
  return std::clamp(requested>0?unsigned(requested):available,1u,std::min(32u,std::max(1u,available)));
 }();
 return limit;
}
template<class F> void parallel170(int count,F fn){
 struct Job {
  std::atomic<int> next{0};
  int end;
  F& task;
  void run(){for(;;){int i=next.fetch_add(1,std::memory_order_relaxed);if(i>=end)return;task(i);}}
  static void CALLBACK invoke(PTP_CALLBACK_INSTANCE,void* arg,PTP_WORK){
   static_cast<Job*>(arg)->run();
  }
 };
 Job job{{0},count,fn};
 unsigned n=std::min(concurrency(),unsigned(count));
 auto work=n>1?CreateThreadpoolWork(Job::invoke,&job,nullptr):nullptr;
 if(work)for(unsigned i=1;i<n;++i)SubmitThreadpoolWork(work);
 job.run();
 if(work){WaitForThreadpoolWorkCallbacks(work,FALSE);CloseThreadpoolWork(work);}
}

// Input arrays are contiguous float32 xyz and 12-float lamp records.
// Each tile visits its lamps in the original order. Accumulate in float64.
extern "C" __declspec(dllexport) void predict166(
 const float* p,const float* normals,const float* lights,const int32_t* ids,
 const int32_t* offsets,double* out) {
 parallel170(576,[&](int tile){
  if(offsets[tile]==offsets[tile+1])return;
  const int origin=(tile/32)*3200+(tile%32)*10;
  float lo[3]={1e30f,1e30f,1e30f},hi[3]={-1e30f,-1e30f,-1e30f};
  for(int y=0;y<10;++y)for(int x=0;x<10;++x){
   const float* a=p+3*(origin+y*320+x);
   for(int k=0;k<3;++k){lo[k]=std::min(lo[k],a[k]);hi[k]=std::max(hi[k],a[k]);}
  }
  for(int j=offsets[tile];j<offsets[tile+1];++j){
   const float* s=lights+12*ids[j];
   float bound=0;
   for(int k=0;k<3;++k){
    float b=std::max(0.f,std::max(lo[k]-s[k],s[k]-hi[k]));
    bound+=b*b;
   }
   const float r2=s[3]*s[3];
   if(bound>=r2)continue;
   for(int y=0;y<10;++y)for(int x=0;x<10;++x){
    const int i=3*(origin+y*320+x);
    float a=s[0]-p[i],b=s[1]-p[i+1],c=s[2]-p[i+2];
    float q=a*a+b*b+c*c;
    if(!(q<r2))continue;
    q=std::max(.0001f,q);
    float dist=std::sqrt(q),cosine=std::max(0.f,(a*normals[i]+b*normals[i+1]+c*normals[i+2])/dist);
    float t=q/r2,f=1.f-t*t;
    float w=cosine*(f*f)/std::max(q,s[7]*s[7]);
    if(s[11]>0){
     float align=-(a*s[8]+b*s[9]+c*s[10])/dist;
     float u=std::clamp((align-s[11])/(1.f-s[11]),0.f,1.f);
     w*=u*u*(3.f-2.f*u);
    }
    for(int k=0;k<3;++k)out[i+k]+=w*s[k+4];
   }
  }
  });
}

extern "C" __declspec(dllexport) int emitting166(const uint32_t* surface,int32_t* indices){
 constexpr int blocks=64, span=2560*1440/blocks;
 int counts[blocks];
 parallel170(blocks,[&](int b){
  int start=b*span,n=0;
  for(int i=start;i<start+span;++i)
   if(surface[6*i+4])indices[start+n++]=i;
  counts[b]=n;
 });
 // Preserve raster order even when blocks finish out of order.
 int total=0;
 for(int b=0;b<blocks;++b){
  if(counts[b])std::memmove(indices+total,indices+b*span,counts[b]*sizeof(int32_t));
  total+=counts[b];
 }
 return total;
}
