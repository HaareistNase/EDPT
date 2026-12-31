cbuffer ViewportSize : register(b3) { float2 viewportPixels; };
#include "light_layout.h"
StructuredBuffer<float4> rawLights:register(t5);
RWTexture2D<uint4> tableOut:register(u2);
cbuffer GridSize:register(b1){uint count;uint interior;uint approach;uint ambientEnabled;}
groupshared uint depthMask[LIGHT_LIMIT/32];
// Diffuse irradiance cache in the unused tail of the shared light texture.
// One thread per probe. Coarser levels retain the original light radii.
groupshared uint candidates[LIGHT_LIMIT/32];
groupshared uint density;
void gather(uint block,uint tid){
 uint level=block/PROBE_GROUPS;
 block%=PROBE_GROUPS;
 float scale=float(1u<<level);
 uint3 start=uint3(block%4,(block/4)%3,block/12)*uint3(8,8,4);
 uint3 cell=start+uint3(tid%8,(tid/8)%8,tid/64);
 uint id=level*PROBE_COUNT+cell.x+32*cell.y+768*cell.z;
 float3 x=(float3(cell)-float3(15.5,11.5,0))*(32*scale);
 float3 center=(float3(start)-float3(12,8,-1.5))*(32*scale);
 for(uint w=tid;w<LIGHT_LIMIT/32;w+=256)candidates[w]=0;
 if(tid==0)density=0;
 GroupMemoryBarrierWithGroupSync();
 for(uint j=tid;j<count;j+=256){
   float4 src=rawLights[2*(j+1)];
   float dist=length(src.xyz);
   if(dist<10 || src.w<=0)continue;
   if(dist<256)InterlockedAdd(density,uint(4096*(1-smoothstep(64,256,dist))));
   float3 gap=max(abs(src.xyz-center)-float3(112,112,48)*scale,0);
   float reach=3*clamp(src.w,32,192);
   if(dot(gap,gap)<reach*reach)InterlockedOr(candidates[j/32],1u<<(j%32));
 }
 GroupMemoryBarrierWithGroupSync();
 float3 energy=0;
 float surroundings=density/4096.;
 // Visit in stable source order, independent of wave scheduling.
 [loop]for(uint word=0;word<(count+31)/32 && density>4096;word++){
  uint mask=candidates[word];
  [loop]while(mask){
   uint k=word*32+firstbitlow(mask)+1;
   mask&=mask-1;
   float4 l=rawLights[2*k];
   float3 d=x-l.xyz;
   float r=clamp(l.w,32,192);
   float q=dot(d,d)/(r*r);
   if(q>=9)continue;
   float4 shape=rawLights[SHAPE_BASE+k];
   float fraction=1;
   if(shape.w==-2)fraction=.5;
   else if(shape.w!=-1 && any(shape.xyz))fraction=saturate(.5*(1-f16tof32(asuint(shape.w))));
   float kernel=(1-q/9)/(1+q);
   energy+=max(0,rawLights[2*k+1].xyz)*(fraction*kernel*kernel/(r*r));
  }
 }
 uint addr=36*68*120*2+PROBE_BASE+id;
 tableOut[uint2(addr%1024,addr/1024)]=asuint(float4(energy*(count?rawLights[PROFILE_BASE].x:0),surroundings));
}
[numthreads(16,16,1)]
void cluster(uint3 p:SV_DispatchThreadID,uint tid:SV_GroupIndex,uint3 groupId:SV_GroupID){
 float z=exp2(p.z*.5-3.75);
 // Conservatively cover the full logarithmic interval and tile footprint.
 float focal=count?rawLights[1].w:1870.615;
 // Fixed cluster count, scaled to the live aspect in 2160-high projection units.
 float aspectScale=(viewportPixels.x*9)/(viewportPixels.y*16);
 float3 ray=float3((float2(p.xy)*float2(32,-32)+float2(-1904,1064))*float2(aspectScale,1)/focal,1);
 float radius=z*26.94*max(1.0,aspectScale)/focal;

 for(uint w=tid;w<LIGHT_LIMIT/32;w+=256)depthMask[w]=0;
 GroupMemoryBarrierWithGroupSync();
 // Bound every clamped ray segment evaluated by the 16x16 group.
 // The box is expanded by the same tile radius as the fine test plus rounding slack.
 float2 first=(float2(groupId.xy*16)*float2(32,-32)+float2(-1904,1064))*float2(aspectScale,1)/focal;
 float2 last=(float2(groupId.xy*16+15)*float2(32,-32)+float2(-1904,1064))*float2(aspectScale,1)/focal;
 float2 lower=min(first,last),upper=max(first,last);
 float2 lo=min(lower*(z*.8408964),lower*(z*1.1892072));
 float2 hi=max(upper*(z*.8408964),upper*(z*1.1892072));
 float2 slack=0.001+0.00001*max(abs(lo),abs(hi));
 for(uint i=tid+1;i<=count;i+=256){
  float4 l=rawLights[i*2];
  if(abs(l.z-z)<l.w+z*.18921){
   float2 gap=max(lo-l.xy,l.xy-hi);
   if(any(gap>abs(l.w)+radius+slack))continue;
   InterlockedOr(depthMask[(i-1)/32],1u<<((i-1)%32));
  }
 }
 GroupMemoryBarrierWithGroupSync();
 uint block=(groupId.z*5+groupId.y)*8+groupId.x;
 if(block==0 && tid==0)tableOut[uint2(0,LIGHT_ROWS-1)]=uint4(interior,approach,0,0);
 if(ambientEnabled && interior && block<PROBE_GROUPS*PROBE_LEVELS)gather(block,tid);
 if(p.x>=120||p.y>=68)return;
 float invRay=rcp(dot(ray,ray));
 uint best[8];float scores[8];
 uint tubes[8];float tubeScores[8];
 [unroll]for(int h=0;h<8;h++){tubes[h]=0;tubeScores[h]=0;}
 [unroll]for(int k=0;k<8;k++){scores[k]=0;best[k]=0;}
 [loop] for(uint word=0;word<(count+31)/32;word++){
  uint bits=depthMask[word];
  [loop] while(bits){
  uint index=word*32+firstbitlow(bits)+1;bits&=bits-1;
  float4 source=rawLights[index*2];
  float nearZ=clamp(dot(source.xyz,ray)*invRay,z*.8408964,z*1.1892072);
  float3 delta=source.xyz-ray*nearZ;
  float d=max(0,length(delta)-radius);d*=d;
  if(d>=source.w*source.w)continue;
  float4 cone=rawLights[SHAPE_BASE+index];
  if(any(cone.xyz)&&cone.w!=-1&&cone.w!=-2){
   float outer=f16tof32(asuint(cone.w));
   // The closest point on the tile ray can lie outside a cone which
   // intersects either end of this logarithmic depth interval.
   float slope=dot(ray,cone.xyz);
   float limit=z*(slope>0?1.1892072:.8408964);
   float axial=dot(-delta,cone.xyz)+(limit-nearZ)*slope+radius;
   if(axial<outer*sqrt(d))continue;
  }
  float4 col=rawLights[index*2+1];
  // Keep the original ranking intact. A tube can pass close to the tile
  // even when its centre is hundreds of metres away.
  if((interior || approach) && cone.w==-1){
   float3 axis=cone.xyz;
   float3 off=source.xyz-ray*z;
   float3 closest=off-axis*clamp(dot(off,axis)/max(1e-8,dot(axis,axis)),-1.,1.);
   float lower=max(0,length(closest)-radius-z*.18921*length(ray));
   float reach=rawLights[PROFILE_BASE+index].w;
   if(lower<reach){
    float rank=max(col.x,max(col.y,col.z))/(dot(closest,closest)+.01);
    uint id=index;
    [unroll]for(int h=0;h<8;h++){
     bool insert=rank>tubeScores[h];
     uint old=tubes[h];float oldScore=tubeScores[h];
     tubes[h]=insert?id:old;tubeScores[h]=insert?rank:oldScore;
     id=insert?old:id;rank=insert?oldScore:rank;
    }
   }
  }
  float t=1-d/(source.w*source.w);
  float score=t*t*max(col.r,max(col.g,col.b))/(dot(delta,delta)+col.w*col.w+.01);
  [unroll]for(int n=0;n<8;n++){
   bool take=score>scores[n]||(score==scores[n]&&score>0&&index<best[n]);
   uint other=best[n];float prev=scores[n];
   best[n]=take?index:other;scores[n]=take?score:prev;
   index=take?other:index;score=take?prev:score;
  }
 }
 }
 uint a=((p.z*68+p.y)*120+p.x)*2;
 // High halves carry additional tube IDs. Never shade an emitter twice.
 [unroll]for(int h=0;h<8;h++){
  uint tube=tubes[h];
  [unroll]for(int k=0;k<8;k++)if((best[k]&65535)==tube)tube=0;
  best[h]|=tube<<16;
 }
 tableOut[uint2(a%1024,a/1024)]=uint4(best[0],best[1],best[2],best[3]);
 tableOut[uint2(a%1024+1,a/1024)]=uint4(best[4],best[5],best[6],best[7]);
 if(a/2<=count){
  uint spot=36*68*120*2+SHAPE_BASE+a/2;
  tableOut[uint2(spot%1024,spot/1024)]=asuint(rawLights[SHAPE_BASE+a/2]);
  spot+=LIGHT_SLOTS;
  tableOut[uint2(spot%1024,spot/1024)]=asuint(rawLights[PROFILE_BASE+a/2]);
 }
 if(a<=count*2){
  uint b=36*68*120*2+a;
  tableOut[uint2(b%1024,b/1024)]=count?asuint(rawLights[a]):0;
  tableOut[uint2(b%1024+1,b/1024)]=count?asuint(rawLights[a+1]):0;
 }
}



