#include <algorithm>
#include <cmath>
#include <cstdint>

// Input arrays are contiguous float32 xyz and 12-float lamp records.
// Each tile visits its lamps in the original order. Accumulate in float64.
extern "C" __declspec(dllexport) void predict166(
 const float* p,const float* normals,const float* lights,const int32_t* ids,
 const int32_t* offsets,double* out) {
 for(int tile=0;tile<576;++tile){
  if(offsets[tile]==offsets[tile+1])continue;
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
 }
}

extern "C" __declspec(dllexport) int emitting166(const uint32_t* surface,int32_t* indices){
 int n=0;
 for(int i=0;i<2560*1440;++i)
  if(surface[6*i+4])indices[n++]=i;
 return n;
}
