// V147 camera-space volumes. Convert directions to ship space for the shared TLAS.
static const uint emitter166=3840*2160*28,probe166=emitter166+1312,header166=probe166+55296;
float3 eye166(){return (nearH.xyz-farH.xyz)/nearH.w;}
float3 view166(float3 x){return float3(dot(x,normalize(ax.xyz)),dot(x,normalize(ay.xyz)),dot(x,normalize(farH.xyz)));}
float3 ship166(float3 x){return normalize(ax.xyz)*x.x+normalize(ay.xyz)*x.y+normalize(farH.xyz)*x.z;}
float2 tile166(float3 p){
 return clamp((.5+.5*float2(p.x/length(ax.xyz),-p.y/length(ay.xyz))/max(.001,p.z))*float2(32,18),0,float2(31.999,17.999));
}
bool clear166(float3 p,float eps,float3 d,float reach){
 if(reach<=eps)return false;
 return shadow168(eye166()+ship166(p),ship166(d),eps,reach)>.5;
}
// Diagnostics only. All terms are linear, before RR, and leave the shading intact.
static float3 gloss177=0;
static float4 terms178=0;
float lum178(float3 c){return dot(c,float3(.2126,.7152,.0722));}
float3 lit166(float3 flux,Mat m,float3 p,float3 N,float3 L,float3 V,float specScale=1,float angularVariance=0){
 #ifdef SINGLE172
 if((mode&4096) && p.z<=10)specScale=0;
 #endif
 float3 h=normalize(L+V);
 float nv=saturate(dot(N,V)),nl=saturate(dot(N,L)),nh=saturate(dot(N,h));
 float r=max(.06,m.r),a2=r*r*r*r;
 float distributionA2=min(1.,a2+angularVariance);
 float den=nh*nh*(distributionA2-1)+1;
 float3 F=m.f0;
 F=lerp(F,1,pow(1-saturate(dot(V,h)),5));
 // Correlated Smith visibility and rough diffuse retroreflection.
 float visibility=.5/max(.00001,nl*sqrt(a2+(1-a2)*nv*nv)+nv*sqrt(a2+(1-a2)*nl*nl));
 float lh=saturate(dot(L,h)),edge=2*r*lh*lh-.5;
 float diffuse=(1+edge*pow(1-nv,5))*(1+edge*pow(1-nl,5));
 float3 spec=nl*specScale*F*distributionA2*visibility/max(1e-9,den*den);
 gloss177+=flux*spec;
 return flux*(nl*m.diffuse*(1-F)*diffuse+spec);
}
static const uint tables199=132*2560*1440;
uint4 emitterLoad199(uint slot){
 if(mode&4194304)return pixels.Load4(tables199+16*slot);
 return surface16.Load4(emitter166+16*slot);
}
float3 cell166(int2 xy,uint layer,float3 n){
 uint index=layer*576+clamp(xy.y,0,17)*32+clamp(xy.x,0,31);
 uint a=probe166+48*index;
 float4 b=float4(1,n);
 if(mode&4194304){
  uint o=tables199+1024+48*index;
  return max(0,float3(dot(b,asfloat(pixels.Load4(o))),dot(b,asfloat(pixels.Load4(o+16))),dot(b,asfloat(pixels.Load4(o+32)))));
 }
 return max(0,float3(dot(b,asfloat(surface16.Load4(a))),dot(b,asfloat(surface16.Load4(a+16))),dot(b,asfloat(surface16.Load4(a+32)))));
}
float3 ambient166(Mat m,float3 p,float3 n){

 float2 uv=tile166(p)-.5;
 int2 xy=int2(floor(uv));
 float2 t=frac(uv);
 uint z=p.z>10?1:0;
 return m.diffuse*lerp(lerp(cell166(xy,z,n),cell166(xy+int2(1,0),z,n),t.x),
                     lerp(cell166(xy+int2(0,1),z,n),cell166(xy+1,z,n),t.x),t.y);
}
// Streaming RIS for secondary world lighting. Two disjoint candidate sets,
// each weighted by the actual unoccluded RGB contribution including specular.
static uint salt200;
static uint4 savedDI204;
uint history204(uint i,uint bank){return 136*2560*1440+16*(i+bank*2560*1440);}
uint norm204(float3 n){uint3 q=uint3(round(saturate(n*.5+.5)*255));return q.x|(q.y<<8)|(q.z<<16);}
bool match204(uint4 h,float3 p,float3 n){
 float3 v=float3(h.w&255,(h.w>>8)&255,(h.w>>16)&255)*(2./255)-1;
 return abs(asfloat(h.z)-p.z)<.005*p.z && dot(v,n)>.98;
}
bool visible202(float3 p,float eps,float3 d,float reach){
#if OMIT202 == 3
 return true;
#else
 return clear166(p,eps,d,reach);
#endif
}
#include "shadow203.hlsli"
float3 lamps166(Mat m,float3 p,float3 n,float3 V,float eps,float3 biasNormal,bool secondary200){

 uint tile=uint(tile166(p).y)*32+uint(tile166(p).x);
 uint header=header166;
 uint2 span=surface16.Load2(header+tile*8);
 if(span.y==0)return 0;
 uint ids=header+576*8;
 uint data=ids+4*(surface16.Load(header+575*8)+surface16.Load(header+575*8+4));
#ifdef SINGLE172
 uint gpu204=0;
 uint offset180=surface16.Load(emitter166+8);
 if(offset180 || ((mode&0x40000000u) && span.y<=256)){
  uint slice=uint(p.z>2)+uint(p.z>5)+uint(p.z>10)+uint(p.z>20)
            +uint(p.z>40)+uint(p.z>80)+uint(p.z>160)+uint(p.z>320);
  if(!offset180){
   gpu204=134*2560*1440+(576*slice+tile)*1028;
   span=uint2(0,pixels.Load(gpu204));
  }else{
  uint table180=emitter166+offset180;
  span=surface16.Load2(table180+(576*slice+tile)*8);
  ids=table180+9*576*8;
  }
 }
#endif
 float3 sum=0;
#ifndef SINGLE172
 uint gpu204=0;
#endif
 bool primary204=!secondary200 && !m.rid && span.y>6 && (mode&0x10000000u);
 bool ris200=primary204 || (secondary200 && (!m.rid || (mode&0x80000000u)) && span.y>8 && (mode&33554432));
 uint seed200=hash93(salt200^asuint(p.z)^padding);
 float2 total200=0;
 float3 choice200[2]={0,0,0,0,0,0},dir200[2]={0,0,0,0,0,0};
 uint accepted200=0;uint3 blocker203=0;
 // Reuse the last reservoir winner as a certainty stratum. Re-evaluate
 // current radiance and visibility. Sample the complement with inverse PDF.
 uint winner204=0, prior204=span.y;
 if(primary204 && (mode&2097152) && padding && !(mode&20)){
  uint4 h=pixels.Load4(history204(salt200,1-((mode>>1)&1)));
  if(h.y==span.y && h.x<span.y && match204(h,p,n))prior204=h.x;
 }
 uint size204=span.y-uint(prior204<span.y);
 uint draws204=primary204?min(size204,6u):span.y;
 [loop] for(uint iter204=0;iter204<draws204+uint(prior204<span.y);iter204++){
  uint j=iter204;
  float inv204=1;
  if(primary204){
   if(iter204==draws204)j=prior204;
   else{
    j=min(size204-1,uint((iter204+rand93(seed200))*size204/draws204));
    if(j>=prior204)j++;
    inv204=float(size204)/draws204;
   }
  }
  uint a=data+48*(gpu204?pixels.Load(gpu204+4+4*j):surface16.Load(ids+4*(span.x+j)));
  float4 src=asfloat(surface16.Load4(a));
  float3 delta=src.xyz-p;
  float q=dot(delta,delta);
  if(q>=src.w*src.w||q<=4*eps*eps||dot(delta,n)<=0)continue;
  float3 L=delta*rsqrt(q);
  float4 power=asfloat(surface16.Load4(a+16));
  float r=q/(src.w*src.w),fall=1-r*r;
  float4 cone=asfloat(surface16.Load4(a+32));
  if(cone.w>0){

   fall*=sqrt(smoothstep(cone.w,1,dot(-L,cone.xyz)));
  }
  float3 flux=power.xyz*fall*fall/max(q,max(.0001,power.w*power.w));
  if(max(flux.r,max(flux.g,flux.b))<.00001)continue;
  float3 raydir=delta-biasNormal*eps;
  float reach=length(raydir)-eps;
  if(reach<=eps)continue;
  float specScale=1;
#ifdef SINGLE172
  if(cone.w>0 && p.z<=10)specScale+=asfloat(surface16.Load(emitter166+12));
#endif
  if(ris200){
   float3 old200=gloss177;
   float3 rgb200=lit166(flux,m,p,n,L,V,specScale);
   gloss177=old200;
   rgb200*=inv204;
   float w200=max(rgb200.x,max(rgb200.y,rgb200.z));
   if(w200<=0)continue;
   uint k200=primary204?0:((accepted200++)&1);
   total200[k200]+=w200;
   if(rand93(seed200)*total200[k200]<w200){
    winner204=j;choice200[k200]=rgb200/w200;dir200[k200]=raydir;
   }
   continue;
  }
  bool visible203;
  if((mode&134217728) && !secondary200 && m.rid && span.y>=4)
   visible203=lamp203(p+biasNormal*eps,eps,normalize(raydir),reach,blocker203);
  else visible203=visible202(p+biasNormal*eps,eps,normalize(raydir),reach);
  if(visible203){
   float3 before178=gloss177;
   sum+=lit166(flux,m,p,n,L,V,specScale);
   if(cone.w>0)terms178.y+=lum178(gloss177-before178);
   else terms178.x+=lum178(gloss177-before178);
  }
 }
 if(primary204 && total200.x>0)savedDI204=uint4(winner204,span.y,asuint(p.z),norm204(n));
 if(ris200){
  [unroll]for(uint k=0;k<2;k++){
   if(total200[k]>0){
    float3 ray=dir200[k];
    if(visible202(p+biasNormal*eps,eps,normalize(ray),length(ray)-eps))sum+=choice200[k]*total200[k];
   }
  }
 }
 return sum;
}
#ifdef SINGLE172
#include "restir199.hlsli"
#endif
float3 emission166(Mat m,float3 p,float3 n,float3 V,float eps,float3 biasNormal){
 uint addr=emitter166;
 uint count=min(48u,(uint)asfloat(emitterLoad199(0).x));
 float3 sum=0;
 uint start199=1;float gain199=1;
#ifdef SINGLE172
 if((mode&1048576) && !m.rid && p.z>10 && count>8){
  start199=select199(count,p,n,gain199);count=start199;
 }
#endif
 [loop] for(uint j=start199;j<=count;j++){
  float4 data=asfloat(emitterLoad199(j));
  uint source=(uint)data.x;
  // Source records already passed depth and emission validation on the CPU.
  float z=.025/asfloat(surface16.Load(addr16(source)));
  float2 ndc=(float2(source%3840,source/3840)+.5)*float2(2./3840,-2./2160)+float2(-1,1);
  float3 delta=float3(ndc*float2(length(ax.xyz),length(ay.xyz)),1)*z-p;
  if(dot(delta,n)<=0)continue;
  float dist=length(delta);
  if(dist<4*eps)continue;
  float3 l=delta/dist;
  float3 power=data.yzw/(3.14159265*dist*dist);
  if(max(power.x,max(power.y,power.z))<.000005)continue;
  float3 begin=p+biasNormal*eps;
  float3 end=delta+p-begin;
  float reach=length(end)-max(eps,z*.001);
  if(reach<=eps)continue;
  if(clear166(begin,eps,normalize(end),reach)){
    float3 peak=unpack165(surface16.Load(addr16(source)+16));
    float variance=0;
#ifdef SINGLE172
    // Approximate a projected emitter footprint from flux / source radiance.
    // Conservative half-vector variance for thin lights, only on near hits.
    if(p.z<=10){
      float3 w=float3(.2126,.7152,.0722);
      variance=min(.0001,.0625*dot(min(power,peak),w)/max(1e-6,dot(peak,w)));
    }
#endif
    sum+=lit166(gain199*min(power,peak),m,p,n,l,V,1,variance);
  }
 }
 return sum;
}
float3 medium166(uint i,float3 p,float3 surface){
 if(!surface16.Load(emitter166+4))return surface;
 float farT=min(1800.,length(p)),nearT=6;
 if(farT<=nearT)return surface;
 float3 view=normalize(p);
 float sigma=.00026;
 uint header=header166;
 uint tile=uint(tile166(p).y)*32+uint(tile166(p).x);
 uint2 span=surface16.Load2(header+tile*8);
 uint ids=header+576*8;
 uint data=ids+4*(surface16.Load(header+575*8)+surface16.Load(header+575*8+4));
 float3 scatter=0;
 [loop] for(uint j=0;j<span.y;j++){
  uint a=data+48*surface16.Load(ids+4*(span.x+j));
  float4 src=asfloat(surface16.Load4(a));
  float center=dot(src.xyz,view);
  float3 off=src.xyz-center*view;
  float sep2=dot(off,off);
  if(sep2>=src.w*src.w)continue;
  float extent=sqrt(src.w*src.w-sep2);
  float lo=max(nearT,center-extent),hi=min(farT,center+extent);
  if(hi<=lo)continue;
  float4 cone=asfloat(surface16.Load4(a+32));

  float4 power=asfloat(surface16.Load4(a+16));
  float sep=sqrt(max(sep2,max(.04,power.w*power.w)));
  float theta=atan((lo-center)/sep),width=atan((hi-center)/sep)-theta;
  // In the ray / lamp plane the cone inequality is
  // A*sin(theta)+B*cos(theta)>=cosOuter. Clip the sampling interval
  // before drawing the sample. Keep the original integral via width.
  if(cone.w>0 && sep2>=max(.04,power.w*power.w)){
   float along=dot(view,cone.xyz),across=-dot(off,cone.xyz)/sep;
   float amp2=along*along+across*across;
   if(amp2<=cone.w*cone.w)continue;
   float axis=atan2(along,across);
   float halfAngle=acos(saturate(cone.w*rsqrt(amp2)));
   float upper=min(theta+width,axis+halfAngle);
   theta=max(theta,axis-halfAngle);
   width=upper-theta;
   if(width<=0)continue;
  }
  float u=frac(float(hash93(i^a)&65535)/65536.+padding*.618033989);
  float t=clamp(center+sep*tan(theta+width*u),lo,hi);
  float3 samplePos=view*t,delta=src.xyz-samplePos;
  float q=dot(delta,delta);
  if(q<.0004)continue;
  float3 L=delta*rsqrt(q);
  float r=q/(src.w*src.w),fall=1-r*r;
  float angle=cone.w>0?smoothstep(cone.w,1,dot(-L,cone.xyz)):1;
  if(angle<=0)continue;
  float phase=.75/(4*3.14159265*pow(max(.25,1.25-dot(view,L)),1.5));
  float jac=width*(sep*sep+(t-center)*(t-center))/sep;
  float3 value=power.rgb*fall*fall*angle*jac*phase*sigma*exp(-sigma*(t-nearT+sqrt(q)))/max(q,max(.04,power.w*power.w));
  // Narrow station beams scatter more visibly in suspended dust.
  // Leave cockpit lights and point emitters unchanged.
  value*=1+2*saturate(sunDir.w)*smoothstep(20,80,center)*smoothstep(.65,.94,cone.w);
  if(max(value.x,max(value.y,value.z))<.000001)continue;
  if(clear166(samplePos,.005,L,sqrt(q)-.005))scatter+=value;
 }
 return surface*exp(-sigma*(farT-nearT))+scatter;
}

