Texture2D<float3> scene : register(t0);
cbuffer Extent : register(b0) { float2 size; }
float4 fullscreen(uint i:SV_VertexID):SV_Position {
 return float4(i==1?3:-1,i==2?-3:1,0,1);
}
float luma(float3 c){return sqrt(max(0,dot(c,float3(.25,.65,.1))));}
float3 smoothEdges(float4 pos:SV_Position):SV_Target {
 int2 p=int2(pos.xy);
 float3 c=scene[p];
 if(any(p<1)||any(pos.xy>=size-1))return c;
 float3 n=scene[p+int2(0,-1)],s=scene[p+int2(0,1)];
 float3 w=scene[p+int2(-1,0)],e=scene[p+int2(1,0)];
 float m=luma(c);
 float4 ring=float4(luma(n),luma(s),luma(w),luma(e));
 float hi=max(m,max(max(ring.x,ring.y),max(ring.z,ring.w)));
 float4 d=abs(ring-m);
 float span=max(max(d.x,d.y),max(d.z,d.w));
 [branch] if(span<max(.015,.16*hi))return c;
 // Two adjacent contrasts indicate a staircase corner. Opposite
 // contrasts are more likely a narrow line or a star. Keep those intact.
 float4 edge=step(.55*span,d);
 float count=dot(edge,1);
 if(count!=2||edge.x*edge.y+edge.z*edge.w>0)return c;
 // Preserve isolated corners of narrow alternating patterns.
 if((dot(edge,ring)-2*m)*(dot(edge,ring)-2*m)<span*span)return c;
 float3 other=(edge.x*n+edge.y*s+edge.z*w+edge.w*e)/count;
 float strength=.26*smoothstep(.16,.45,span/max(hi,.001));
 // Blend in a perceptual domain to limit halos from HDR emitters.
 float3 color=lerp(sqrt(max(0,c)),sqrt(max(0,other)),strength);
 return all(isfinite(color))?color*color:c;
}
