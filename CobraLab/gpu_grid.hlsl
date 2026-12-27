StructuredBuffer<float4> rawLights:register(t5);
RWTexture2D<uint4> tableOut:register(u2);
cbuffer GridSize:register(b1){uint count;uint3 pad;}
groupshared uint ids[4096];
groupshared uint used;
[numthreads(16,16,1)]
void cluster(uint3 p:SV_DispatchThreadID,uint tid:SV_GroupIndex){
 float z=exp2(p.z*.5-3.75);
 // Conservatively cover the full logarithmic interval and tile footprint.
 float focal=count?rawLights[1].w:1870.615;
 float3 ray=float3((float2(p.xy)*float2(32,-32)+float2(-1904,1064))/focal,1);
 float radius=z*26.94/focal;

 if(!tid)used=0;
 GroupMemoryBarrierWithGroupSync();
 for(uint i=tid+1;i<=count;i+=256){
  float4 l=rawLights[i*2];
  if(abs(l.z-z)<l.w+z*.18921){
   uint slot;InterlockedAdd(used,1,slot);ids[slot]=i;
  }
 }
 GroupMemoryBarrierWithGroupSync();
 if(p.x>=120||p.y>=68)return;
 float invRay=rcp(dot(ray,ray));
 uint best[8];float scores[8];
 [unroll]for(int k=0;k<8;k++){scores[k]=0;best[k]=0;}
 for(uint j=0;j<used;j++){
  uint index=ids[j];
  float4 source=rawLights[index*2];
  float nearZ=clamp(dot(source.xyz,ray)*invRay,z*.8408964,z*1.1892072);
  float3 delta=source.xyz-ray*nearZ;
  float d=max(0,length(delta)-radius);d*=d;
  if(d>=source.w*source.w)continue;
  float4 cone=rawLights[8194+index];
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
  float t=1-d/(source.w*source.w);
  float score=t*t*max(col.r,max(col.g,col.b))/(dot(delta,delta)+col.w*col.w+.01);
  [unroll]for(int n=0;n<8;n++){
   bool take=score>scores[n]||(score==scores[n]&&score>0&&index<best[n]);
   uint other=best[n];float prev=scores[n];
   best[n]=take?index:other;scores[n]=take?score:prev;
   index=take?other:index;score=take?prev:score;
  }
 }
 uint a=((p.z*68+p.y)*120+p.x)*2;
 tableOut[uint2(a%1024,a/1024)]=uint4(best[0],best[1],best[2],best[3]);
 tableOut[uint2(a%1024+1,a/1024)]=uint4(best[4],best[5],best[6],best[7]);
 if(a/2<=count){
  uint spot=36*68*120*2+8194+a/2;
  tableOut[uint2(spot%1024,spot/1024)]=asuint(rawLights[8194+a/2]);
  spot+=4097;
  tableOut[uint2(spot%1024,spot/1024)]=asuint(rawLights[12291+a/2]);
 }
 if(a<=count*2){
  uint b=36*68*120*2+a;
  tableOut[uint2(b%1024,b/1024)]=count?asuint(rawLights[a]):0;
  tableOut[uint2(b%1024+1,b/1024)]=count?asuint(rawLights[a+1]):0;
 }
}


