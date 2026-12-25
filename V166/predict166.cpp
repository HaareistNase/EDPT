#define NOMINMAX
#include <windows.h>
#include <atomic>
#include <intrin.h>
#include <vector>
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
extern "C" __declspec(dllexport) void predict182(
 const float* p,const float* normals,const float* lights,const int32_t* ids,
 const int32_t* offsets,double* out,double* scores) {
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
    // A back-facing receiver contributes zero to both RGB and selection weight.
    float nd=a*normals[i]+b*normals[i+1]+c*normals[i+2];
    if(!(nd>0))continue;
    q=std::max(.0001f,q);
    float dist=std::sqrt(q),cosine=nd/dist;
    float t=q/r2,f=1.f-t*t;
    float w=cosine*(f*f)/std::max(q,s[7]*s[7]);
    if(s[11]>0){
     float align=-(a*s[8]+b*s[9]+c*s[10])/dist;
     if(align<=s[11])continue;
     float u=std::clamp((align-s[11])/(1.f-s[11]),0.f,1.f);
     w*=u*u*(3.f-2.f*u);
    }
    if(scores)scores[j]+=w; // one writer per tile entry
    for(int k=0;k<3;++k)out[i+k]+=w*s[k+4];
   }
  }
  });
}

extern "C" __declspec(dllexport) int emitting166(const uint32_t* surface,int32_t* indices){
 constexpr int blocks=64, span=3840*2160/blocks;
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

// Each 10x10 tile owns two normal-equation systems, near and far.
template<bool compact> static void samplesImpl(const uint32_t* surface,double scale,
 float* pos,float* normal,double* dirs,double* base,double* energy,float* depth){
 parallel170(180,[&](int y){
  for(int x=0;x<320;++x){
   int i=y*320+x,j=i*3;
   auto a=compact ? surface+4*i : surface+6*((12*y+6)*3840+12*x+6);
   float d;std::memcpy(&d,a,4);depth[i]=d;
   float z=.025f/std::max(d,2.5e-7f);
   pos[j]=float((x+.5-160)*scale*z);pos[j+1]=float((90-y-.5)*scale*z);pos[j+2]=z;
   double u=((a[1]>>10)&1023)/1023.-.5,v=((a[1]>>20)&1023)/1023.-.5;
   double r=u*u+v*v,t=std::sqrt(std::max(0.,16-64*r));
   dirs[j]=u*t;dirs[j+1]=v*t;dirs[j+2]=8*r-1;
   double power=std::ldexp(1.,int(a[compact?3:5]>>27)-24);
   float dot=0;
   for(int k=0;k<3;++k){
    base[j+k]=((a[2]>>(8*k))&255)/255.;
    energy[j+k]=((a[compact?3:5]>>(9*k))&511)*power;
    normal[j+k]=float(dirs[j+k]);dot+=normal[j+k]*pos[j+k];
   }
   if(dot>0)for(int k=0;k<3;++k)normal[j+k]=-normal[j+k];
  }
 });
}
extern "C" __declspec(dllexport) void samples173(const uint32_t* surface,double scale,
 float* pos,float* normal,double* dirs,double* base,double* energy,float* depth){samplesImpl<false>(surface,scale,pos,normal,dirs,base,energy,depth);}
extern "C" __declspec(dllexport) void samples191(const uint32_t* surface,double scale,
 float* pos,float* normal,double* dirs,double* base,double* energy,float* depth){samplesImpl<true>(surface,scale,pos,normal,dirs,base,energy,depth);}
extern "C" __declspec(dllexport) void systems173(const double* dirs,const double* base,
 const double* energy,const float* depth,double* lhs,double* rhs,int* counts){
 parallel170(576,[&](int tile){
  for(int y=0;y<10;++y)for(int x=0;x<10;++x){
   int i=(tile/32*10+y)*320+tile%32*10+x,j=i*3;
   float d=depth[i];
   if(!(d>=.025f/100000 && d<=1) || std::max({base[j],base[j+1],base[j+2]})<=.045)continue;
   int t=tile+(d<.0025f?576:0);++counts[t];
   double q[]={1,dirs[j],dirs[j+1],dirs[j+2]},rgb[3];
   for(int k=0;k<3;++k)rgb[k]=std::min(6.,energy[j+k]/std::max(.08,base[j+k]));
   for(int k=0;k<4;++k){
    for(int m=0;m<4;++m)lhs[16*t+4*k+m]+=q[k]*q[m];
    for(int m=0;m<3;++m)rhs[12*t+3*k+m]+=q[k]*rgb[m];
   }
  }
  for(int t=tile;t<1152;t+=576)
   for(int k=0;k<4;++k)lhs[16*t+5*k]+=(k?.08:.01)*counts[t];
 });
}

#include <vector>
// Sorted sector IDs and first minimum in raster order match the Python reduction.
template<bool compact> static int sectorsImpl(const uint32_t* surface,double scale,double* out){
 struct Sector{double x,y,w,rgb[3],best;int pixel;float z;};
 try{
  struct Light191{uint32_t pixel,depth,emission;};
  static_assert(sizeof(Light191)==12);
  thread_local std::vector<Light191> ordered,tmp;
  thread_local std::vector<int32_t> indices,keys;
  thread_local std::vector<float> depths;
  thread_local std::vector<Sector> sectors(112*160);
  std::fill(sectors.begin(),sectors.end(),Sector{});
  int n;
  if constexpr(compact){
   if(surface[0]>262144)return -1;
   n=int(surface[0]);
   // GPU atomics have no raster order. Stable radix passes restore the original
   // order for floating point sums and for ties in the representative pixel.
   ordered.resize(n);tmp.resize(n);
   if(n)std::memcpy(ordered.data(),surface+360001,n*sizeof(Light191));
   for(unsigned shift:{0u,12u}){
    unsigned counts[4096]={};
    for(auto& e:ordered)++counts[(e.pixel>>shift)&4095u];
    unsigned offset=0;
    for(auto& count:counts){unsigned length=count;count=offset;offset+=length;}
    for(auto& e:ordered)tmp[counts[(e.pixel>>shift)&4095u]++]=e;
    ordered.swap(tmp);
   }
   indices.resize(n);
  }else{
   indices.resize(3840*2160);
   n=emitting166(surface,indices.data());
  }
  depths.resize(n);
  keys.resize(n);
  // Sorted raster order makes horizontal strips disjoint even in depth bins.
  // Capture raw addresses, since thread_local vectors belong to the caller.
  auto lights=ordered.data();auto ix=indices.data();auto zs=depths.data();
  auto bins=sectors.data();auto groups=keys.data();
  std::atomic<bool> invalid{false};
  int start[11]={};start[10]=n;
  for(int row=1;row<10;++row){
   int l=start[row-1],r=n;
   while(l<r){
    int mid=l+(r-l)/2;
    if((compact?int(lights[mid].pixel):ix[mid])<row*216*3840)l=mid+1;else r=mid;
   }
   start[row]=l;
  }
  parallel170(10,[&](int row){
  int used=start[row];
  for(int j=used;j<start[row+1];++j){
   int i=compact?int(lights[j].pixel):ix[j],x=i%3840,y=i/3840;
   uint32_t code=compact?lights[j].emission:surface[i*6+4];
   float d;std::memcpy(&d,compact?&lights[j].depth:surface+i*6,4);
   float z=.025f/std::max(d,1.e-8f);
   if(!(d<=1&&z<50000))continue;
   double f=std::ldexp(1.,int(code>>27)-24);
   double rgb[]={f*(code&511),f*((code>>9)&511),f*((code>>18)&511)};
   if(std::max({rgb[0],rgb[1],rgb[2]})<=.05)continue;
   int key=(int(std::floor(std::log2(z)*5))+28)*160+x/240*10+y/216;
   if(key<0||key>=112*160){invalid.store(true);return;}
   auto& b=bins[key];
   double w=(rgb[0]+rgb[1]+rgb[2])/3;
   b.x+=x*w;b.y+=y*w;b.w+=w;
   float projected=float(scale)*z;double area=projected*projected;
   for(int k=0;k<3;++k)b.rgb[k]+=rgb[k]*area;
   zs[used]=d;ix[used]=i;groups[used++]=key;
  }
  for(int j=row;j<112*160;j+=10){
   auto& b=bins[j];if(b.w){b.x/=b.w;b.y/=b.w;b.best=1e30;}
  }
  for(int j=start[row];j<used;++j){
   auto& b=bins[groups[j]];int i=ix[j];
   double x=i%3840-b.x,y=i/3840-b.y,q=x*x+y*y;
   if(q<b.best){b.best=q;b.pixel=i;b.z=zs[j];}
  }
  });
  if(invalid.load())return -1;
  int rows=0;
  for(auto& b:sectors)if(b.w){
   float d=b.z;
   out[0]=b.pixel;out[1]=.025f/d;
   for(int k=0;k<3;++k)out[k+2]=b.rgb[k];
   out+=5;++rows;
  }
  return rows;
 }catch(...){return -1;}
}
extern "C" __declspec(dllexport) int sectors173(const uint32_t* surface,double scale,double* out){return sectorsImpl<false>(surface,scale,out);}
extern "C" __declspec(dllexport) int sectors191(const uint32_t* surface,double scale,double* out){return sectorsImpl<true>(surface,scale,out);}
extern "C" __declspec(dllexport) void hud173(const uint32_t* raw,const float* lut,float* diff,float* peak){
 constexpr int area=480*270;
 parallel170(30,[&](int row){
  for(int i=row*4320;i<(row+1)*4320;++i){
   auto a=raw[i],b=raw[i+area];
   float r=std::max(0.f,lut[b&2047]-lut[a&2047]);
   float g=std::max(0.f,lut[(b>>11)&2047]-lut[(a>>11)&2047]);
   float v=std::max(0.f,lut[(b>>22)*2]-lut[(a>>22)*2]);
   diff[3*i]=r;diff[3*i+1]=g;diff[3*i+2]=v;
   peak[i]=std::max({r,g,v});
  }
 });
}

// Keep the original lamp order, including the offset of every volume sample.
extern "C" __declspec(dllexport) int tiles175(int n,const uint8_t* h,const uint8_t* v,
 int* offsets,int* ids){
 // The two numpy bool planes are contiguous bytes. Test 16 candidate
 // lights per instruction and enumerate set bits in original order.
 int used=0;
 for(int y=0;y<18;y++)for(int x=0;x<32;x++){
  offsets[y*32+x]=used;
  int j=0;
  for(;j+16<=n;j+=16){
   __m128i a=_mm_loadu_si128((const __m128i*)(h+x*n+j));
   __m128i b=_mm_loadu_si128((const __m128i*)(v+y*n+j));
   unsigned mask=0xffffu ^ unsigned(_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_and_si128(a,b),_mm_setzero_si128())));
   while(mask){
    unsigned long bit;_BitScanForward(&bit,mask);
    ids[used++]=j+bit;mask&=mask-1;
   }
  }
  for(;j<n;j++)if(h[x*n+j]&&v[y*n+j])ids[used++]=j;
 }
 offsets[576]=used;return used;
}
extern "C" __declspec(dllexport) void merge175(int np,const int* po,const int* pi,
 const int* so,const int* si,int* header,int* ids){
 int n=0;
 for(int k=0;k<576;k++){
  int start=n;
  for(int j=po[k];j<po[k+1];j++)ids[n++]=pi[j];
  for(int j=so[k];j<so[k+1];j++)ids[n++]=np+si[j];
  header[2*k]=start;header[2*k+1]=n-start;
 }
}
extern "C" __declspec(dllexport) int ratios175(const double* predicted,const double* base,
 const double* energy,const float* depth,double* ratios){
 int used=0;
 for(int i=0;i<57600;i++){
  int j=i*3;
  double pred=(predicted[j]*base[j]+predicted[j+1]*base[j+1]+predicted[j+2]*base[j+2])/3.;
  double obs=(energy[j]+energy[j+1]+energy[j+2])/3.;
  if(pred>1&&obs>.0001&&obs<5&&depth[i]>0)ratios[used++]=obs/pred;
 }
 return used;
}
extern "C" __declspec(dllexport) void subtract175(const double* predicted,const double* base,
 double* energy,double factor){
 for(int i=0;i<57600*3;i++)energy[i]=std::max(0.,energy[i]-predicted[i]*factor*base[i]);
}

