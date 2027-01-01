Texture2D<float4> prior : register(t0);
Texture2D<float4> written : register(t1);
Texture2D<float4> finalGB : register(t2);
Texture2D<float3> scene : register(t3);
// The final G-buffer determines visibility. Later effects may rewrite stencil.
RWTexture2D<float4> layer : register(u0);

// Retain only writes that survive the gap between terrain batches.
RWTexture2D<uint> history : register(u1);
Texture2D<uint> earlier : register(t5);
uint packedNormal(float4 v){
 uint4 q=uint4(round(v*float4(1023,1023,1023,3)));
 return q.x|(q.y<<10)|(q.z<<20)|(q.w<<30);
}
[numthreads(8,8,1)]
void retain(uint2 p:SV_DispatchThreadID){
 uint2 size;history.GetDimensions(size.x,size.y);
 if(any(p>=size))return;
 float4 n=written[p];
 uint bits=packedNormal(n);
 bool owned=any(n!=prior[p]) || (bits!=0 && history[p]==bits);
 history[p]=owned?bits:0;
}
bool visibleTerrain(uint2 p,float4 n){
 if(any(n!=finalGB[p]))return false;
 if(any(n!=prior[p]))return true;
 uint bits=packedNormal(n);
 return bits!=0 && earlier[p]==bits;
}

[numthreads(8,8,1)]
void terrain(uint2 p : SV_DispatchThreadID) {
    uint2 extent;layer.GetDimensions(extent.x,extent.y);
    extent.y--;if(any(p>=extent))return;
    float4 normal = written[p];
    float3 hdr = scene[p];
    bool mask = visibleTerrain(p,normal)
        && all(isfinite(hdr));
    layer[p] = float4(all(isfinite(hdr)) ? hdr : 0, mask ? 1 : 0);
}

// Accumulate visible terrain radiance before HUD and bloom.
groupshared float3 flux[256], moment[256];
Texture2D<float4> soilBase : register(t4);
groupshared float4 groundSamples[256];
groupshared float3 groundNormals[256];
[numthreads(16,16,1)]
void groundLight(uint lane:SV_GroupIndex){
 uint2 size;soilBase.GetDimensions(size.x,size.y);
 float4 sum=0;float3 direction=0;
 float3 energy=0,center=0;
 [unroll]for(uint k=0;k<4;k++){
   uint j=lane+256*k;
   uint2 p=(uint2(j%32,j/32)*2+1)*size/64;
   float4 n=written[p];float2 q=4*n.yz-2;float d=dot(q,q);
   if(visibleTerrain(p,n)&&d<=4.012){
     sum+=float4(saturate(soilBase[p].rgb),1);
     float3 rgb=scene[p];
     if(all(isfinite(rgb))){
       float2 xy=(float2(p)+.5-.5*float2(size))*float2(1,-1)/size.y;
       energy+=rgb;
       center+=float3(xy,1)*dot(rgb,float3(.2126,.7152,.0722));
     }
     direction+=float3(q*sqrt(saturate(1-d*.25)),d*.5-1);
   }
 }
 groundSamples[lane]=sum;groundNormals[lane]=direction;
 flux[lane]=energy;moment[lane]=center;
 [unroll]for(uint stride=128;stride>0;stride>>=1){
   GroupMemoryBarrierWithGroupSync();
   if(lane<stride){
    groundSamples[lane]+=groundSamples[lane+stride];
    groundNormals[lane]+=groundNormals[lane+stride];
    flux[lane]+=flux[lane+stride];moment[lane]+=moment[lane+stride];
   }
 }
 if(lane==0){
   float4 total=groundSamples[0];
   layer[uint2(0,size.y)]=float4(total.rgb/max(1.,total.a),saturate(total.a/64.));
   layer[uint2(1,size.y)]=float4(groundNormals[0]/max(1.,total.a),0);
   layer[uint2(2,size.y)]=float4(flux[0]/1024.,total.a/1024.);
   layer[uint2(3,size.y)]=float4(moment[0].xy/max(moment[0].z,1e-12),0,0);
 }
}
