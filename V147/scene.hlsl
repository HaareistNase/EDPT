cbuffer Controls:register(b0){float4 unused0;uint4 unused1;float4 ctl;float4 cfg;float4 controls;float4 outputFlags;float4 solarData;float4 optics;}
uint packHDR(float3 rgb){
 uint3 h=f32tof16(clamp(rgb,0,64000));
 return ((h.r+8)>>4)|(((h.g+8)>>4)<<11)|(((h.b+16)>>5)<<22);
}
float rand01(uint x){
 x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
 return (x>>8)/16777216.;
}
RaytracingAccelerationStructure scene:register(t0);
ByteAddressBuffer geo:register(t1),attr:register(t2);
RWByteAddressBuffer pixels:register(u0);
#ifndef SCALE
#define SCALE 1
#endif
static const uint W=768*SCALE,H=432*SCALE;
float3 pos(uint i){return asfloat(geo.Load3(8+12*i));}
float3 rgb(uint v){return float3(v&255,(v>>8)&255,(v>>16)&255)/255.;}
float3 material(uint i){
 uint u=attr.Load(16*i);
 return float3(u&1023,(u>>10)&1023,(u>>20)&1023)/1023.;
}
float3 normal(uint i){
 float2 a=material(i).gb-.5;
 float r=dot(a,a);
 return normalize(float3(a*sqrt(max(0,16-64*r)),8*r-1));
}
float3 base(uint i){return rgb(attr.Load(16*i+4));}
float3 emission(uint i){
 uint v=attr.Load(16*i+12);
 return float3(f16tof32((v&2047)<<4),f16tof32(((v>>11)&2047)<<4),f16tof32((v>>22)<<5));
}
// Directional HDR radiance is known only inside the captured frustum.
float3 environment(float3 d,float3 fallback){
 if(optics.y<.5 || d.z<=0)return fallback;
 float2 xy=float2(W,H)*.5+float2(d.x,-d.y)*(H*.5/(d.z*optics.x));
 if(any(xy<0)||any(xy>=float2(W,H)))return fallback;
 uint k=uint(xy.y)*W+uint(xy.x);
 return pos(k).z==0?emission(k):fallback;
}
float3 lit(uint i,float3 p,float3 N,float3 L,float3 V){
 float3 h=normalize(L+V);
 float nv=saturate(dot(N,V)),nl=saturate(dot(N,L)),nh=saturate(dot(N,h));
 float r=max(.06,material(i).x),a2=r*r*r*r;
 float den=nh*nh*(a2-1)+1;
 float3 F=rgb(attr.Load(16*i+8));
 F=lerp(F,1,pow(1-saturate(dot(V,h)),5));
 // Correlated Smith visibility and rough diffuse retroreflection.
 float visibility=.5/max(.00001,nl*sqrt(a2+(1-a2)*nv*nv)+nv*sqrt(a2+(1-a2)*nl*nl));
 float lh=saturate(dot(L,h)),edge=2*r*lh*lh-.5;
 float diffuse=(1+edge*pow(1-nv,5))*(1+edge*pow(1-nl,5));
 return nl*(base(i)*(1-F)*diffuse+F*a2*visibility/max(1e-9,den*den));
}
uint trace(float3 p,float3 d,float eps,float range){
 if(!(range>eps) || !all(isfinite(d)))return 0xffffffff;
 RayDesc ray={p,eps,d,range};
 RayQuery<RAY_FLAG_FORCE_OPAQUE> q;
 q.TraceRayInline(scene,0,1,ray);
 while(q.Proceed()){}
 if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)return 0xffffffff;
 uint3 ix=geo.Load3(8+12*W*H+12*q.CommittedPrimitiveIndex());
 float2 uv=q.CommittedTriangleBarycentrics();
 return (uv.x+uv.y<.5)?ix.x:(uv.x>uv.y?ix.y:ix.z);
}
bool visible(float3 p,float3 d,float eps){
 if(!(eps<100000) || !all(isfinite(d)))return false;
 RayDesc ray={p,eps,d,100000};
 RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
 q.TraceRayInline(scene,0,(cfg.x>.5?3:1),ray);
 while(q.Proceed()){}
 return q.CommittedStatus()==COMMITTED_NOTHING;
}
float3 sunlight(uint i,float3 p,float3 n,float3 V,float eps,float3 dir){
 if(outputFlags.y<.5 || !any(solarData.yzw) || dot(n,dir)<=0)return 0;
 if(!visible(p+n*eps,dir,eps))return 0;
 return solarData.yzw*lit(i,p,n,dir,V);
}
// Projected HUD emitters, independent of surface emission.
float3 instrument(uint i,float3 p,float3 n,float3 V,float eps){
 uint addr=W*H*16+49*16;
 uint count=min(16u,(uint)asfloat(attr.Load(addr)));
 float3 sum=0;
 [loop] for(uint j=0;j<count;j++){
  float4 src=asfloat(attr.Load4(addr+16+j*32));
  float3 delta=src.xyz-(p+n*eps);
  float dist=length(delta);
  if(dist<=2*eps)continue;
  float3 l=delta/dist;
  if(dot(l,n)<=0)continue;
  RayDesc ray={p+n*eps,eps,l,dist-eps};
  RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> shadow;
  shadow.TraceRayInline(scene,0,(cfg.x>.5?3:1),ray);
  while(shadow.Proceed()){}
  if(shadow.CommittedStatus()==COMMITTED_NOTHING)
   sum+=lit(i,p,n,l,V)*asfloat(attr.Load3(addr+32+j*32))/(3.14159265*(dist*dist+src.w));
 }
 return sum;
}
float3 cell(int2 xy,uint layer,float3 n){
 uint index=layer*576+clamp(xy.y,0,17)*32+clamp(xy.x,0,31);
 uint a=W*H*16+82*16+48*index+55296*((uint)controls.x+2*(uint)controls.y);
 float4 b=float4(1,n);
 return max(0,float3(dot(b,asfloat(attr.Load4(a))),dot(b,asfloat(attr.Load4(a+16))),dot(b,asfloat(attr.Load4(a+32)))));
}
float3 probe(uint i,float3 p,float3 n){
 if(cfg.w<.5)return 0;
 float2 uv=(float2(i%W,i/W)+.5)*float2(32.,18.)/float2(W,H)-.5;
 int2 xy=int2(floor(uv));
 float2 t=frac(uv);
 uint z=p.z>10?1:0;
 return base(i)*lerp(lerp(cell(xy,z,n),cell(xy+int2(1,0),z,n),t.x),
                     lerp(cell(xy+int2(0,1),z,n),cell(xy+1,z,n),t.x),t.y);
}
float3 lamps(uint i,float3 p,float3 n,float3 V,float eps){
 if(controls.x+controls.y<.5)return 0;
 uint tile=(i/W*18/H)*32+(i%W*32/W);
 uint header=W*H*16+82*16+221184;
 uint2 span=attr.Load2(header+tile*8);
 if(span.y==0)return 0;
 uint ids=header+576*8;
 uint data=ids+4*(attr.Load(header+575*8)+attr.Load(header+575*8+4));
 float3 sum=0;
 [loop] for(uint j=0;j<span.y;j++){
  uint a=data+48*attr.Load(ids+4*(span.x+j));
  float4 src=asfloat(attr.Load4(a));
  float3 delta=src.xyz-p;
  float q=dot(delta,delta);
  if(q>=src.w*src.w||q<=4*eps*eps||dot(delta,n)<=0)continue;
  float3 L=delta*rsqrt(q);
  float4 power=asfloat(attr.Load4(a+16));
  float r=q/(src.w*src.w),fall=1-r*r;
  float4 cone=asfloat(attr.Load4(a+32));
  if(cone.w>0){
   if(controls.y<.5)continue;
   fall*=sqrt(smoothstep(cone.w,1,dot(-L,cone.xyz)));
  }else if(controls.x<.5)continue;
  float3 flux=power.xyz*fall*fall/max(q,max(.0001,power.w*power.w));
  if(max(flux.r,max(flux.g,flux.b))<.00001)continue;
  float3 raydir=delta-n*eps;
  float reach=length(raydir)-eps;
  if(reach<=eps)continue;
  RayDesc ray={p+n*eps,eps,normalize(raydir),reach};
  RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> shadow;
  shadow.TraceRayInline(scene,0,(cfg.x>.5?3:1),ray);
  while(shadow.Proceed()){}
  if(shadow.CommittedStatus()==COMMITTED_NOTHING)sum+=flux*lit(i,p,n,L,V);
 }
 return sum;
}
float3 directEmission(uint i,float3 p,float3 n,float3 V,float eps){
 uint addr=W*H*16;
 uint count=min(48u,(uint)asfloat(attr.Load(addr)));
 float3 sum=0;
 [loop] for(uint j=1;j<=count;j++){
  float4 data=asfloat(attr.Load4(addr+j*16));
  uint source=(uint)data.x;
  float3 delta=pos(source)-p;
  float dist=length(delta);
  if(dist<4*eps)continue;
  float3 l=delta/dist;
  if(dot(l,n)<=0)continue;
  float3 power=data.yzw/(3.14159265*dist*dist);
  if(max(power.x,max(power.y,power.z))<.000005)continue;
  float3 begin=p+n*eps;
  float3 end=pos(source)-begin;
  float reach=length(end)-max(eps,pos(source).z*.001);
  if(reach<=eps)continue;
  RayDesc ray={begin,eps,normalize(end),reach};
  RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> shadow;
  shadow.TraceRayInline(scene,0,(cfg.x>.5?3:1),ray);
  while(shadow.Proceed()){}
  if(shadow.CommittedStatus()==COMMITTED_NOTHING)
    sum+=min(power,emission(source))*lit(i,p,n,l,V);
 }
 return sum;
}
// Single scattering between the canopy and the first visible surface.
// Importance sample each sphere intersection in angle around its closest point.
float3 medium(uint i,float3 p,float3 surface){
 float farT=min(1800.,length(p)),nearT=6;
 if(controls.w<.5 || farT<=nearT || controls.x+controls.y<.5)return surface;
 float3 view=normalize(p);
 float sigma=.00026;
 uint header=W*H*16+82*16+221184;
 uint tile=(i/W*18/H)*32+i%W*32/W;
 uint2 span=attr.Load2(header+tile*8);
 uint ids=header+576*8;
 uint data=ids+4*(attr.Load(header+575*8)+attr.Load(header+575*8+4));
 float3 scatter=0;
 [loop] for(uint j=0;j<span.y;j++){
  uint a=data+48*attr.Load(ids+4*(span.x+j));
  float4 src=asfloat(attr.Load4(a));
  float center=dot(src.xyz,view);
  float3 off=src.xyz-center*view;
  float sep2=dot(off,off);
  if(sep2>=src.w*src.w)continue;
  float extent=sqrt(src.w*src.w-sep2);
  float lo=max(nearT,center-extent),hi=min(farT,center+extent);
  if(hi<=lo)continue;
  float4 cone=asfloat(attr.Load4(a+32));
  if((cone.w>0?controls.y:controls.x)<.5)continue;
  float4 power=asfloat(attr.Load4(a+16));
  float sep=sqrt(max(sep2,max(.04,power.w*power.w)));
  float theta=atan((lo-center)/sep),width=atan((hi-center)/sep)-theta;
  float u=frac(rand01(i^a)+ctl.x*.618033989);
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
  if(max(value.x,max(value.y,value.z))<.000001)continue;
  RayDesc ray={samplePos,.005,L,sqrt(q)-.005};
  RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> shadow;
  shadow.TraceRayInline(scene,0,(cfg.x>.5?3:1),ray);
  while(shadow.Proceed()){}
  if(shadow.CommittedStatus()==COMMITTED_NOTHING)scatter+=value;
 }
 return surface*exp(-sigma*(farT-nearT))+scatter;
}
[numthreads(8,8,1)]
void main(uint3 k:SV_DispatchThreadID){
 uint i=k.y*W+k.x;
 float3 p=pos(i);
 if(p.z<=0){
  float3 e=emission(i);
  if(outputFlags.x>.5){pixels.Store(i*4,packHDR(e));return;}
  e*=asfloat(attr.Load(W*H*16+4))*exp2(ctl.y);
  uint3 u=round(255*pow(e/(1+e),1/2.2));
  pixels.Store(i*4,any(u)?u.x|(u.y<<8)|(u.z<<16)|0xff000000:0);return;
 }
 float3 n=normal(i),L=normalize(float3(ctl.z,ctl.w,-.4));
 if(dot(p,n)>0)n=-n;
 float eps=max(.00001,p.z*.002);
 float3 start=p+n*eps;
 float ambient=controls.z>.5?.18:.035;
 float3 c=(controls.z>.5 && visible(start,L,eps))?lit(i,p,n,L,normalize(-p)):0;
 float3 t=normalize(cross(n,abs(n.z)<.95?float3(0,0,1):float3(1,0,0))),b=cross(n,t);
 float3 sunDir=float3(outputFlags.zw,solarData.x);
 if(outputFlags.y>.5){
  // A measured disk gives a penumbra. Unresolved lights are directional.
  float3 sx=normalize(cross(sunDir,abs(sunDir.z)<.95?float3(0,0,1):float3(1,0,0)));
  float theta=6.2831853*frac(rand01(i^0xc2515u)+ctl.x*.618033989);
  float radius=optics.z*sqrt(frac(rand01(i^0x9ca51u)+ctl.x*.754877666));
  sunDir=normalize(sunDir+radius*(sx*cos(theta)+cross(sunDir,sx)*sin(theta)));
  c+=sunlight(i,p,n,normalize(-p),eps,sunDir);
 }
 float3 indirect=0;float occluded=0;
 [loop] for(uint j=0;j<12;j++){
  uint seed=i+W*H*(j+12*(uint)ctl.x);
  float r=(j+rand01(seed))/12,phi=2.39996323*j+6.2831853*frac(rand01(i^1234567u)+ctl.x*.618033989);
  float3 d=n*sqrt(1-r)+sqrt(r)*(cos(phi)*t+sin(phi)*b);
  if(cfg.x>.5){
   float radius=max(4*eps,min(6.,p.z*.24));
   RayDesc ao={start,eps,d,radius};
   RayQuery<RAY_FLAG_FORCE_OPAQUE> contact;
   contact.TraceRayInline(scene,0,2,ao);
   while(contact.Proceed()){}
   if(contact.CommittedStatus()==COMMITTED_TRIANGLE_HIT)
    occluded+=1-contact.CommittedRayT()/radius;
  }
  uint hit=trace(start,d,eps,p.z*2);
  if(hit==0xffffffff)indirect+=environment(d,ambient);
  else{
   float3 reflected=emission(hit);
   float3 h=pos(hit),m=normal(hit);
   if(dot(m,d)>0)m=-m;
   float e=max(.00001,h.z*.002);
   float3 origin=h+m*e;
   reflected+=probe(hit,h,m)+sunlight(hit,h,m,-d,e,sunDir);
   // Rotate the three lamp samples across all twelve cosine strata.
   if((j&3)==((uint)ctl.x&3))reflected+=4*lamps(hit,h,m,-d,e);
   if(controls.z>.5 && visible(origin,L,e))reflected+=lit(hit,h,m,L,-d);
   if(cfg.y>.5){
    float z=2*rand01(seed^0xdeadbeefu)-1, a=6.2831853*rand01(seed^0x12345678u);
    float3 dir=normalize(m+float3(sqrt(saturate(1-z*z))*float2(cos(a),sin(a)),z));
    uint second=trace(origin,dir,e,h.z*2);
    float3 bounce=second==0xffffffff?environment(dir,ambient):0;
    if(second!=0xffffffff){
     float3 hp=pos(second),mn=normal(second);
     if(dot(mn,dir)>0)mn=-mn;
     float bias=max(.00001,hp.z*.002);
     // Carry station lighting through the second bounce into recessed surfaces.
     bounce=emission(second)+probe(second,hp,mn)+sunlight(second,hp,mn,-dir,bias,sunDir);
     if((j&3)==(((uint)ctl.x+2)&3))bounce+=4*lamps(second,hp,mn,-dir,bias);
     if(controls.z>.5 && visible(hp+mn*bias,L,bias))bounce+=lit(second,hp,mn,L,-dir);
    }
    reflected+=base(hit)*bounce;
   }
   // Bound rare GGX peaks on secondary paths, preserving chromaticity.
   indirect+=reflected/max(1,dot(reflected,float3(.2126,.7152,.0722))/8);
  }
 }
 float access=saturate(1-cfg.x*.5*occluded/12);
 c+=access*(base(i)*indirect/12+probe(i,p,n));
 float3 V=normalize(-p);
 // Sample the GGX distribution of visible normals in stretched tangent space.
 float rough=max(.06,material(i).x);
 float a2=rough*rough*rough*rough;
 float u=rand01(i+W*H*(uint)ctl.x),phi=6.2831853*rand01((i+W*H*(uint)ctl.x)^0x81b29125u);
 float alpha=rough*rough;
 float3 eye=normalize(float3(alpha*dot(V,t),alpha*dot(V,b),max(.00001,dot(V,n))));
 float3 side=eye.z<.99999?normalize(float3(-eye.y,eye.x,0)):float3(1,0,0);
 float2 disk=sqrt(u)*float2(cos(phi),sin(phi));
 disk.y=lerp(sqrt(saturate(1-disk.x*disk.x)),disk.y,.5*(1+eye.z));
 float3 micro=disk.x*side+disk.y*cross(eye,side)+sqrt(saturate(1-dot(disk,disk)))*eye;
 float3 halfV=normalize(alpha*(micro.x*t+micro.y*b)+max(.00001,micro.z)*n);
 float3 R=reflect(-V,halfV);
 float nr=dot(n,R),nv=dot(n,V),vh=dot(V,halfV);
 if(nr>0 && nv>0 && vh>0){
  uint mirror=trace(start,R,eps,100000);
  // Outside captured geometry, estimate incident radiance from the local
  // hemisphere. Its miss samples already include the environment term.
  float3 incoming=environment(R,indirect/12);
  if(mirror!=0xffffffff){
   float3 h=pos(mirror),m=normal(mirror);
   if(dot(m,R)>0)m=-m;
   float e=max(.00001,h.z*.002);
   incoming=sunlight(mirror,h,m,-R,e,sunDir)+emission(mirror)+lamps(mirror,h,m,-R,e)+probe(mirror,h,m)+base(mirror)*ambient;
   if(controls.z>.5 && visible(h+m*e,L,e))incoming+=lit(mirror,h,m,L,-R);
   // Approximate unresolved secondary glossy transport at the hit.
   incoming+=rgb(attr.Load(16*mirror+8))*ambient;
  }
  float3 f=lerp(rgb(attr.Load(16*i+8)),1,pow(1-saturate(vh),5));
  float g=2*nr*nv/max(.00001,nr*sqrt(a2+(1-a2)*nv*nv)+nv*sqrt(a2+(1-a2)*nr*nr));
  float g1=2*nv/(nv+sqrt(a2+(1-a2)*nv*nv));
  float3 spec=incoming*f*saturate(g/max(1e-6,g1));
  c+=spec/max(1,dot(spec,float3(.2126,.7152,.0722))/4);
 }
 if(cfg.z>.5)c+=instrument(i,p,n,V,eps);
 c+=lamps(i,p,n,V,eps);
 c+=directEmission(i,p,n,V,eps);
 c=medium(i,p,c+emission(i));
 float exposure=asfloat(attr.Load(W*H*16+4));
 uint addr=4*W*H+16*i;
 if(ctl.x>0)c=lerp(asfloat(pixels.Load4(addr)).xyz,c,1/(1+ctl.x));
 pixels.Store4(addr,asuint(float4(c,1)));
 if(outputFlags.x>.5){pixels.Store(i*4,packHDR(c));return;}
 c*=exposure*exp2(ctl.y);
 c=c/(1+dot(c,float3(.2126,.7152,.0722)));
 uint3 q=round(255*pow(saturate(c),1/2.2));
 pixels.Store(4*i,q.x|(q.y<<8)|(q.z<<16)|0xff000000);
}

