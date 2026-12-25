#ifndef EDPT_SCALE
#define EDPT_SCALE 1
#endif
RaytracingAccelerationStructure scene:register(t0);
ByteAddressBuffer vertices:register(t1), decoded:register(t2);
RWByteAddressBuffer pixels:register(u0);
cbuffer Camera:register(b0){float3 center;float span;uint mode,externalCamera,infiniteFar,padding; float4 ax,ay,nearH,farH,sunDir,sunRGB,fx,oldX,oldY,oldNear,oldFar;}
struct Mat {uint rid;float3 diffuse,f0;float r;float2 xy,extra;float alpha;float3 E,incident;};

float4 fetch(uint4 m,int2 p){
 int2 dim=int2(m.yz);uint2 a=(p+dim)%dim;
 uint t=decoded.Load(m.x+4*(a.y*m.y+a.x));
 float4 v=float4(t&255,(t>>8)&255,(t>>16)&255,t>>24)/255.;
 if(m.w)v.rgb=lerp(v.rgb/12.92,pow((v.rgb+.055)/1.055,2.4),step(.04045,v.rgb));
 return v;
}
float4 sample108(uint4 m,float2 uv){
 float2 p=frac(uv)*float2(m.yz)-.5,f=frac(p);
 int2 a=int2(floor(p));
 return lerp(lerp(fetch(m,a),fetch(m,a+int2(1,0)),f.x),
             lerp(fetch(m,a+int2(0,1)),fetch(m,a+1),f.x),f.y);
}
float4 sampleMap(uint table,uint slot,float2 uv){
 uint4 m=decoded.Load4(table+16+slot*16);
 return sample108(m,uv);
}
#include "marks.hlsli"
#include "trim.hlsli"
#include "calibrate.hlsli"
// Project local DXR hits into the V147 material capture, never the lit frame.
float3 unpack150(uint c){return float3(c&255,(c>>8)&255,(c>>16)&255)/255.;}
#include "world.hlsli"
bool material150(float3 p,float3 face,float3 d,inout Mat m,inout float3 n){
 uint addr=decoded.Load(4008);
 float4 cam=asfloat(decoded.Load4(addr));
 float3x3 R=float3x3(asfloat(decoded.Load3(addr+16)),asfloat(decoded.Load3(addr+32)),asfloat(decoded.Load3(addr+48)));
 float3 v=mul(R,p-cam.xyz);
 if(v.z<=.025||v.z>=9)return false;
 float2 xy=float2(1920,1080)+float2(v.x,-v.y)*cam.w/v.z;
 if(any(xy<0)||any(xy>=float2(3840,2160)))return false;
 uint4 a=decoded.Load4(addr+64+16*(uint(xy.x)+3840*uint(xy.y)));
 if(!isfinite(asfloat(a.w))||abs(asfloat(a.w)*v.z/.025-1)>.003)return false;
 if(((a.y|a.z)&0xffffff)==0)return false;
 float2 u=float2((a.x>>10)&1023,(a.x>>20)&1023)/1023.-.5;
 float r=dot(u,u);
 float3 mapped=normalize(mul(float3(u*sqrt(max(0,16-64*r)),8*r-1),R));
 if(dot(mapped,face)<.35||dot(mapped,d)>=0)return false;
 // Reduce confidence in captured material parameters at the frustum edge.
 float2 border=min(xy,float2(3840,2160)-xy);
 float confidence=smoothstep(0,128,min(border.x,border.y));
 m.diffuse=lerp(m.diffuse,unpack150(a.y),confidence);
 m.f0=lerp(m.f0,unpack150(a.z),confidence);
 m.r=lerp(m.r,max(.025,(a.x&1023)/1023.),confidence);
 n=normalize(lerp(n,mapped,confidence));
 return true;
}
float2 pairUV(uint3 at,float3 w){
 return w.x*asfloat(decoded.Load2(at.x))+w.y*asfloat(decoded.Load2(at.y))+w.z*asfloat(decoded.Load2(at.z));
}
Mat evaluate(uint table,float2 uv,float2 detail,float2 mask,bool coarse199=false){
 Mat m=(Mat)0;m.alpha=1;m.rid=decoded.Load(table+4);
 uint kind=decoded.Load(table);
 float4 t=sampleMap(table,2,uv);
 if(kind==4){
   m.alpha=sampleMap(table,3,uv).g;
   uint word=decoded.Load(table+12);
   float3 color=(word&0x80000000u)?float3(word&255,(word>>8)&255,(word>>16)&255)/255.:t.rgb;
   m.E=color*(500*asfloat(decoded.Load(table+192)))*m.alpha;
   return m;
 }
 if(kind==1){
   float metal=sampleMap(table,0,uv).r;
   float4 gains=asfloat(decoded.Load4(table+240));
   if(gains.w>0){
     float2 duv=gains.w==1?uv:detail;
     float scalar=sampleMap(table,3,duv).r;
     t.a=saturate(t.a*gains.x+scalar*gains.y);
     t.rgb=saturate(lerp(t.rgb,t.rgb*gains.z,scalar));
     if(!coarse199)m.extra=sampleMap(table,4,duv).rg*2.007874-.999985;
   }
   m.diffuse=t.rgb*(1-metal);m.f0=lerp(.04,t.rgb,metal);
   m.r=max(.001,t.a);
   if(!coarse199)m.xy=sampleMap(table,1,uv).rg;
 }else if(kind==2){
   float4 d=sampleMap(table,1,detail);
   float q=saturate(saturate(d.r*.422317207)*sampleMap(table,0,uv).r);
   m.f0=lerp(saturate(t.rgb*(4-3*d.b)),.04,q);
   m.r=max(.001,lerp(saturate(t.a+.5*(d.b-.5)),.9,q));
   if(!coarse199)m.xy=sampleMap(table,3,uv).rg;
 }else{
   float4 d=sampleMap(table,9,detail),alt=sampleMap(table,4,uv);
   float2 b=sampleMap(table,3,uv).ga;
   float3 bits=step(.5,sampleMap(table,5,mask).rgb);
   uint layer=bits.r?1:(bits.g?2:(bits.b?3:0));
   float4 L=asfloat(decoded.Load4(table+176+layer*16));
   float h=saturate(d.g+(2*t.g-1)*.053);
   float k=saturate((h+.0265-.858262062)/.053);
   if(2*k>.000020 && 2*k<=1.999980)alt.rgb=.04;
   float3 B=saturate(lerp(L.rgb*b.x*(1+1.65*(d.b-1)),alt.rgb,k));
   float R=saturate(lerp(1-(1-L.a)*(1-b.y)-.55*(d.b-.5),alt.a,k));
   float q=saturate(saturate(d.r*.422317207)*t.r);
   m.diffuse=lerp(B*(1-k),float3(.031446539,.02913644,.027491),q);
   m.f0=lerp(lerp(.04,B,k),.04,q);
   m.r=max(.001,lerp(R,.9,q));
   if(!coarse199)m.xy=sampleMap(table,1,detail).rg;
 }
 m.xy=m.xy*2.007874-.999985;
 return m;
}
float3 texel(uint4 m,int2 xy,bool srgb){
 int2 size=int2(m.yz);
 uint2 wrap=uint2((xy+size)%size);
 uint v=decoded.Load(m.x+4*(wrap.y*m.y+wrap.x));
 float3 c=float3(v&255,(v>>8)&255,(v>>16)&255)/255.;
 if(!srgb)return c;
 return lerp(c/12.92,pow((c+.055)/1.055,2.4),step(.04045,c));
}
float3 emission(uint instance,uint3 at,float2 b){
 if(fx.x<=0)return 0;
 uint table=36864+32*instance;
 uint4 m=decoded.Load4(table);
 if(m.x==0)return 0;
 uint layer=(m.w==3 && fx.z>=0)?uint(fx.z):decoded.Load(table+28);
 if(layer>=m.w)return 0;
 m.x+=layer*4*m.y*m.z;
 float3 factor=asfloat(decoded.Load3(table+16))*fx.x;
 at+=36;
 float2 uv=(1-b.x-b.y)*asfloat(decoded.Load2(at.x))+b.x*asfloat(decoded.Load2(at.y))+b.y*asfloat(decoded.Load2(at.z));
 float2 pos=frac(uv)*float2(m.yz)-.5;
 int2 a=int2(floor(pos));float2 f=frac(pos);
 bool srgb=true;

 return factor*lerp(lerp(texel(m,a,srgb),texel(m,a+int2(1,0),srgb),f.x),
 lerp(texel(m,a+int2(0,1),srgb),texel(m,a+1,srgb),f.x),f.y);
}
// Private worker option in spare fx.w. No external scene ABI change.
uint opts(){return (uint)fx.w;}
// Project a visible display hit into the current frame's HDR emission plane.
// Secondary rays sample the same display surface, including in reflections.
float3 instrument166(float3 p){
 float3 a=abs(p);
 if(!(mode&256)||any(a<=float3(3.12,.54,4.63))||any(a>=float3(3.51,.79,4.85)))return 0;
 float3 rel=p-(nearH.xyz-farH.xyz)/nearH.w;
 float z=dot(rel,farH.xyz);
 if(z<=.001)return 0;
 float2 clip=float2(dot(ax.xyz,rel)/dot(ax.xyz,ax.xyz),dot(ay.xyz,rel)/dot(ay.xyz,ay.xyz))/z;
 float2 uv=clip*float2(.5,-.5)+.5;
 if(any(uv<0)||any(uv>=1))return 0;
 uint2 px=uint2(uv*float2(3840,2160));
 uint i=px.y*3840+px.x;
 float depth=depth16(i);
 if(depth>0 && depth+.035<z)return 0;
 return unpack165(surface16.Load(3840*2160*24+i*4));
}
float3 radianceAt(float3 d,float roughness);
// Directional background from the current HDR capture. Never project a
// foreground surface as sky. Use the environment probe outside the frustum.
// Secondary paths see a finite footprint. Reject isolated HDR peaks without
// changing visible stars, direct solar lighting or broad planetary highlights.
float3 reflectedSky174(int2 px,float3 center,float rough){
 float peak=max(center.r,max(center.g,center.b));
 if(peak<=.012 || sunDir.w>=1)return center;
 int radius=rough>.25?4:2;
 float support=0,valid=0;
 [unroll]for(int j=0;j<4;j++){
  int2 tap=px+int2(j==0?radius:j==1?-radius:0,j==2?radius:j==3?-radius:0);
  if(any(tap<0)||any(tap>=int2(3840,2160)))continue;
  uint at=tap.y*3840+tap.x;
  if(depth16(at)!=0)continue;
  float3 c=unpack165(surface16.Load(3840*2160*24+at*4));
  support+=saturate(4*max(c.r,max(c.g,c.b))/peak);
  valid+=1;
 }
 float isolated=1-smoothstep(.15,.75,support/max(1.,valid));
 return lerp(center,center*(.012/peak),isolated*(1-saturate(sunDir.w)));
}
float3 sky166C(float3 d,float rough,bool secondary){
 float z=dot(d,farH.xyz);
 if((mode&256) && z>.00001){
  float2 uv=.5+float2(.5,-.5)*float2(dot(d,ax.xyz)/dot(ax.xyz,ax.xyz),dot(d,ay.xyz)/dot(ay.xyz,ay.xyz))/z;
  if(all(uv>=0)&&all(uv<1)){
   uint2 px=uint2(uv*float2(3840,2160));
   uint i=px.y*3840+px.x;
   if(depth16(i)==0){
    float3 c=unpack165(surface16.Load(3840*2160*24+i*4));
    if(secondary)return reflectedSky174(int2(px),c,rough);
    return c;
   }
  }
 }
 return radianceAt(d,rough);
}
bool segment(float3 o,float3 d,float startT,float endT,out float3 p,out float3 n,out uint id,out float3 face,out Mat m,out float3 glow,bool shading,out float trans,bool coarse199=false){
 m=(Mat)0;glow=0;trans=1;p=n=face=0;id=0;
 [loop] for(uint depth=0;depth<8 && startT<endT;depth++){
  RayDesc ray={o,startT,d,endT};
  RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
  q.TraceRayInline(scene,0,255,ray);
  while(q.Proceed()){}
  if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)return false;
  uint inst=q.CommittedInstanceIndex(),table=4096+256*inst;
  if(inst>=33){
   if(!shading)return true;
   float3 emission16;
   hit16(q.CommittedPrimitiveIndex()+2*q.CommittedInstanceID(),o+q.CommittedRayT()*d,d,m,n,face,emission16);
   p=o+q.CommittedRayT()*d;glow+=trans*max(emission16,instrument166(p));id=1;return true;
  }
  bool panel=decoded.Load(table)==4;
  if(!shading&&!panel)return true;
  uint base=q.CommittedInstanceID()*4;
  uint3 ids=vertices.Load3(base+8+12*vertices.Load(base)+q.CommittedPrimitiveIndex()*12);
  uint3 at=decoded.Load(4*inst)+ids*60;
  float2 b=q.CommittedTriangleBarycentrics();float3 w=float3(1-b.x-b.y,b);
  m=evaluate(table,pairUV(at+36,w),pairUV(at+44,w),pairUV(at+52,w),coarse199);
  if(panel){
   glow+=trans*m.E;trans*=1-m.alpha;
   startT=q.CommittedRayT()+.00001;
   if(trans<=0)return false;
   continue;
  }
  glow+=trans*max(emission(inst,at,b),instrument166(o+q.CommittedRayT()*d));
  id=9;p=o+q.CommittedRayT()*d;
  uint3 ix=ids*12+base+8;
  float3 a=asfloat(vertices.Load3(ix.x));
  face=normalize(cross(asfloat(vertices.Load3(ix.y))-a,asfloat(vertices.Load3(ix.z))-a));
  if(dot(face,d)>0)face=-face;
  n=face;
  // Preserve all primary/glossy maps. Later diffuse rays use the oriented
  // geometric normal and keep the original albedo, opacity and radiance.
  if(coarse199)return true;
  float3 N=w.x*asfloat(decoded.Load3(at.x+12))+w.y*asfloat(decoded.Load3(at.y+12))+w.z*asfloat(decoded.Load3(at.z+12));
  float3 T=w.x*asfloat(decoded.Load3(at.x+24))+w.y*asfloat(decoded.Load3(at.y+24))+w.z*asfloat(decoded.Load3(at.z+24));
  if(dot(N,N)>1e-8){
   N=normalize(N); T-=N*dot(T,N); T*=rsqrt(max(dot(T,T),1e-10));
   float signT=asfloat(decoded.Load(decoded.Load(table+8)+4*ids.x));
   N=N*sqrt(saturate(1-dot(m.xy,m.xy)))+T*m.xy.x+signT*cross(N,T)*m.xy.y;
   if(dot(N,N)>1e-8 && any(m.extra!=0)){
    N=normalize(N); T-=N*dot(T,N); T*=rsqrt(max(dot(T,T),1e-10));
    N=N*sqrt(saturate(1-dot(m.extra,m.extra)))+T*m.extra.x+signT*cross(N,T)*m.extra.y;
   }
   if(dot(N,N)>1e-8){
    N=normalize(N);if(dot(N,face)<0)N=-N;
    if(dot(N,face)>.05&&dot(N,d)<0){n=N;id|=2;}
   }
  }
  calibrate152(m);
  if(!material150(p,face,d,m,n)){
   trim151(p,face,d,m,n);
   marks108(p,face,m);
  }
  return true;
 }
 return false;
}
// A shadow ray only needs proof of occlusion. Resolve a transparent
// candidate in depth order with the original material evaluation.
float shadow168(float3 o,float3 d,float startT,float endT){
 if(startT>=endT)return 1;
 RayDesc ray={o,startT,d,endT};
 RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
 query.TraceRayInline(scene,0,255,ray);
 while(query.Proceed()){}
 if(query.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)return 1;
 uint inst=query.CommittedInstanceIndex();
 if(inst>=33 || decoded.Load(4096+256*inst)!=4)return 0;
 float3 p,n,face,glow;uint id;Mat m;float tr;
 return segment(o,d,startT,endT,p,n,id,face,m,glow,false,tr)?0:tr;
}
float visibility(float3 o,float3 d){
 return shadow168(o,d,.00005,span*6);
}
float3 diffuseBounce(float3 p,float3 n,float3 face,uint seed,inout uint flags){
 uint h=seed*747796405u+2891336453u;
 h=((h>>((h>>28u)+4u))^h)*277803737u;
 h=(h>>22u)^h;
 float a=(h&65535)*.00009587379924;
 float r=((h>>16)+.5)/65536.;
 float3 t=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
 float3 d=sqrt(r)*(cos(a)*t+sin(a)*cross(n,t))+sqrt(1-r)*n;
 if(dot(d,face)<=0)return 0;
 float3 x,y,f,e;Mat m;float tr;uint j;
 if(!segment(p+.0001*face,d,.00005,span*6,x,y,j,f,m,e,true,tr))return e;
 flags|=32;
 if(any(e>0))flags|=64;
 float3 l=normalize(sunDir.xyz),tmp,tmp2;
 float v=dot(l,f)>0?saturate(dot(l,y)):0;
 if(v>0)v*=visibility(x+f*.0001,l);
 return e+tr*m.diffuse*(.09+.35*v*sunRGB.rgb*sunRGB.w);
}
float3 schlick(float3 f0,float x){return f0+(1-f0)*pow(1-saturate(x),5);}
float g1(float nv,float a2){return 2*nv/max(nv+sqrt(a2+(1-a2)*nv*nv),1e-6);}
float3 brdf(Mat m,float3 n,float3 v,float3 l){
 float nl=saturate(dot(n,l)),nv=max(dot(n,v),.0001);
 if(nl<=0)return 0;
 float3 h=normalize(v+l);
 float nh=saturate(dot(n,h)),a2=pow(max(.025,m.r),4);
 float f=nh*nh*(a2-1)+1;
 // Finite angular source for direct illumination; avoid isolated point glints.
 a2=max(a2,.00012);
 f=nh*nh*(a2-1)+1;
 float D=a2/(3.14159265*max(f*f,1e-14));
 float3 F=schlick(m.f0,dot(v,h));
 return ((1-F)*m.diffuse/3.14159265+D*g1(nv,a2)*g1(nl,a2)*F/(4*nv*nl))*nl;
}
#ifdef SINGLE172
// Equal-area quadrature over the apparent sun, including per-sample occlusion.
float3 sunDisc175(Mat m,float3 n,float3 v,float3 face,float3 axis,float3 tangent,float radius,float3 origin){
 float3 bitangent=cross(axis,tangent);
 float3 sum=0;
 [loop]for(uint k=0;k<12;k++){
  float angle=float(k)*2.39996323;
  float2 offset=float2(cos(angle),sin(angle))*sqrt((k+.5)/12.);
  float3 l=normalize(axis+radius*(offset.x*tangent+offset.y*bitangent));
  if(dot(l,face)>0 && dot(l,n)>0)sum+=visibility(origin,l)*brdf(m,n,v,l);
 }
 return sum/12;
}
#endif
#include "lighting.hlsli"
float3 glossy(float3 p,float3 n,float3 f,float3 v,Mat m,uint seed,inout uint flags){
 uint k=seed*747796405u+12345u;
 k=((k>>((k>>28u)+4u))^k)*277803737u;k^=k>>22;
 float u=((k>>16)+.5)/65536.,phi=(k&65535)*.00009587379924;
 float a2=pow(max(.025,m.r),4),z=sqrt((1-u)/(1+(a2-1)*u));
 float3 t=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
 float3 h=z*n+sqrt(saturate(1-z*z))*(cos(phi)*t+sin(phi)*cross(n,t));
 float3 d=reflect(-v,h);
 float nl=dot(n,d),nv=max(.0001,dot(n,v)),vh=dot(v,h);
 if(nl<=0||vh<=0||dot(f,d)<=0)return 0;
 float3 x,y,face,e;Mat b;float tr;uint j;
 if(!segment(p+f*.0001,d,.00005,span*6,x,y,j,face,b,e,true,tr))return e;
 if(opts()&262144)flags|=128; // test-only counter, never enabled in live output
 float3 l=normalize(sunDir.xyz),a,c;
 float3 li=e+tr*.09*b.diffuse;
 if(opts()&524288)li+=tr*localLighting(x,y,face,-d,b);
 if(dot(face,l)>0&&dot(y,l)>0)
   li+=tr*visibility(x+face*.0001,l)*brdf(b,y,-d,l)*sunRGB.rgb*sunRGB.w;
 return li*schlick(m.f0,vh)*g1(nv,a2)*g1(nl,a2)*vh/max(z*nv,1e-6);
}

