void trim151(float3 p,float3 face,float3 d,inout Mat m,inout float3 n){
 uint base=decoded.Load(4012);
 int3 c=int3(floor(p*8))+int3(72,8,80);
 if(!base||any(c<0)||any(c>=int3(144,40,128)))return;
 uint off=decoded.Load(base+32+4*((c.z*40+c.y)*144+c.x));
 if(!off)return;
 uint list=base+off,count=decoded.Load(list);
 [loop] for(uint j=0;j<count;j++){
  uint a=base+decoded.Load(list+4+j*4);
  float3 delta=p-asfloat(decoded.Load3(a));
  float4 N=asfloat(decoded.Load4(a+16));
  if(abs(dot(delta,N.xyz))>N.w||abs(dot(face,N.xyz))<.7)continue;
  float4 u=asfloat(decoded.Load4(a+32)),v=asfloat(decoded.Load4(a+48));
  float2 q=float2(dot(delta,u.xyz),dot(delta,v.xyz));
  if(any(q<0)||q.x+q.y>1)continue;
  float4 e=asfloat(decoded.Load4(a+64));
  float2 uv=float2(u.w,v.w)+q.x*e.xy+q.y*e.zw;
  uint4 A=decoded.Load4(base),B=decoded.Load4(base+16);
  A.x+=base;B.x+=base;
  float2 xy=sample108(A,uv).rg*2-1;
  float ao=sample108(B,uv).r;
  float3 gu=e.x*u.xyz+e.z*v.xyz,gv=e.y*u.xyz+e.w*v.xyz;
  float3 axis=cross(gv,face);
  if(dot(axis,axis)>1e-8 && abs(dot(gu,axis))>1e-7){
   float3 t=normalize(axis)*sign(dot(axis,gu));
   float3 b=cross(face,t)*sign(dot(cross(face,t),gv));
   float3 detail=normalize(n*sqrt(saturate(1-dot(xy,xy)))+t*xy.x+b*xy.y);
   if(dot(detail,d)<0&&dot(detail,face)>.05)n=detail;
  }
  m.diffuse*=ao;m.f0*=ao;
  return;
 }
}
