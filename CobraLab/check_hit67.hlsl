RaytracingAccelerationStructure world:register(t0);
RWTexture2D<float4> image:register(u0);
[numthreads(8,8,1)]
void main(uint2 p:SV_DispatchThreadID){
 uint w,h;image.GetDimensions(w,h);
 if(p.x>=w||p.y>=h)return;
 float2 xy=(float2(p)+.37)/float2(w,h);
 RayDesc ray={float3(xy,0),.01,float3(0,0,1),50};
 RayQuery<RAY_FLAG_FORCE_NON_OPAQUE> hit;
 hit.TraceRayInline(world,0,255,ray);
 while(hit.Proceed()){
  if(hit.CandidatePrimitiveIndex()%13!=0)hit.CommitNonOpaqueTriangleHit();
 }
 uint id=hit.CommittedStatus()==COMMITTED_TRIANGLE_HIT?hit.CommittedPrimitiveIndex()+1:0;
 // Encode full primitive ID into exactly representable R11G11B10 channels.
 image[p]=float4(f16tof32(0x400+((id&511)<<4)),f16tof32(0x400+(((id>>9)&511)<<4)),f16tof32(0x400+((id>>18)<<5)),1);
}
