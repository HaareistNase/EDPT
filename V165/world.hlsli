// Same camera basis as cockpit rays. Store a fixed-size indexed grid.
// Degenerate triangles reject background and discontinuities without readback.
static const uint W16=2560,H16=1440,S16=0;
ByteAddressBuffer surface16:register(t3);
uint addr16(uint i){return S16+i*24;}
float depth16(uint i){
 uint addr=addr16(i);
 uint4 data=surface16.Load4(addr);
 if((data.z|data.w|surface16.Load(addr+16)|surface16.Load(addr+20))==0)return 0;
 float d=asfloat(data.x);
 return isfinite(d)&&d>=.025/100000&&d<=1?.025/d:0;
}
uint3 valid16(uint3 ids,float3 z){
 float lo=min(z.x,min(z.y,z.z));
 return lo>0 && max(z.x,max(z.y,z.z))<lo*1.08?ids:uint3(0,0,0);
}
void build16(uint2 px){
 uint i=px.y*W16+px.x;
 float z=depth16(i);
 float2 ndc=(float2(px)+.5)*float2(2./2560,-2./1440)+float2(-1,1);
 float3 eye=(nearH.xyz-farH.xyz)/nearH.w;
 float3 pos=eye+z*(farH.xyz+ax.xyz*ndc.x+ay.xyz*ndc.y);
 pixels.Store3(i*12,asuint(pos));
 if(px.x>=2559||px.y>=1439)return;
 float a=depth16(i+1),b=depth16(i+2560),c=depth16(i+2561);
 uint o=2560*1440*12+24*(px.y*2559+px.x);
 pixels.Store3(o,valid16(uint3(i,i+1,i+2560),float3(z,a,b)));
 pixels.Store3(o+12,valid16(uint3(i+1,i+2561,i+2560),float3(a,c,b)));
}
float3 unpack165(uint v){
 return float3(v&511,(v>>9)&511,(v>>18)&511)*exp2(float(v>>27)-24.);
}
void hit16(uint prim,float2 bary,float3 d,out Mat m,out float3 n,out float3 face,out float3 e){
 uint cell=prim/2,i=cell+cell/2559;
 uint3 ids=(prim&1)?uint3(i+1,i+2561,i+2560):uint3(i,i+1,i+2560);
 float3 w=float3(1-bary.x-bary.y,bary);
 // Barycentrics refer to actual 3D surface points. Decode before interpolation.
 m=(Mat)0;m.alpha=1;e=0;
 float3 normalSum=0;
 [unroll]for(uint j=0;j<3;j++){
  uint addr=addr16(ids[j]);
  uint4 a=surface16.Load4(addr+4);
  m.diffuse+=w[j]*unpack150(a.y);
  m.f0+=w[j]*unpack150(a.z);
  m.r+=w[j]*(a.x&1023)/1023.;
  float2 u=float2((a.x>>10)&1023,(a.x>>20)&1023)/1023.-.5;
  float r=dot(u,u);
  normalSum+=w[j]*float3(u*sqrt(max(0,16-64*r)),8*r-1);
  e+=w[j]*unpack165(a.w);
  m.incident+=w[j]*unpack165(surface16.Load(addr+20));
 }
 m.r=max(.04,m.r);
 float3 v=normalSum;
 n=dot(v,v)>.0001?normalize(normalize(ax.xyz)*v.x+normalize(ay.xyz)*v.y+normalize(farH.xyz)*v.z):-d;
 if(dot(n,d)>0)n=-n;
 face=n;
}