// Local preview only. Six signed axis lobes in ship space.
float3 hangar(uint addr,float3 n){
 float3 light=0;
 [unroll] for(uint j=0;j<3;j++){
   uint k=2*j+(n[j]<0?1:0);
   light+=n[j]*n[j]*asfloat(decoded.Load3(addr+16+12*k));
 }
 // The fitted profile describes indoor fill; in flight retain instrument spill.
 float3 daylight=sunRGB.rgb*sunRGB.w;
 float3 indirectSky=.013*float3(.75,.85,1.1)+.022*daylight*(.5+.5*dot(n,normalize(sunDir.xyz)));
 return lerp(.24*light+indirectSky,light,saturate(sunDir.w));
}
static float specDistance=0;
// One stochastic continuation per pixel and frame. No recursive shader calls.
uint hash93(uint x){
 x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
float rand93(inout uint state){
 state+=0x9e3779b9u;
 return ((hash93(state)>>9)+.5)/8388608.;
}
float high93(float3 a){return max(a.x,max(a.y,a.z));}
// Only attenuate the fitted ambient term. Direct and bounce paths trace visibility.
float contact98(float3 p,float3 n,float3 face,inout uint rng){
 float u=rand93(rng),phi=6.283185307*rand93(rng);
 float3 t=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
 float3 d=n*sqrt(1-u)+sqrt(u)*(t*cos(phi)+cross(n,t)*sin(phi));
 if(dot(face,d)<=0)return 1;
 return .70+.30*transmission(p+face*.0002,d,.035+.125*rand93(rng));
}
#include "station166.hlsli"
float3 path93(float3 p,float3 n,float3 face,float3 v,Mat m,uint depth,inout uint rng,inout uint flags){
#if OMIT202 == 6
 return 0;
#endif
 float3 sum=0,weight=1;
 [loop] for(uint j=0;j<depth;j++){
   float nv=max(.0001,dot(n,v));
   float3 F=schlick(m.f0,nv);
   float spec=high93(F),diff=high93((1-F)*m.diffuse);
   float prob=diff<=1e-6?1:clamp(spec/(diff+spec),.08,.92);
   bool glossyLobe=rand93(rng)<prob;
#if OMIT202 == 4
   if(!j && !glossyLobe)break;
#elif OMIT202 == 5
   if(!j && glossyLobe)break;
#endif
   float u=rand93(rng),phi=6.283185307*rand93(rng);
   float3 t=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
   float3 r=t*cos(phi)+cross(n,t)*sin(phi);
   float3 d;
   if(glossyLobe){
     float a2=pow(max(.025,m.r),4);
     // Isotropic GGX visible normals by sampling the stretched spherical cap.
     float alpha=sqrt(a2);
     float3 vhView=normalize(n*nv+alpha*(v-n*dot(n,v)));
     float z=1-u*(1+saturate(dot(vhView,n)));
     float3 cap=vhView+n*z+r*sqrt(saturate(1-z*z));
     float3 h=normalize(alpha*cap+(1-alpha)*max(0,dot(cap,n))*n);
     float vh=dot(v,h);
     if(vh<=0)break;
     d=reflect(-v,h);
     float nl=dot(n,d);
     if(nl<=0)break;
     // Visible-normal PDF cancels the view masking and NDF terms.
     weight*=schlick(m.f0,saturate(vh))*g1(nl,a2)/prob;
   }else{
     d=n*sqrt(1-u)+r*sqrt(u);
     weight*=m.diffuse*(1-schlick(m.f0,dot(v,normalize(v+d))))/(1-prob);
   }
   if(dot(face,d)<=0||high93(weight)<=0)break;
   if(j>=2){
     float survive=clamp(high93(weight),.08,.95);
     if(rand93(rng)>=survive)break;
     weight/=survive;
   }
   float3 x,y,f,e; Mat b;uint id;float tr;
   float bias166=m.rid?.0001:max(.0001,.001*length(p-eye166()));
   bool hit=segment(p+face*bias166,d,bias166*.5,span*6,x,y,id,f,b,e,true,tr,j>=1 && !glossyLobe && (mode&16777216));
   if(!hit){
     sum+=weight*e;
     if(opts()&1048576)sum+=weight*tr*sky166C(d,glossyLobe?m.r*.45:1.,true);
     break;
   }
   if(j==0&&glossyLobe)specDistance=length(x-p);
   flags|=32;

   if(any(e>0))flags|=64;
   uint addr=16384+96*b.rid,kind=decoded.Load(addr);
   if(kind==2)e*=asfloat(decoded.Load(addr+8));
   sum+=weight*e;
   weight*=tr;
   if(high93(weight)<=0)break;
   p=x;n=y;face=f;v=-d;m=b;
   float3 l=normalize(sunDir.xyz);
   float3 direct=0;
   if(sunRGB.w>0&&dot(n,l)>0&&dot(face,l)>0)
      direct=visibility(p+face*.0001,l)*brdf(m,n,v,l)*sunRGB.rgb*sunRGB.w;
   if(opts()&524288)direct+=localLighting(p,n,face,v,m);
   // V9.2 calibrated illumination on secondary surfaces.
   float3 fill=kind==1?(m.diffuse+m.f0)*hangar(addr,n):.09*m.diffuse;
   if(mode&256){
    if(!m.rid)fill=0;
    direct+=station166(m,p,n,v,false,face);
   }
   float3 reflected=direct+fill;
   sum+=weight*reflected/max(1,dot(reflected,float3(.2126,.7152,.0722))/8);
 }
 return sum;
}

static const uint A=2560*1440;
float halton(uint x,uint b){
 float a=0,f=1;while(x){f/=b;a+=f*(x%b);x/=b;}return a-.5;
}
void half4store(uint off,float4 val){
 uint4 q=f32tof16(clamp(val,-65000,65000));pixels.Store2(off,q.xz|(q.yw<<16));
}

[numthreads(8,8,1)]
void main(uint3 k:SV_DispatchThreadID){

 // Compare the same effective depth used by build16, including material validity.
 if((mode&65536) && !(mode&64)){
  uint flags=W16*H16*76;
  // Dense BLAS material IDs use the legacy comparison plane.
  uint plane=(mode&262144)?flags+256:W16*H16*72;
  if(mode&1){pixels.Store(flags+4*(8*k.y+k.x),0);return;}
  uint i=k.y*W16+k.x;
  uint prev188=pixels.Load(plane+4*i),cur188=asuint(depth16(i));
  pixels.Store(plane+4*i,cur188);
  if(mode&8388608){
   // Notify every tile sharing a corner with this depth sample.
   if(cur188!=prev188){
    uint2 lo=uint2(max(0,int2(k.xy)-1))/uint2(960,720);
    uint2 hi=min(k.xy+1,uint2(3839,2159))/uint2(960,720);
    for(uint y=lo.y;y<=hi.y;y++)for(uint x=lo.x;x<=hi.x;x++)
     pixels.InterlockedOr(flags+64+4*(y*4+x),1);
   }
   return;
  }
  uint change188=WaveActiveBitOr(prev188==cur188?0u:((prev188==0||cur188==0)?2u:1u));
  // Low two bits are flags. Count visibility transitions in the upper bits.
  uint flips189=WaveActiveCountBits((prev188==0)!=(cur188==0));
  if(WaveIsFirstLane() && change188){
   uint bucket189=flags+4*((i/8)%64);
   pixels.InterlockedOr(bucket189,change188);
   if(flips189)pixels.InterlockedAdd(bucket189,4*flips189);
  }
  return;
 }
 if(mode&64){build16(k.xy);return;}
 if(mode&32){
  uint i=k.y*3840+k.x;
  uint2 raw=pixels.Load2(64*A+8*i);
  float3 c=float3(f16tof32(raw.x&65535),f16tof32(raw.x>>16),f16tof32(raw.y&65535));
  if(!all(isfinite(c)))c=0;c=max(0,c);

  if((mode&256) && all(k.xy%12==6)){
   uint j=(k.y/12)*320+k.x/12;
   pixels.Store(96*A+j*36+32,asuint(lum178(c)));
  }
  // Unjittered hit IDs are telemetry only. Every pixel is written.
  float2 ndc=(float2(k.xy)+.5)*float2(2./3840,-2./2160)+float2(-1,1);
  float3 eye=(nearH.xyz-farH.xyz)/nearH.w;
  float3 dir=normalize(farH.xyz+ax.xyz*ndc.x+ay.xyz*ndc.y);
  uint label=0; float start=rcp(nearH.w);
#ifdef SINGLE172
  // count167 only consumes every 31st tag. Replay keeps all IDs.
  if(!(mode&1024)){
#endif
  [loop]for(uint j=0;j<8;j++){
   RayDesc ray={eye,start,dir,100100.};RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
   q.TraceRayInline(scene,0,255,ray);while(q.Proceed()){}
   if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)break;
   if(q.CommittedInstanceIndex()>=33){label=69;break;}
   uint table=4096+256*q.CommittedInstanceIndex();
   if(decoded.Load(table)!=4){
    label=1|(decoded.Load(table+4)<<1);
    break;
   }
   start=q.CommittedRayT()+.00001;
  }
#ifdef SINGLE172
  }
#endif
#ifdef SINGLE172
  if(mode&1024){
   uint2 xy198=(k.xy*2+1)/3;
   label=pixels.Load(60*A+4*(xy198.y*2560+xy198.x));
   // Live counts reuse primary hit classes. Offline verification keeps precise IDs.
   if(i%31==0 && label>=128)label=3;
  }
#endif
  uint3 rgb=round(255*sqrt(saturate(c/(1+c))));
  pixels.Store(i*4,rgb.x|(rgb.y<<8)|(rgb.z<<16)|(label<<24));return;
 }
#ifdef SINGLE172
 // Group neighbouring rays in strips of 16 workgroups rather than
 // spanning the full 2560-pixel view. Pixel indices and seeds stay fixed.
 uint group181=(k.y>>3)*320+(k.x>>3);
 k.xy=uint2((group181/2880)*128+(group181%16)*8,((group181%2880)/16)*8)+(k.xy&7);
#endif
 uint index=k.y*2560+k.x;
#ifdef SINGLE172
 savedDI204=0;uint4 cb204=0;index199=index;save199=0;salt200=index;
#endif
 float3 base178=0,indirect178=0,diff178=0;
 uint depth=opts()&15;
 uint scramble=hash93(index^hash93((opts()>>4)&511u));
 uint rng=hash93(scramble^hash93(padding));
 float2 jitter=-float2(halton(padding%18+1,2),halton(padding%18+1,3));
 uint probe=(opts()>>15)&7;
 if(probe && probe<5){
   uint i=(k.y/72)*6+k.x/128;
   uint table=4096+256*i;
   if(probe==2)table=decoded.Load(4000);
   else if(i>=33){pixels.Store(index*4,0);return;}
   float2 st=probe==2?(k.xy+.5)/float2(768,432):((k.xy%uint2(128,72))+.5)/float2(128,72);
   Mat a=evaluate(table,st,st,st);
   float3 color=probe==2?a.alpha.xxx:(a.diffuse+a.f0+a.E);
   if(probe>=3){uint4 v=round(255*saturate(float4(probe==3?a.diffuse+a.E:a.f0,a.r)));pixels.Store(index*4,v.x|(v.y<<8)|(v.z<<16)|(v.w<<24));return;}
   uint3 value=round(255*saturate(probe==2?color:sqrt(color)));
   uint label=all(isfinite(float4(color,a.r)))?decoded.Load(table+4):0;
   pixels.Store(index*4,value.x|(value.y<<8)|(value.z<<16)|(label<<24));return;
 }
 float2 uv=(float2(k.xy)+.5-float2(384,216)*EDPT_SCALE)/(432*EDPT_SCALE);
 float3 d=mode==0?float3(0,0,1):normalize(float3(.45,-.32,1));
 float3 r=normalize(cross(float3(0,1,0),d)),u=cross(d,r);
 float3 o=center+span*(uv.x*r-uv.y*u-2*d);
 float3 p,n,c=float3(.025,.025,.025)+.025*(.5-uv.y);
 uint id,flags=0;
 float3 face=0,glow=0;Mat albedo;float tr;bool hit;
 if(externalCamera){
  float2 ndc=(float2(k.xy)+.5+jitter)*float2(2./2560,-2./1440)+float2(-1,1);
  float4 offset=ax*ndc.x+ay*ndc.y;
  float4 a=nearH+offset,b=farH+offset;
  o=a.xyz/a.w;
  float3 delta=b.xyz-o*b.w;
  d=normalize(delta);
  float limit=3.402823e38;
  if(!infiniteFar)limit=length(delta)/b.w;
  hit=segment(o,d,0,limit,p,n,id,face,albedo,glow,true,tr);
 }else hit=segment(o,d,0.00005,span*6,p,n,id,face,albedo,glow,true,tr);
 if(probe>=5){
  float3 value=probe==5?n*.5+.5:(probe==6?albedo.diffuse:albedo.f0);
  uint3 rgb=round(255*saturate(value));
  pixels.Store(index*4,hit?(rgb.x|(rgb.y<<8)|(rgb.z<<16)|(albedo.rid<<24)):0);return;
 }
 if(hit){

  flags=id;
  c=.5+.5*n;
  float3 l=normalize(sunDir.xyz),x,y;uint j;
  // Sample the measured stellar disc at the reference irradiance.
  float3 sunX=normalize(cross(l,abs(l.z)<.95?float3(0,0,1):float3(1,0,0)));
  float theta=6.283185307*rand93(rng);
  float radius=min(.25,.07257*sqrt(max(0,sunRGB.r)/1418.))*sqrt(rand93(rng));
  l=normalize(l+radius*(sunX*cos(theta)+cross(l,sunX)*sin(theta)));
  float light=dot(face,l)>0?saturate(dot(n,l)):0;
  float vis=light>0&&sunRGB.w>0?visibility(p+face*.0001,l):1;if(vis<1)flags|=4;
  uint addr=16384+albedo.rid*96;
  uint profileMode=decoded.Load(addr);bool fitted=profileMode==1;
  float indirect=fitted?asfloat(decoded.Load(addr+4)):1;
  if(fitted) c=(albedo.diffuse+albedo.f0)*hangar(addr,n);
  else c=albedo.diffuse*(.09+.28*saturate(dot(n,-d)));
  // Broad irradiance and rough reflection from the selected environment probe.
  float3 avg164=max(0,asfloat(decoded.Load3(20004)));
  float3 hemi164=lerp(avg164,radianceAt(n,1),.45);
  float3 refl164=radianceAt(reflect(d,n),max(.28,albedo.r));
  float3 fill164=albedo.diffuse*hemi164+albedo.f0*lerp(refl164,avg164,.35);
  float access=1;
  if(mode&256){
   // Static cockpit uses calibrated local spill. Dynamic materials use the residual probe.
   if(!albedo.rid){
#if OMIT202 == 2
    rng+=13u*0x9e3779b9u; // same random sequence after skipping the AO rays
#else
    access=access166(p,n,rng);
#endif
    c=access*ambient166(albedo,view166(p-eye166()),view166(n));
   }
   else if(!fitted)c=.035*albedo.diffuse;
  }else c+=max(0,fill164)*(fitted?.18:.65);
#if OMIT202 == 2
  if(depth&&albedo.rid)rng+=2u*0x9e3779b9u;
#else
  if(depth&&albedo.rid)c*=contact98(p,n,face,rng);
#endif
  glow*=profileMode==2?asfloat(decoded.Load(addr+8)):1;
  if((albedo.rid||distance(p,o)<4)&&(opts()&524288))c+=localLighting(p,n,face,-d,albedo);
  if(!depth&&(opts()&1048576)&&(opts()&16384))c+=environment(p,n,face,-d,albedo);
#ifdef SINGLE172
  if(sunRGB.w>0){
   float3 axis=normalize(sunDir.xyz);
   float disc=min(.25,.07257*sqrt(max(0,sunRGB.r)/1418.));
   float width=max(.011,albedo.r*albedo.r);
   float3 separation=reflect(d,n)-axis;
   // No stochastic visibility gate around the integrated highlight.
   if((mode&512) && (albedo.rid||distance(p,o)<4) && disc>.1*width &&
      dot(separation,separation)<(disc+6*width)*(disc+6*width)){
    c+=sunDisc175(albedo,n,-d,face,axis,sunX,disc,p+face*.0001)*sunRGB.rgb*sunRGB.w;
   }else if(vis>0 && light>0)c+=vis*brdf(albedo,n,-d,l)*sunRGB.rgb*sunRGB.w;
  }
#else
  if(light>0)c+=vis*brdf(albedo,n,-d,l)*sunRGB.rgb*sunRGB.w;
#endif
  base178=c;
#ifdef SINGLE172
  if(depth){
   bool reuse204=false;
   float3 bounce172=0;
   float3 receiver204=view166(p-eye166());
   bool world204=(mode&0x20000000u) && !albedo.rid && receiver204.z>4;
   if(world204 && (mode&2097152) && padding && !(mode&20) && (((k.x>>3)+(k.y>>3)+(mode>>1))&1)){
    uint4 h=pixels.Load4(history204(index,3-((mode>>1)&1)));
    reuse204=match204(h,receiver204,n);
    if(reuse204)specDistance=f16tof32(h.y>>16);
    if(reuse204)bounce172=float3(f16tof32(h.x),f16tof32(h.x>>16),f16tof32(h.y));
   }
   uint depth204=((mode&0x80000000u) && !albedo.rid && receiver204.z>10)?min(depth,2u):depth;
   [branch]if(!reuse204)bounce172=access*lerp(max(indirect,.68),indirect,saturate(sunDir.w))*path93(p,n,face,-d,albedo,depth204,rng,flags);
   // One path can land directly on an HDR lamp. Compress only the
   // outlier tail of indirect cockpit radiance before reconstruction.
   if((mode&512) && (albedo.rid || distance(p,o)<4)){
    if(!all(isfinite(bounce172)))bounce172=0;
    float peak=high93(bounce172);
    float knee=max(.35,2*high93(max(c,0)));
    if(peak>knee){
     float excess=peak-knee;
     bounce172*=(knee+knee*(excess/peak))/peak;
    }
   }
   if(world204 && !reuse204 && all(isfinite(bounce172))){
    uint3 b=f32tof16(clamp(bounce172,0,65504));
    cb204=uint4(b.x|(b.y<<16),b.z|(f32tof16(clamp(specDistance,0,65504))<<16),asuint(receiver204.z),norm204(n));
   }
   c+=bounce172;
  }

#else
  if(depth)c+=access*lerp(max(indirect,.68),indirect,saturate(sunDir.w))*path93(p,n,face,-d,albedo,depth,rng,flags);
#endif
  else if(opts()&16384)c+=indirect*glossy(p,n,face,-d,albedo,index,flags);

  if(mode&256){
   indirect178=c-base178;
   float3 light178=station166(albedo,p,n,-d,true,face);
   diff178=light178-gloss177;
   c+=light178;
#if OMIT202 != 1
   c=medium166(index,view166(p-eye166()),c);
#endif
  }
  if(any(glow>0))flags|=16;

  if(!depth&&fx.y>0)c+=indirect*albedo.diffuse*diffuseBounce(p,n,face,index,flags);
 }
 float3 eye=(nearH.xyz-farH.xyz)/nearH.w;
 float z=dot(p-eye,farH.xyz);
 float2 motion=0;
 if(hit&&padding>0&&oldNear.w>0){
  float3 rel=p-(oldNear.xyz-oldFar.xyz)/oldNear.w;
  float oldZ=dot(rel,oldFar.xyz);
  if(oldZ>.001){
   float2 clip=float2(dot(oldX.xyz,rel)/dot(oldX.xyz,oldX.xyz),dot(oldY.xyz,rel)/dot(oldY.xyz,oldY.xyz))/oldZ;
   motion=(clip*float2(.5,-.5)+.5)*float2(2560,1440)-(float2(k.xy)+.5+jitter);
  }
 }
 c=hit?glow+tr*c:0;
 // The pre-HUD radiance plane also contains additive world labels on
 // non-empty depth. Recover bright amber/yellow emission on distant hits
 // only. Never feed these camera-facing annotations into indirect rays.
 if(hit && (mode&256) && z>10 && !albedo.rid){
  uint2 sample187=uint2(clamp((float2(k.xy)+.5+jitter)*1.5,0,float2(3839,2159)));
  float3 hdr=unpack165(surface16.Load(W16*H16*24+(sample187.y*W16+sample187.x)*4));
  float warm=smoothstep(.12,.28,hdr.g/max(.0001,hdr.r))*
             smoothstep(.5,.85,hdr.r/max(.0001,hdr.g))*
             (1-smoothstep(.15,.5,hdr.b/max(.0001,hdr.g)));
  float excess=max(0,hdr.r-c.r);
  c+=max(0,hdr-c)*warm*smoothstep(.2,1.2,excess);
 }
 if(!hit && (mode&256)){
  c=glow+tr*sky166C(d,0,false);
  // Infinite distance has rotation but no translational parallax.
  float oz=dot(d,oldFar.xyz);
  if(padding>0 && oldNear.w>0 && oz>.001){
   float2 clip=float2(dot(oldX.xyz,d)/dot(oldX.xyz,oldX.xyz),dot(oldY.xyz,d)/dot(oldY.xyz,oldY.xyz))/oz;
   motion=(clip*float2(.5,-.5)+.5)*float2(2560,1440)-(float2(k.xy)+.5+jitter);
  }
 }
 if(!all(isfinite(c)))c=0;
 // RR owns [64*A,82*A). Sample a fixed 320x180 grid in a separate range.
 if((mode&256) && all(k.xy%8==4)){
  uint addr178=96*A+36*((k.y/8)*320+k.x/8);
  float4 t=hit?terms178:0;
  float4 l=float4(lum178(base178),lum178(indirect178),lum178(diff178),lum178(c));
  if(mode&32768){t+=asfloat(pixels.Load4(addr178));l+=asfloat(pixels.Load4(addr178+16));}
  pixels.Store4(addr178,asuint(t));pixels.Store4(addr178+16,asuint(l));
 }
 half4store(16*A+8*index,float4(max(c,0),1));
 pixels.Store(24*A+4*index,asuint(hit?saturate(1/(nearH.w*max(.0001,z))):0.));
 uint2 mv=f32tof16(clamp(motion,-4096,4096));pixels.Store(28*A+4*index,mv.x|(mv.y<<16));
 half4store(32*A+8*index,float4(hit?albedo.diffuse:0,1));
 half4store(40*A+8*index,float4(hit?schlick(albedo.f0,saturate(dot(n,-d))):0,1));
 half4store(48*A+8*index,float4(hit?n:float3(0,0,1),hit?albedo.r:1));
#ifdef SINGLE172
 if(mode&0x10000000u)pixels.Store4(history204(index,(mode>>1)&1),savedDI204);
 if(mode&0x20000000u)pixels.Store4(history204(index,2+((mode>>1)&1)),cb204);
 if(mode&1048576)pixels.Store4(addr199(index,(mode>>1)&1),save199);
#endif
 if(mode&512)pixels.Store(60*A+4*index,(hit && albedo.rid && z>0)?128u+uint(round(127*saturate(.25/z))):(hit && id==1?69u:0u));
 pixels.Store(56*A+4*index,asuint(specDistance));
}
