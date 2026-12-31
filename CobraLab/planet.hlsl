Texture2D<float3> prior : register(t0);
Texture2D<float3> current : register(t1);
Texture2D<uint2> stencilMap : register(t2);
RWTexture2D<float4> planetOut : register(u0);

// The game's two non-additive passes have already applied their blend factors.
// A half float represents every finite R11/G11/B10 channel exactly.
[numthreads(8,8,1)]
void extractPlanet(uint2 p : SV_DispatchThreadID) {
    uint2 extent;planetOut.GetDimensions(extent.x,extent.y);
    extent.y--;if(any(p>=extent))return;
    float3 hdr = current[p];
    uint s = stencilMap[p].y;
    // Surface stencil 0x10 survives the cloud pass, which may set bit 0x04.
    // Outside the solid disk take only pixels changed by the two native passes.
    bool covered = (s == 16 || s == 20 || ((s == 0 || s == 4) && any(hdr != prior[p])));
    planetOut[p] = float4(hdr, covered && all(isfinite(hdr)) ? 1 : 0);
}
