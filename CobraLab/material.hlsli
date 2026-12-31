StructuredBuffer<float4> vertices:register(t11);
Texture2D<float2> nativeDetail:register(t12);
SamplerState detailSampler:register(s0);
Texture2D<float4> uvStream:register(t2);
Texture2D<uint4> layerAtlas:register(t10);
Texture2D<uint4> atlas:register(t7);
Texture2D<uint4> links:register(t9);
struct Material { float3 diffuse,f0;float roughness,opacity; };
float4 vertexUV(uint i){return uvStream[uint2(i%4096,i/4096)];}
void tap(int2 p,int2 size,uint2 origin,float weight,inout float4 color,inout float metal,inout float alpha,bool edgeClamp,bool layerSource){
 // frac(uv)*size-.5 plus the two bilinear offsets spans [-1,size].
 // One wrap gives exactly the signed remainder used by Path70.
 int2 q=edgeClamp?clamp(p,0,size-1):select(p<0,size-1,select(p>=size,int2(0,0),p));
 uint src=origin.x+16384*origin.y+q.x+q.y*size.x;
 uint2 location=uint2(src%16384,(src/16384)&16383);
 uint4 tex=layerSource?layerAtlas[location]:atlas[location];
 color+=weight*float4((tex.xyz&1023)/1023.,(tex.w>>8)/255.);
 alpha+=weight*((tex.x>>10)|((tex.y>>10)<<6))/255.;
 metal+=weight*(tex.w&255)/255.;
}
bool sampleLayer(float4 a,float4 b,float4 c,float2 bary,int2 size,uint2 origin,out float4 t,out float metal,out float alpha,bool anisotropic=false,bool edgeClamp=false,uint lastMip=15,float3 perspective=float3(1,1,1),bool layerSource=true){
 t=0;metal=0;alpha=0;
 float2 uv=a.xy*(1-bary.x-bary.y)+b.xy*bary.x+c.xy*bary.y;
 if(!all(isfinite(uv)))return false;
 // Approximate primary footprint from projected triangle edges.
 float2 da=(a.xy-uv)*perspective.x;
 float2 u=((b.xy-uv)*perspective.y-da)*size,v=((c.xy-uv)*perspective.z-da)*size;
 float2 e=b.zw-a.zw,f2=c.zw-a.zw;
 float det=abs(e.x*f2.y-e.y*f2.x);
 float lod=0;uint samples=1;float2 axis=0;
 if(det>1e-8){
  float2 dx=(u*f2.y-v*e.y)/det,dy=(v*e.x-u*f2.x)/det;
  float lx=length(dx),ly=length(dy);
  float major=max(lx,ly),minor=max(1.,min(lx,ly));
  if(anisotropic){
   // Principal axes of the projected footprint, including skewed UVs.
   float aa=dot(dx,dx),bb=dot(dy,dy),ab=dot(dx,dy);
   float lambda=.5*(aa+bb+length(float2(aa-bb,2*ab)));
   major=sqrt(lambda);
   minor=max(1.,abs(dx.x*dy.y-dx.y*dy.x)/max(major,1.e-8));
   float2 principal=aa>=bb?float2(lambda-bb,ab):float2(ab,lambda-aa);
   principal=dot(principal,principal)>1.e-16?normalize(principal):float2(1,0);
   samples=uint(clamp(ceil(major/minor),1.,16.));
   axis=(dx*principal.x+dy*principal.y)/size;
   major=max(minor,major/samples);
  }
  lod=clamp(log2(max(1.,major)),0,min(lastMip,(uint)firstbithigh(max(size.x,size.y))));
 }
 uint addr=origin.x+16384*origin.y;
 for(uint level=0;level<uint(lod);level++){
  addr+=size.x*size.y;
  size=max(1,size>>1);
 }

 [unroll]for(int k=0;k<2;k++){
  float blend=k?frac(lod):1-frac(lod);
  blend/=samples;
  [loop]for(uint q=0;q<samples&&blend>0;q++){
   float2 coord=uv+axis*((q+.5)/samples-.5);
   float2 pt=(edgeClamp?saturate(coord):frac(coord))*size-.5;
   int2 start=int2(floor(pt));float2 f=frac(pt);
   [unroll]for(int y=0;y<2;y++)[unroll]for(int x=0;x<2;x++)
    tap(start+int2(x,y),size,uint2(addr%16384,addr/16384),blend*(x?f.x:1-f.x)*(y?f.y:1-f.y),t,metal,alpha,edgeClamp,layerSource);
  }
  addr+=size.x*size.y;
  size=max(1,size>>1);
 }
 return true;
}
uint4 packedAt(uint i){return atlas[uint2(i%16384,i/16384)];}
float3 modulateValue(float3 base,float3 value,float amount,uint mode){
 if(mode==1)value*=dot(base,float3(.3086,.6094,.082));
 if(mode==2)value*=base;
 return mode==3?base:lerp(base,value,amount);
}
#include "layered.hlsli"
bool materialAt(uint id,float2 bary,float2 pixel,out Material m){
 m=(Material)0;
 uint4 link=links[uint2(id%4096,id/4096)];
 if(link.y==0xffffffff)return false;
 if(!link.y)return false;
 uint2 origin=uint2(link.x&16383,(link.x>>16)&16383);
 int2 size=int2(link.y&65535,link.y>>16);
 float4 a=vertexUV(id*3),b=vertexUV(id*3+1),c=vertexUV(id*3+2);
 if(link.y==0xfffffffe)return layered(link,a,b,c,bary,m);
 float4 t;float metal,alpha;
 if(!sampleLayer(a,b,c,bary,size,origin,t,metal,alpha,true,false,15,float3(1,1,1),false))return false;
 if(link.x&0x8000){
   float4 tint=f16tof32(packedAt(link.z)),rm=f16tof32(packedAt(link.z+1));
   uint4 params=packedAt(link.z+2);
   if(params.x==64){
     t.rgb=lerp(t.rgb,tint.rgb*dot(t.rgb,float3(.3086,.6094,.082)),tint.a);
   }else{
   t.rgb=modulateValue(t.rgb,tint.rgb,tint.a,params.x&3);
   t.a=modulateValue(t.aaa,rm.xxx,rm.y,(params.x>>2)&3).x;
   metal=modulateValue(metal.xxx,rm.zzz,rm.w,params.x>>4).x;
   }
   link.z=params.y|(params.z<<16);link.w=asuint(f16tof32(params.w));
 }
 if(link.x&0x40000000){
   bool nativeBC4=(link.z>>31)!=0;link.z&=0x7fffffffu;
   float2 primaryA=a.xy,primaryB=b.xy,primaryC=c.xy;
   uint4 ua=packedAt(link.z),ub=packedAt(link.z+1),uc=packedAt(link.z+2);
   a.xy=asfloat(ua.xy|(ua.zw<<16));b.xy=asfloat(ub.xy|(ub.zw<<16));c.xy=asfloat(uc.xy|(uc.zw<<16));
   uint4 cd=packedAt(link.z+3);
   // Perspective quotient rule. DXR barycentrics divided by screen
   // barycentrics yield the three relative reciprocal depths at this hit.
   float2 e=b.zw-a.zw, f=c.zw-a.zw, d=pixel*float2(1,-1)-a.zw;
   float det=e.x*f.y-e.y*f.x;
   float3 q=1;
   if(abs(det)>1e-6){
     float2 h=float2(d.x*f.y-d.y*f.x,e.x*d.y-e.y*d.x)/det;
     float3 screen=float3(1-h.x-h.y,h);
     if(all(screen>1e-4) && all(bary>0) && bary.x+bary.y<1)
       q=float3(1-bary.x-bary.y,bary)/screen;
   }
   float4 unused;float ignored,detail;
   if(nativeBC4 && abs(det)>1e-6){
     float3 weights=float3(1-bary.x-bary.y,bary);
     float3 z=float3(vertices[id*3].z,vertices[id*3+1].z,vertices[id*3+2].z);
     float2 st=a.xy*weights.x+b.xy*weights.y+c.xy*weights.z;
     float3 ratio=dot(z,weights)/z;
     float2 da=(a.xy-st)*ratio.x;
     float2 u=(b.xy-st)*ratio.y-da, v=(c.xy-st)*ratio.z-da;
     detail=nativeDetail.SampleGrad(detailSampler,st,(u*f.y-v*e.y)/det,(v*e.x-u*f.x)/det).x;
     st=primaryA*weights.x+primaryB*weights.y+primaryC*weights.z;
     da=(primaryA-st)*ratio.x;
     u=(primaryB-st)*ratio.y-da;v=(primaryC-st)*ratio.z-da;
     t.a=nativeDetail.SampleGrad(detailSampler,st,(u*f.y-v*e.y)/det,(v*e.x-u*f.x)/det).y;
   }else if(!sampleLayer(a,b,c,bary,size,origin,unused,ignored,detail,true,false,15,q,false))return false;
   t.rgb=saturate(t.rgb*lerp(1,asfloat(cd.x|(cd.y<<16)),detail));
   t.a=saturate(t.a*asfloat(link.w)+detail*asfloat(cd.z|(cd.w<<16)));
   link.z=0x3c003c00;link.w=asuint(1.);
 }
 m.opacity=1;
 if(link.x&0x80000000){
  m.opacity=alpha;
  if(!(link.x&0x8000)&&!(link.w&0x80000000))link.w=asuint(f16tof32(link.w));
 }
 if(link.w&0x80000000){
  float4 paint=float4(uint4(link.z,link.z>>8,link.z>>16,link.z>>24)&255)/255.;
  t.rgb=lerp(t.rgb,paint.rgb*dot(t.rgb,float3(.3086,.6094,.082)),paint.a);
  link.z=0x3c003c00;
  link.w&=0x7fffffff;
 }
 m.diffuse=t.rgb*(1-metal)*f16tof32(link.z);
 m.f0=lerp(.04,t.rgb,metal)*f16tof32(link.z>>16);
 m.roughness=max(.001,t.a*asfloat(link.w));
 return true;
}



