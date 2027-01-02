Texture2D<float> depthMap:register(t0);
Texture2D<uint2> stencilMap:register(t1);
StructuredBuffer<float4> cameraLights:register(t2);
cbuffer Extent:register(b0){float2 size;}
float3 viewPoint(int2 p,float focal){
    float z=.025/max(depthMap[p],1e-8);
    return float3((p+.5-size*.5)*float2(1,-1)*(z/focal),z);
}
bool cockpit(int2 p){
#ifdef WIDE_AO
    return depthMap[p] > 0;
#else
    return (stencilMap[p].y&0x90)==0x90;
#endif
}
float4 horizon(float4 position:SV_Position,out float ridge:SV_Target1):SV_Target0 {
    ridge=0;
    float sides[4];
    int2 p=int2(position.xy);
    [branch] if(!cockpit(p))discard;
    float focal=cameraLights[1].w*(size.y/2160.);
    if(!(focal>0))discard;
    float3 P=viewPoint(p,focal);
    float fade=1;
#ifdef WIDE_AO
    [branch] if(P.z>=20)discard;
    fade=1-smoothstep(10,20,P.z);
#endif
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
#ifdef WIDE_AO
            // Retain the nearest and outermost samples beyond ten metres.
            [branch] if(P.z>10 && (j==2 || j==3))continue;
#endif
            int2 q=p+int2(round(dir*(1+radius*(j*j/16.))));
            float3 delta=viewPoint(q,focal)-P;
            float d2=max(dot(delta,delta),1e-10);
            // Opposing samples must both recede on the same local surface.
            if(j==1){
                float slope=cockpit(q)?delta.z*rsqrt(d2)*(1-smoothstep(.025,.045,sqrt(d2))):0;
                if(i<4)sides[i]=slope;
                else ridge=max(ridge,smoothstep(.12,.48,min(sides[i-4],slope)));
            }
            float e=saturate(dot(n,delta)*rsqrt(d2)-.08)*saturate(1-d2/(.18*.18));
            peak=max(peak,cockpit(q)?e:0);
        }
        sum+=peak;
    }
    float relief=1-.75*ridge;
    ridge*=fade;
    return float4(0,0,0,1-fade*relief*min(.55,1.8*sum/(8+1.5*sum)));
}