float3 instrument166(Mat m,float3 p,float3 n,float3 V,float eps,float3 biasNormal){
 uint addr=emitter166+784;
 uint count=min(16u,(uint)asfloat(surface16.Load(addr)));
 float3 sum=0;
 [loop] for(uint j=0;j<count;j++){
  float4 src=asfloat(surface16.Load4(addr+16+j*32));
  float3 delta=src.xyz-(p+biasNormal*eps);
  if(dot(delta,n)<=0)continue;
  float dist=length(delta);
  if(dist<=2*eps)continue;
  float3 l=delta/dist;
  if(clear166(p+biasNormal*eps,eps,l,dist-eps))
   sum+=lit166(asfloat(surface16.Load3(addr+32+j*32))/(3.14159265*(dist*dist+src.w)),m,p,n,l,V);
 }
 return sum;
}

float3 station166(Mat mat,float3 pointLocal,float3 normalLocal,float3 V,bool primary,float3 geometric){
 // Offset the visibility ray along the mesh face, not the normal map.
 float3 biasNormal=view166(geometric);
 float3 p=view166(pointLocal-eye166()),n=view166(normalLocal),v=view166(V);
 float eps=mat.rid?.0002:max(.0001,p.z*.002);
 gloss177=0;terms178=0;
 // Primary station lighting already includes visibility in the captured light pass.
 // Keep ray-traced direct light on the ship, on bounces and without a light capture.
 float3 result;
 if(primary && !mat.rid && p.z>10 && any(mat.incident>0))
  result=mat.incident;
 else result=lamps166(mat,p,n,v,eps,biasNormal,!primary);
 if(!mat.rid&&!primary)result+=ambient166(mat,p,n);
 float3 lamp178=gloss177;
 if(primary&&p.z<10)result+=instrument166(mat,p,n,v,eps,biasNormal);
 if(primary){
  terms178.z=lum178(gloss177-lamp178);
  float3 prior178=gloss177;
  result+=emission166(mat,p,n,v,eps,biasNormal);
  terms178.w=lum178(gloss177-prior178);
 }
 return result;
}


// V147 distance-weighted mesh accessibility on indirect illumination only.
float access166(float3 p,float3 n,inout uint rng){
 float z=view166(p-eye166()).z;
 float eps=max(.00001,z*.002),radius=max(4*eps,min(6.,z*.24));
 float3 t=normalize(cross(n,abs(n.z)<.95?float3(0,0,1):float3(1,0,0)));
 float angle=6.283185307*rand93(rng),blocked=0;
 [loop]for(uint j=0;j<12;j++){
  float r=(j+rand93(rng))/12,phi=angle+j*2.39996323;
  float3 d=n*sqrt(1-r)+sqrt(r)*(cos(phi)*t+sin(phi)*cross(n,t));
  RayDesc ray={p+n*eps,eps,d,radius};
  RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
  q.TraceRayInline(scene,0,255,ray);while(q.Proceed()){}
  if(q.CommittedStatus()==COMMITTED_TRIANGLE_HIT)blocked+=1-q.CommittedRayT()/radius;
 }
 return saturate(1-.5*blocked/12);
}
