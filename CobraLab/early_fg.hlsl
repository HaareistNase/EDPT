Texture2D<float3> scene:register(t0);
Texture2D<float4> midpoint:register(t1);
Texture2D<float4> original:register(t2);
Texture2D<float4> reference:register(t3);
RWTexture2D<float4> result:register(u0);

// Bounded scene encoding. Keep HUD and game tone mapping outside NGX.
float3 encodeScene(float3 c){
 c=all(isfinite(c))?max(0,c):0;
 return sqrt(c/(1+c));
}
[numthreads(8,8,1)]
void encode(uint2 p:SV_DispatchThreadID){
 uint2 size;result.GetDimensions(size.x,size.y);if(any(p>=size))return;
 result[p]=float4(encodeScene(scene[p]),1);
}
[numthreads(8,8,1)]
void restore(uint2 p:SV_DispatchThreadID){
 uint2 size;result.GetDimensions(size.x,size.y);if(any(p>=size))return;
 float4 real=original[p];
 float3 baseline=reference[p].rgb;
 float3 full=encodeScene(scene[p]);
 // Anything added between DXR and Bloom stays at the game's exact position.
 if(any(abs(full-baseline)>.51/255.0)){result[p]=real;return;}
 float3 delta=midpoint[p].rgb-baseline;
 // Transfer the change, retaining the actual display-space exposure and bloom.
 float3 gain=clamp((real.rgb+.04)/(baseline+.04),.35,2);
 result[p]=float4(saturate(real.rgb+gain*delta),real.a);
}
