// Private V92 storage at byte 20000, after the V91 profile table.
float transmission(float3 p,float3 d,float distance){
 // Opaque hits terminate immediately. A panel candidate still resolves
 // ordered transparency through segment() inside shadow168.
 return shadow168(p,d,.00005,distance);
}
float3 localLighting(float3 p,float3 n,float3 face,float3 v,Mat m){
 float3 sum=0;
 uint count=decoded.Load(20000);
 [loop] for(uint i=0;i<count;i++){
  uint a=20064+32*i;
  float4 pr=asfloat(decoded.Load4(a)),color=asfloat(decoded.Load4(a+16));
  if(!any(color.rgb) || (i>=6 && i<8 && sunDir.w<=0))continue;
  float3 toLight=pr.xyz-p;
  float d2=dot(toLight,toLight);
  if(d2>=pr.w*pr.w||d2<1e-8)continue;
  float dist=sqrt(d2);
  float3 l=toLight/dist;
  if(dot(n,l)<=0||dot(face,l)<=0)continue;
  float beam=asfloat(decoded.Load(20600+4*i));
  float cone=beam==0?1:smoothstep(.35,.9,l.y)*saturate(1.6*l.y);
  if(cone<=0)continue;
  float fade=saturate(1-d2/(pr.w*pr.w));
  float tr=(opts()&2097152)?1:transmission(p+face*.0001,l,max(.00006,dist-.0002));
  Mat soft=m;
  soft.r=max(m.r,sqrt(color.w/(dist+color.w)));
  sum+=(i>=6&&i<8?saturate(sunDir.w):1)*cone*tr*fade*fade*color.rgb*brdf(soft,n,v,l)/(d2+color.w*color.w);
 }
 return sum;
}
float3 envPixel(uint base,int2 xy,int2 size){
 int2 p=clamp(xy,0,size-1);
 return asfloat(decoded.Load3(base+12*(p.x+p.y*size.x)));
}
float3 envLevel(uint level,float2 uv){
 uint3 m=decoded.Load3(20016+level*12);
 int2 dim=int2(m.yz);
 float2 p=uv*dim-.5,q=frac(p);
 int2 a=int2(floor(p));
 return lerp(lerp(envPixel(m.x,a,dim),envPixel(m.x,a+int2(1,0),dim),q.x),
             lerp(envPixel(m.x,a+int2(0,1),dim),envPixel(m.x,a+1,dim),q.x),q.y);
}
float3 radianceAt(float3 d,float roughness){
 float3 avg=asfloat(decoded.Load3(20004));
 float3 li=avg*(.045+.15*saturate(d.y+.5));
 if(d.z>.001){
  float2 uv=.5+float2(.48713929,-.8660254)*d.xy/d.z;
  float2 border=min(uv,1-uv);
  if(min(border.x,border.y)>0){
   float lod=3*saturate(roughness);
   uint k=min(2u,(uint)lod);
   float3 radiance=lerp(envLevel(k,uv),envLevel(k+1,uv),lod-k);
   li=lerp(li,radiance,saturate(12*min(border.x,border.y)));
  }
 }
 float alignment=saturate(dot(normalize(sunDir.xyz),d));
 float3 sky=.003*float3(.70,.80,1.1)+sunRGB.rgb*sunRGB.w*(.001+.007*alignment*alignment);
 // Broad stellar halo only. The direct BRDF already handles the bright disc.
 sky+=sunRGB.rgb*sunRGB.w*.07*pow(alignment,24);
 return lerp(sky,li,saturate(sunDir.w));
}
float3 environment(float3 p,float3 n,float3 face,float3 v,Mat m){
 float3 d=reflect(-v,n);
 if(dot(face,d)<=0)return 0;
 float tr=transmission(p+face*.0001,d,span*6);
 if(tr<=0)return 0;
 float3 li=radianceAt(d,m.r);
 float nv=saturate(dot(n,v));
 float3 fresnel=m.f0+(max(1-m.r,m.f0)-m.f0)*pow(1-nv,5);
 return tr*li*fresnel*(1-.5*m.r*m.r);
}
