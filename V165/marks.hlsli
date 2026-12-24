void marks108(float3 p,float3 face,inout Mat m){
 uint base=decoded.Load(4004);
 int3 c=int3(floor(p*8))+int3(72,8,80);
 if(!base||any(c<0)||any(c>=int3(144,40,128)))return;
 uint off=decoded.Load(base+4*((c.z*40+c.y)*144+c.x));
 if(!off)return;
 uint list=base+off,count=decoded.Load(list),last=0;
 [loop] for(uint j=0;j<count;j++){
  uint a=base+decoded.Load(list+4+j*4);
  uint mat=base+decoded.Load(a+12);
  if(last==mat)continue;
  float3 delta=p-asfloat(decoded.Load3(a));
  float4 n=asfloat(decoded.Load4(a+16));
  if(abs(dot(delta,n.xyz))>n.w||abs(dot(face,n.xyz))<.55)continue;
  float4 u=asfloat(decoded.Load4(a+32)),v=asfloat(decoded.Load4(a+48));
  float2 q=float2(dot(delta,u.xyz),dot(delta,v.xyz));
  if(any(q<0)||q.x+q.y>1)continue;
  float4 e=asfloat(decoded.Load4(a+64));
  float2 uv=float2(u.w,v.w)+q.x*e.xy+q.y*e.zw;
  uint4 A=decoded.Load4(mat),B=decoded.Load4(mat+16);
  A.x+=base;B.x+=base;
  float2 mask=sample108(A,uv).rg;
  if(mask.g<=0)continue;
  float4 t=sample108(B,uv);
  float3 gain=asfloat(decoded.Load3(mat+32));
  m.diffuse=lerp(m.diffuse,t.rgb*(1-mask.r)*gain.x,mask.g);
  m.f0=lerp(m.f0,lerp(.04.xxx,t.rgb,mask.r)*gain.y,mask.g);
  m.r=lerp(m.r,max(.001,t.a*gain.z),mask.g);
  last=mat;
 }
}
