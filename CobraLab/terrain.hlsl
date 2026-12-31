Texture2D<float4> prior : register(t0);
Texture2D<float4> written : register(t1);
Texture2D<float4> finalGB : register(t2);
Texture2D<float3> scene : register(t3);
Texture2D<uint2> stencilMap : register(t4);
RWTexture2D<float4> layer : register(u0);

[numthreads(8,8,1)]
void terrain(uint2 p : SV_DispatchThreadID) {
    uint2 extent;layer.GetDimensions(extent.x,extent.y);
    extent.y--;if(any(p>=extent))return;
    float4 normal = written[p];
    float3 hdr = scene[p];
    bool mask = any(normal != prior[p]) && all(normal == finalGB[p])
        && stencilMap[p].y == 0 && all(isfinite(hdr));
    layer[p] = float4(hdr, mask ? 1 : 0);
}

// Aggregate geometry and albedo only. DX12 evaluates the sun and receiver.
Texture2D<float4> soilBase : register(t5);
groupshared float4 groundSamples[256];
groupshared float3 groundNormals[256];
[numthreads(16,16,1)]
void groundLight(uint lane:SV_GroupIndex){
 uint2 size;soilBase.GetDimensions(size.x,size.y);
 float4 sum=0;float3 direction=0;
 [unroll]for(uint k=0;k<4;k++){
   uint j=lane+256*k;
   uint2 p=(uint2(j%32,j/32)*2+1)*size/64;
   float4 n=written[p];float2 q=4*n.yz-2;float d=dot(q,q);
   if(any(n!=prior[p])&&all(n==finalGB[p])&&stencilMap[p].y==0&&d<=4.012){
     sum+=float4(saturate(soilBase[p].rgb),1);
     direction+=float3(q*sqrt(saturate(1-d*.25)),d*.5-1);
   }
 }
 groundSamples[lane]=sum;groundNormals[lane]=direction;
 [unroll]for(uint stride=128;stride>0;stride>>=1){
   GroupMemoryBarrierWithGroupSync();
   if(lane<stride){
    groundSamples[lane]+=groundSamples[lane+stride];
    groundNormals[lane]+=groundNormals[lane+stride];
   }
 }
 if(lane==0){
   float4 total=groundSamples[0];
   layer[uint2(0,size.y)]=float4(total.rgb/max(1.,total.a),saturate(total.a/64.));
   layer[uint2(1,size.y)]=float4(groundNormals[0]/max(1.,total.a),0);
 }
}
