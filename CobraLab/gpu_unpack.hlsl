#include "light_layout.h"
Buffer<uint4> instances:register(t0);
RWStructuredBuffer<float4> decoded:register(u0);
cbuffer LightTransform:register(b2){float4 transform[47];}
cbuffer Range:register(b0){uint first;uint num;uint spotStride;uint area;}
float3 decodeAxis(uint bits){
  float3 axis=normalize(float3((bits&4)?-1:1,max(-1,(int(bits)>>17)/16383.),max(-1,(int(bits<<15)>>18)/8191.)));
  axis=(bits&3)==0?axis:((bits&3)==1?axis.zxy:axis.yzx);
  float3 direction=float3(dot(transform[2].xyz,axis),dot(transform[3].xyz,axis),dot(transform[4].xyz,axis));
  return normalize(direction);
}
[numthreads(64,1,1)]
void unpack(uint i:SV_DispatchThreadID){
 if(i>=num)return;
 // Slot zero is reserved. Transform the engine's directional light to view space.
 if(first==1 && i==0){
  float3 l=-transform[42].xyz;
  float3 v=float3(dot(transform[2].xyz,l),dot(transform[3].xyz,l),dot(transform[4].xyz,l));
  float3 flux=transform[40].rgb*transform[0].x;
  bool valid=abs(dot(v,v)-1)<.01 && all(flux>=0) && all(flux<60000);
  decoded[PROFILE_BASE]=float4(transform[0].x,0,0,0);
  decoded[0]=valid?float4(v,1):0;
  float focal=length(transform[11].xyz)*1080;
  decoded[1]=float4(valid?flux:0,(focal>300 && focal<30000)?focal:1870.615);
 }
 uint start=i*max(2u,spotStride);
 float4 lamp=asfloat(instances[start]);
 uint4 values=instances[start+1];
 float4 pos=float4(lamp.xyz,1);
 float3 center=float3(dot(transform[2],pos),dot(transform[3],pos),dot(transform[4],pos));
 uint index=first+i;
 float4 cone=0;
 float4 profile=0;
 if(area){
  if(spotStride==2){
   cone=float4(decodeAxis(asuint(lamp.w))*(.5*f16tof32(values.x>>16)),-1);
   center+=cone.xyz;
   profile.w=f16tof32(values.x);
   // Tube width and specular response share the fourth packed attribute.
   profile.xy=float2(values.w&1023,(values.w>>10)&1023)/1023.;
   profile.x*=profile.w;
   profile.z=asfloat(f32tof16(transform[46].x)|(f32tof16(transform[46].y)<<16));
   values.xy=values.yz;
  }else{
   uint4 ext=instances[start+2];
   cone=float4(decodeAxis(values.z)*(.5*f16tof32(values.x)),-2);
   profile=float4(decodeAxis(values.w)*(.5*f16tof32(ext.z)),lamp.w);
   values.xy=ext.yx;
  }
  lamp.w=profile.w+sqrt(dot(cone.xyz,cone.xyz)+dot(profile.xyz,profile.xyz));
  values.z=asuint(.1);
 }else if(spotStride){
  uint bits=values.w;
  float3 direction=decodeAxis(bits);
  uint2 angles=instances[start+2].xy>>16;
  cone=float4(normalize(direction),asfloat(angles.x|(angles.y<<16)));
  profile.x=lamp.w*(values.x>>16)/65535.;
  profile.y=f16tof32(instances[start+2].w);
  values.z=asuint(lamp.w*(values.x&65535)/65535.);
  values.x=instances[start+1].z;
 }
 if(!spotStride && !area)profile.xy=float2(transform[0].x,f16tof32(values.w>>16));
 decoded[SHAPE_BASE+index]=cone;
 decoded[PROFILE_BASE+index]=profile;
 float3 rgb=((values.x>>uint3(0,10,20))&1023)/1023.0;
 decoded[index*2]=float4(center,lamp.w);
 decoded[(first+i)*2+1]=float4(rgb*asfloat(values.y)*transform[46].z,asfloat(values.z));
}
