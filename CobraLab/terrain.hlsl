Texture2D<float4> prior : register(t0);
Texture2D<float4> written : register(t1);
Texture2D<float4> finalGB : register(t2);
Texture2D<float3> scene : register(t3);
Texture2D<uint2> stencilMap : register(t4);
RWTexture2D<float4> layer : register(u0);

[numthreads(8,8,1)]
void terrain(uint2 p : SV_DispatchThreadID) {
    uint2 extent;layer.GetDimensions(extent.x,extent.y);
    if(any(p>=extent))return;
    float4 normal = written[p];
    float3 hdr = scene[p];
    bool mask = any(normal != prior[p]) && all(normal == finalGB[p])
        && stencilMap[p].y == 0 && all(isfinite(hdr));
    layer[p] = float4(hdr, mask ? 1 : 0);
}
