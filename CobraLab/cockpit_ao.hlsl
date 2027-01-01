Texture2D<float> depthMap:register(t0);
Texture2D<uint2> stencilMap:register(t1);
StructuredBuffer<float4> cameraLights:register(t2);
cbuffer Extent:register(b0){float2 size;}
float3 viewPoint(int2 p,float focal){
    float z=.025/max(depthMap[p],1e-8);
    return float3((p+.5-size*.5)*float2(1,-1)*(z/focal),z);
}
bool cockpit(int2 p){
    return (stencilMap[p].y&0x90)==0x90;
}
float4 horizon(float4 position:SV_Position):SV_Target {
    int2 p=int2(position.xy);
    [branch] if(!cockpit(p))discard;
    float focal=cameraLights[1].w*(size.y/2160.);
    if(!(focal>0))discard;
    float3 P=viewPoint(p,focal);
    // Pick the continuous side of each derivative at panel edges.
    float3 l=P-viewPoint(p-int2(1,0),focal),r=viewPoint(p+int2(1,0),focal)-P;
    float3 t=P-viewPoint(p-int2(0,1),focal),b=viewPoint(p+int2(0,1),focal)-P;
    float3 n=cross(abs(l.z)<abs(r.z)?l:r,abs(t.z)<abs(b.z)?t:b);
    float n2=dot(n,n);
    if(!(n2>1e-20))discard;
    n*=rsqrt(n2);
    // Fixed directions avoid frame noise. Each spoke contributes only its
    // highest nearby horizon, with falloff to zero at eighteen centimetres.
    float radius=clamp(.18*focal/P.z,3,96);
    float sum=0;
    [unroll]for(int i=0;i<8;i++){
        float2 dir=float2(cos(i*.785398163),sin(i*.785398163));
        float peak=0;
        [unroll]for(int j=1;j<=4;j++){
            int2 q=p+int2(round(dir*(1+radius*(j*j/16.))));
            float3 delta=viewPoint(q,focal)-P;
            float d2=max(dot(delta,delta),1e-10);
            float e=saturate(dot(n,delta)*rsqrt(d2)-.08)*saturate(1-d2/(.18*.18));
            peak=max(peak,cockpit(q)?e:0);
        }
        sum+=peak;
    }
    return float4(0,0,0,1-min(.55,1.8*sum/(8+1.5*sum)));
}