// Disjoint depth intervals, conservative sphere overlap. Keep the original
// light indices and accumulation order. Out-of-budget packets use full lists.
extern "C" __declspec(dllexport) int slices180(const int* header,const int* ids,
 const float* lamps,int* compact,int* output,int capacity){
 constexpr float edges[]={2,5,10,20,40,80,160,320};
 int n=0;
 const int total=header[1150]+header[1151];
 if(!total)return -1;
 struct Range{int first,end;};
 std::vector<Range> ranges(1+*std::max_element(ids,ids+total));
 for(size_t id=0;id<ranges.size();id++){
  const float* l=lamps+12*id;
  float low=l[2]-l[3]-.125f, high=l[2]+l[3]+.125f;
  int first=0;while(first<8 && low>edges[first])++first;
  int end=first+1;while(end<9 && high>=edges[end-1])++end;
  ranges[id]={first,end};
 }
 for(int k=0;k<576;k++){
  int counts[9]={},cursor[9];
  int base=header[k*2],end=base+header[k*2+1];
  for(int pass=0;pass<2;pass++){
   for(int j=base;j<end;j++){
    int id=ids[j];Range range=ranges[id];
    for(int z=range.first;z<range.end;z++){
     if(pass)output[cursor[z]++]=id;else ++counts[z];
    }
   }
   if(!pass)for(int z=0;z<9;z++){
    int off=2*(576*z+k);
    compact[off]=cursor[z]=n;compact[off+1]=counts[z];
    n+=counts[z];if(n>capacity)return -1;
   }
  }
 }
 return n;
}
