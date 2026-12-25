// Same camera basis as cockpit rays. Store a fixed-size indexed grid.
// Empty samples mark inactive DXR triangles.
static const uint W16=3840,H16=2160,S16=0;
ByteAddressBuffer cells192:register(t4);
ByteAddressBuffer surface16:register(t3);
uint addr16(uint i){return S16+i*24;}
float depth16(uint i){
 uint addr=addr16(i);
 uint4 data=surface16.Load4(addr);
 if((data.z|data.w|surface16.Load(addr+16)|surface16.Load(addr+20))==0)return 0;
 float d=asfloat(data.x);
 return isfinite(d)&&d>=.025/100000&&d<=1?.025/d:0;
}
// Each observed surface owns its pixel footprint. Compatible neighbours share
// corners. At depth breaks each side ends at the edge instead of losing a cell.
#ifndef SHARED182
#include "adaptive193.hlsli"
void build16(uint2 px){
 uint i=px.y*W16+px.x;
 uint tile199=(mode&8388608)?px.x/960+4*(px.y/720):0;
 if((mode&8388608) && !(mode&65536) && !pixels.Load(W16*H16*76+64+tile199*4))return;
 float z=depth16(i);
 if(mode&65536)pixels.Store(W16*H16*76+256+4*i,asuint(z));
 uint level193=0;
 if(mode&524288)level193=choose193(px,z);
 uint size193=1u<<level193;
 if(mode&262144){
  // Allocate adjacent quads together, preserving the original material ID.
  // Keep one inactive slot if necessary so even an empty view has a valid BLAS.
  bool keep192=(z>0 && all((px&(size193-1))==0)) || ((mode&8388608)?(px.x%960==0 && px.y%720==0):i==0);
  uint count192=WaveActiveCountBits(keep192),base192=0;
  if(WaveIsFirstLane() && count192)pixels.InterlockedAdd(W16*H16*76+4*tile199,count192,base192);
  uint cell192=tile199*(960*720)+WaveReadLaneFirst(base192)+WavePrefixCountBits(keep192);
  if(!keep192)return;
  pixels.Store(W16*H16*72+4*cell192,i|(level193<<24));
  i=cell192;
 }
 float3 eye=(nearH.xyz-farH.xyz)/nearH.w;
 // The topology never changes. Initialize the index region once per grid allocation.
 if(mode&2048){
 uint base=(i-tile199*(960*720))*4,offset=W16*H16*48+i*24;
 pixels.Store3(offset,base+uint3(0,1,2));
 pixels.Store3(offset+12,base+uint3(1,3,2));
 }
 if(z==0){
  // Private indices stay distinct. Coincident finite vertices can become
  // a visible quad on update. NaN-inactive triangles cannot change state.
  uint3 empty189=uint3(0x7fc00000u,0,0);
  if(mode&131072){
   float2 uv=(float2(px)+.5)*float2(2./W16,-2./H16)+float2(-1,1);
   empty189=asuint(eye+20.*(farH.xyz+ax.xyz*uv.x+ay.xyz*uv.y));
  }
  [unroll]for(uint k=0;k<4;k++)pixels.Store3(i*48+k*12,empty189);
  return;
 }
 [unroll]for(uint k=0;k<4;k++){
  int2 corner=int2(px)+int2(k&1,k>>1)*int(size193);
  float anchor193=size193==1?z:depth16((corner.y-int(k>>1))*W16+corner.x-int(k&1));
  float sum=0,count=0;
  [unroll]for(int j=0;j<4;j++){
   int2 q=clamp(corner-int2(j&1,j>>1),0,int2(3839,2159));
   float t=depth16(q.y*3840+q.x);
   if(t>0 && abs(t-anchor193)<.015*min(t,anchor193)){sum+=t;count+=1;}
  }
  float2 ndc=float2(corner)*float2(2./3840,-2./2160)+float2(-1,1);
  float3 pos=eye+sum/max(1,count)*(farH.xyz+ax.xyz*ndc.x+ay.xyz*ndc.y);
  pixels.Store3(i*48+k*12,asuint(pos));
 }

}
#else
void build16(uint2 px){
 uint i=px.y*W16+px.x;
 float z=depth16(i);
 float3 eye=(nearH.xyz-farH.xyz)/nearH.w;
 // The first plane holds common top-left corners. At discontinuities
 // the other three planes provide private vertices for each footprint.
 uint offset=W16*H16*48+i*24;
 uint4 ids=i+uint4(0,1,2,3)*(W16*H16);
 if(z==0){
  // DXR inactive triangles: a quiet NaN in the X component of each
  // vertex excludes both missing triangles while preserving primitive IDs.
  pixels.Store3(i*12,uint3(0x7fc00000u,0,0));
  pixels.Store3(offset,i.xxx);
  pixels.Store3(offset+12,i.xxx);
  return;
 }
 float depths[9];
 [unroll]for(int t=0;t<9;t++){
  int2 q=clamp(int2(px)+int2(t%3,t/3)-1,0,int2(3839,2159));
  depths[t]=depth16(q.y*3840+q.x);
 }
 [unroll]for(uint k=0;k<4;k++){
  int2 corner=int2(px)+int2(k&1,k>>1);
  float sum=0,count=0,lo=1e10,hi=0;
  [unroll]for(int j=0;j<4;j++){
   int2 q=int2(k&1,k>>1)+1-int2(j&1,j>>1);
   float t=depths[q.y*3+q.x];
   lo=min(lo,t);hi=max(hi,t);
   if(t>0 && abs(t-z)<.015*min(t,z)){sum+=t;count+=1;}
  }
  // All four owners must accept all four samples in identical order.
  if(k!=0 && hi-lo<.015*lo && corner.x<3840 && corner.y<2160){
   ids[k]=corner.y*3840+corner.x;
   continue;
  }
  float2 ndc=float2(corner)*float2(2./3840,-2./2160)+float2(-1,1);
  float3 pos=eye+sum/max(1,count)*(farH.xyz+ax.xyz*ndc.x+ay.xyz*ndc.y);
  pixels.Store3(ids[k]*12,asuint(pos));
 }
 pixels.Store3(offset,ids.xyz);
 pixels.Store3(offset+12,ids.ywz);

}
#endif
float3 unpack165(uint v){
 return float3(v&511,(v>>9)&511,(v>>18)&511)*exp2(float(v>>27)-24.);
}
void hit16(uint prim,float3 hit193,float3 d,out Mat m,out float3 n,out float3 face,out float3 e){
 uint i=prim/2;
 if(mode&262144)i=cells192.Load(4*i);
 if((mode&524288) && (i>>24)){
  uint width193=1u<<(i>>24);
  i&=0xffffff;
  float3 rel=hit193-(nearH.xyz-farH.xyz)/nearH.w;
  // Invert the ray basis even when the projection is off-axis.
  float3 x=cross(ay.xyz,farH.xyz),y=cross(farH.xyz,ax.xyz);
  float2 ndc=float2(dot(rel,x),dot(rel,y))/dot(rel,cross(ax.xyz,ay.xyz));
  float2 xy=(ndc*float2(.5,-.5)+.5)*float2(W16,H16);
  uint2 origin=uint2(i%W16,i/W16);
  uint2 texel=uint2(clamp(xy,float2(origin),float2(origin+width193-1)));
  i=texel.y*W16+texel.x;
 }
 // Keep the material of the observed surface on both sides of the diagonal.
 m=(Mat)0;m.alpha=1;e=0;
 float3 normalSum=0;
 {
  uint addr=addr16(i);
  uint4 a=surface16.Load4(addr+4);
  m.diffuse+=unpack150(a.y);
  m.f0+=unpack150(a.z);
  m.r+=(a.x&1023)/1023.;
  float2 u=float2((a.x>>10)&1023,(a.x>>20)&1023)/1023.-.5;
  float r=dot(u,u);
  normalSum+=float3(u*sqrt(max(0,16-64*r)),8*r-1);
  e+=unpack165(a.w);
  m.incident+=unpack165(surface16.Load(addr+20));
 }
 m.r=max(.04,m.r);
 float3 v=normalSum;
 n=dot(v,v)>.0001?normalize(normalize(ax.xyz)*v.x+normalize(ay.xyz)*v.y+normalize(farH.xyz)*v.z):-d;
 if(dot(n,d)>0)n=-n;
 face=n;
}
