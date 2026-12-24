// Keep the old 31-pixel diagnostic stride. Only group totals leave the GPU.
RWByteAddressBuffer output167:register(u0);
groupshared uint totals[256];
[numthreads(256,1,1)]
void main(uint id:SV_DispatchThreadID,uint lane:SV_GroupIndex,uint3 group:SV_GroupID){
 uint i=id*31;
 uint tag=0;
 if(i<3840*2160)tag=output167.Load(4*i)>>24;
 totals[lane]=(tag==69)?65536:(tag&1);
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(uint step=128;step;step>>=1){
  if(lane<step)totals[lane]+=totals[lane+step];
  GroupMemoryBarrierWithGroupSync();
 }
 if(!lane)output167.Store(3840*2160*4+group.x*4,totals[0]);
}
