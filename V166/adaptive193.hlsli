// One 8x8 group owns an aligned quadtree. The halo preserves the original
// corner filter across tile boundaries. Reject blocks touching depth breaks.
groupshared float tile193[100];
groupshared float inv193[81];
groupshared uint reject193[21];

uint choose193(uint2 px,float z){
 uint2 local=px&7;
 uint lane=local.y*8+local.x;
 if(lane<21)reject193[lane]=0;
 for(uint j=lane;j<100;j+=64){
  int2 xy=clamp(int2(px-local)+int2(j%10,j/10)-1,0,int2(3839,2159));
  tile193[j]=depth16(xy.y*W16+xy.x);
 }
 GroupMemoryBarrierWithGroupSync();
 for(uint c=lane;c<81;c+=64){
  uint a=(c/9)*10+c%9;
  float4 v=float4(tile193[a+11],tile193[a+10],tile193[a+1],tile193[a]);
  float lo=min(min(v.x,v.y),min(v.z,v.w)),hi=max(max(v.x,v.y),max(v.z,v.w));
  inv193[c]=(lo>0 && hi-lo<.015*lo)?4./(v.x+v.y+v.z+v.w):0;
 }
 GroupMemoryBarrierWithGroupSync();
 uint idx=local.y*9+local.x;
 float4 actual=float4(inv193[idx],inv193[idx+1],inv193[idx+9],inv193[idx+10]);
 uint nodes[3]={local.y/2*4+local.x/2,16+local.y/4*2+local.x/4,20};
 [unroll]for(uint k=0;k<3;k++){
  uint side=2u<<k;
  uint2 offset=local&(side-1);
  uint start=idx-offset.y*9-offset.x;
  float origin=inv193[start];
  float2 slope=(float2(inv193[start+side],inv193[start+9*side])-origin)/side;
  float4 predicted=origin+dot(slope,float2(offset))+float4(0,slope.x,slope.y,slope.x+slope.y);
  // Planes are affine in reciprocal camera depth. Bound the error on
  // all original vertices, with a tighter tolerance along shared edges.
  float4 u=offset.x+float4(0,1,0,1),v=offset.y+float4(0,0,1,1);
  float4 inside=saturate(min(min(u,v),min(side-u,side-v)));
  float4 limit=lerp(.0000005,.000002,inside);
  if(z==0 || any(actual<=0) || any(abs(predicted-actual)>actual*limit))
   InterlockedOr(reject193[nodes[k]],1);
 }
 GroupMemoryBarrierWithGroupSync();
 return !reject193[20]?3:(!reject193[nodes[1]]?2:(!reject193[nodes[0]]?1:0));
}
