RaytracingAccelerationStructure world:register(t0);
Texture2D<float4> base:register(t1);
Texture2D<float4> hud:register(t2);
RWTexture2D<float4> image:register(u0);
#ifdef LIT
Texture2D<float4> normalMap:register(t3);
Texture2D<float4> specMap:register(t4);
Texture2D<float3> emission:register(t5);
Texture2D<uint4> records:register(t6);
Texture2D<float4> glare:register(t7);
cbuffer Resolution:register(b0){uint2 renderSize;float2 jitter;uint rrEnabled;uint historyValid;}
RWTexture2D<float4> nativeColor:register(u2);
RWTexture2D<float> nativeDepth:register(u3);
RWTexture2D<float2> velocity:register(u4);
RWTexture2D<float4> resolved:register(u5);
RWTexture2D<float4> rrDiffuse:register(u6);
RWTexture2D<float4> rrSpecular:register(u7);
RWTexture2D<float4> rrNormal:register(u8);
RWTexture2D<float> rrDistance:register(u9);
StructuredBuffer<float4> oldVertices:register(t9);
StructuredBuffer<uint2> drawRanges:register(t10);
// Only unambiguous draws have a previous stream offset.
float2 reproject(uint vertex,float2 bary,float3 current,float focal){
 uint left=0,right=historyValid;
 while(left<right){
  uint mid=(left+right)/2;
  if(drawRanges[mid].x<=vertex)left=mid+1;else right=mid;
 }
 if(!left)return 0;
 uint2 span=drawRanges[left-1];
 if(span.y==0xffffffffu)return 0;
 uint i=span.y+(vertex-span.x);
 float3 old=oldVertices[i].xyz*(1-bary.x-bary.y)+oldVertices[i+1].xyz*bary.x+oldVertices[i+2].xyz*bary.y;
 if(old.z<=.025 || abs(old.z-current.z)>.25*current.z)return 0;
 float2 mv=(old.xy/old.z-current.xy/current.z)*float2(focal,-focal)*renderSize/float2(3840,2160);
 return all(abs(mv)<renderSize*.25)?mv:0;
}
uint2 sourcePixel(uint2 q){return q;}
uint renderIndex(uint2 q){return q.y*3840+q.x;}
static const uint pixels=3840*2160;
RWByteAddressBuffer hdr:register(u1);
uint2 pack(float3 a,uint m){
 uint3 h=f32tof16(clamp(a,0,60000));
 return uint2(h.x|(h.y<<16),h.z|(m<<16));
}
float3 unpack(uint2 h){return f16tof32(uint3(h.x,h.x>>16,h.y)&65535);}
Texture2D<float3> skyLayer:register(t8);
static const uint solarOffset=8*(pixels+3*960*540);
static const uint idsOffset=solarOffset+48;
static const uint diffuseOffset=idsOffset+4*pixels;
bool emptySurface(uint2 p){
 return !any(normalMap[p])&&!any(base[p])&&!any(specMap[p]);
}
// Reduce bright background samples only. Require a resolved disc rather
// than treating individual stars or the brightest station lamp as a sun.
float lensPixels(){
 float f=asfloat(records[uint2((36*68*120*2)%1024+1,(36*68*120*2)/1024)].w);
 return f>300 && f<30000?f:1870.615;
}
groupshared float4 moments[256];
groupshared float4 spectra[256];
groupshared float3 emitters[256];
[numthreads(256,1,1)]
void solar(uint tid:SV_GroupIndex,uint3 group:SV_GroupID){
 float focal=lensPixels();
 float4 sum=0;float4 radiance=0;float3 energy=0;
 for(uint i=tid;i<240*135;i+=256){
  uint2 p=uint2(i%240,i/240)*16+8;
  float3 col=min(1000,skyLayer[p]);
  if(!emptySurface(p)){energy+=min(emission[p],4);continue;}
  radiance.w+=1;
  if(max(col.x,max(col.y,col.z))<1)continue;
  // Reject isolated stars before computing the disc moments.
  float3 adjacent=skyLayer[p+uint2(4,0)];
  if(max(adjacent.x,max(adjacent.y,adjacent.z))<.8)continue;
  float2 q=(float2(p)-float2(1920,1080))/focal;
  sum+=float4(q,dot(q,q),1);
  radiance.xyz+=col;
 }
 moments[tid]=sum;spectra[tid]=radiance;emitters[tid]=energy;
 GroupMemoryBarrierWithGroupSync();
 for(uint stride=128;stride;stride>>=1){
  if(tid<stride){moments[tid]+=moments[tid+stride];spectra[tid]+=spectra[tid+stride];emitters[tid]+=emitters[tid+stride];}
  GroupMemoryBarrierWithGroupSync();
 }
 if(tid==0){
  float count=moments[0].w;
  float3 m=moments[0].xyz/max(1,count);
  float radius=sqrt(count/3.141593)*16/focal;
  float spread=max(0,m.z-dot(m.xy,m.xy));
  bool visible=count>=12 && spread<radius*radius*1.6;
  hdr.Store4(solarOffset,asuint(float4(normalize(float3(m.x,-m.y,1)),visible?radius:0)));
  // Fade out hangar fill as the sky occupies more of the view.
  float space=smoothstep(.025,.22,spectra[0].w/(240*135));
  // Low-frequency estimate for transport beyond the captured geometry.
  float3 mean=emitters[0]/(240*135);
  hdr.Store4(solarOffset+32,asuint(float4(mean,0)));
  hdr.Store4(solarOffset+16,asuint(float4(spectra[0].xyz/max(1,count),space)));
 }
}
static const uint grid=0,lamps=36*68*120*32;
uint4 read4(uint addr){return records[uint2((addr>>4)&1023,addr>>14)];}
bool blocked(float3 p,float3 l,float t){
 RayDesc r={p,.0002,l,t};
 RayQuery<RAY_FLAG_FORCE_OPAQUE|RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
 q.TraceRayInline(world,0,255,r);while(q.Proceed()){}
 return q.CommittedStatus()==COMMITTED_TRIANGLE_HIT;
}
#endif
[numthreads(8,8,1)]
void main(uint2 p:SV_DispatchThreadID){
#ifdef LIT
 uint2 dstPixel=p; if(any(p>=renderSize))return; p=sourcePixel(p);
 // No surface material means this ray cannot contribute a primitive or bounce.
 if(rrEnabled)velocity[dstPixel]=0;
 if(emptySurface(p)){
   float3 sky=min(skyLayer[p],60000);
   sky*=1+2*smoothstep(1,4,max(sky.r,max(sky.g,sky.b)));
   uint idx=dstPixel.y*3840+dstPixel.x;
   hdr.Store(idsOffset+4*idx,0);
   hdr.Store2(diffuseOffset+8*idx,uint2(0,0));
   hdr.Store2(8*idx,pack(sky,0));
   return;
 }
 float3 d=float3((p.x+.5-1920)/lensPixels(),(1079.5-p.y)/lensPixels(),1);
#else
 float2 uv=(p+.5)/float2(3840,2160);
 float3 d=float3((2*uv.x-1)/.97427863,(1-2*uv.y)/1.7320508,1);
 #endif
 RayDesc r={float3(0,0,0),.025,d,1e7};
 RayQuery<RAY_FLAG_FORCE_OPAQUE> hit;
 hit.TraceRayInline(world,0,255,r);while(hit.Proceed()){}
 #ifdef LIT
 float3 rgb=emptySurface(p)?min(skyLayer[p],60000):0;
 float4 star=asfloat(read4(lamps));
 float3 intensity=asfloat(read4(lamps+16)).rgb;
 float disk=smoothstep(1,4,max(rgb.r,max(rgb.g,rgb.b)));
 rgb*=1+disk*2;
 float distanceZ=0;
 float3 diffuseExit=0;uint primitive=0;
#else
 float3 rgb=float3(.01,.02,.03);
#endif
 if(hit.CommittedStatus()==COMMITTED_TRIANGLE_HIT
#ifdef LIT
    && !emptySurface(p)
#endif
 ){
#ifdef LIT
 primitive=hit.CommittedPrimitiveIndex()+1;
 float z=hit.CommittedRayT();distanceZ=min(z,65000);
 if(rrEnabled && historyValid)velocity[dstPixel]=reproject((primitive-1)*3,hit.CommittedTriangleBarycentrics(),d*z,lensPixels());
 float3 dir=d;
 float2 u=normalMap[p].yz-.5;
 float h=dot(u,u);
 float3 n=float3(u*sqrt(max(0,16-64*h)),8*h-1);
 float3 b=base[p].rgb,v=-normalize(dir),pos=dir*z;
 // Material flags from the engine directional pass.
 uint flags=uint(base[p].a*255+.5);
 float3 reflectance=specMap[p].rgb;
 if((flags&64) && !(flags&128))reflectance=reflectance.rrr;
 float3 e=emission[p];
 float rough=max(.08,normalMap[p].x);
 float farWeight=smoothstep(5,15,z);
 
 float space=asfloat(hdr.Load(solarOffset+28));
 // Keep emissive details and solar highlights separate from ambient fill.
 
 // Roll off bright strips without shifting their hue or dimming cockpit indicators.
 float3 litEmission=e*lerp(3.2,1.35,space*farWeight);
 float emissionPeak=max(litEmission.r,max(litEmission.g,litEmission.b));
 litEmission/=1+farWeight*(.52+.22*emissionPeak);
 // No constant ambient term. Indirect transport is added in finish.
 float3 color=litEmission;
 diffuseExit=e*3.2;
 float3 localLight=0;
 uint slice=uint(clamp(2*log2(z)+8,0,35));
 uint cell=grid+32*((slice*68+p.y/32)*120+p.x/32);
 float3 origin=pos+n*max(.0005,z*.00005);
 float4 solarData=asfloat(hdr.Load4(solarOffset));
 bool directional=star.w>0 && space>0;
 float3 sun=directional?star.xyz:solarData.xyz;
 float ns=dot(n,sun);
 if(!(flags&4) && (directional || solarData.w>0) && ns>0 && !blocked(origin,sun,30000)){
   float3 flux=asfloat(hdr.Load3(solarOffset+16));
   float3 tint=flux/max(.001,max(flux.r,max(flux.g,flux.b)));
   tint*=smoothstep(.001,.012,solarData.w);
   if(directional)tint=intensity*lerp(2.4,1,smoothstep(4,9,z))*(space/(3.141593*1.6));
   float3 H=normalize(v+sun);
   float nh=saturate(dot(n,H)),nv=saturate(dot(n,v));
   // Broaden subpixel highlights using the local spread of normals.
   float2 du=normalMap[min(p+uint2(1,0),uint2(3839,2159))].yz-normalMap[p].yz;
   float2 dv=normalMap[min(p+uint2(0,1),uint2(3839,2159))].yz-normalMap[p].yz;
   float variance=min(.08,4*(dot(du,du)+dot(dv,dv)));
   float a2=min(1,rough*rough*rough*rough+.25*solarData.w*solarData.w+variance);
   float den=1+(a2-1)*nh*nh;
   float vis=.5/max(.0001,ns*sqrt(a2+(1-a2)*nv*nv)+nv*sqrt(a2+(1-a2)*ns*ns));
   float3 F=lerp(reflectance,1,pow(1-saturate(dot(v,H)),5));
   diffuseExit+=tint*ns*b*(1-F)*1.6;
   color+=tint*ns*(b*(1-F)+F*a2*vis/max(1e-8,den*den))*1.6;
 }
 [loop]for(uint j=0;j<8;j++){
   uint id=read4(cell+16*(j/4))[j%4];if(!id)break;
   float4 light=asfloat(read4(lamps+32*id));
   float4 power=asfloat(read4(lamps+32*id+16));
   if(z>12 && length(light.xyz)<6)continue;
   float4 cone=asfloat(read4(lamps+16*(8194+id)));
   bool area=cone.w==-1||cone.w==-2;
   if(area){
    float4 ext=asfloat(read4(lamps+16*(12291+id)));
    float3 offset=origin-light.xyz;
    if(cone.w==-2&&dot(offset,cross(cone.xyz,ext.xyz))<0)continue;
    light.xyz+=cone.xyz*clamp(dot(offset,cone.xyz)/max(.000001,dot(cone.xyz,cone.xyz)),-1,1);
    light.xyz+=ext.xyz*clamp(dot(offset,ext.xyz)/max(.000001,dot(ext.xyz,ext.xyz)),-1,1);
    light.w=ext.w;
   }
   float3 delta=light.xyz-origin;
   float dist=length(delta);
   float3 l=delta/max(.0001,dist);
   float nl=dot(n,l);
   float whiteRatio=smoothstep(.28,.50,min(power.x,min(power.y,power.z))/max(.001,max(power.x,max(power.y,power.z))));
   float neutral=whiteRatio*(1-space);
   light.w*=lerp(1,.50,space*smoothstep(3,8,z)*(1-(1-whiteRatio)*smoothstep(20,50,z)));
   if(nl<=0||dist>=light.w)continue;

   // Match the squared-distance falloff used by the grid and the volume pass.
   float atten=saturate(1-dot(delta,delta)/(light.w*light.w));
   bool spot=any(cone.xyz)&&!area;
   if(spot){
    float outer=f16tof32(asuint(cone.w)),inner=f16tof32(asuint(cone.w)>>16);
    float2 profile=asfloat(read4(lamps+16*(12291+id))).xy;
    if(dist<profile.x)continue;
    float angular=saturate((-dot(l,cone.xyz)-outer)/max(.0001,inner-outer));
    float rangeRatio=max(dist,power.w)/light.w;
    atten=saturate(1-pow(rangeRatio,4))*pow(angular,max(.01,profile.y*.5));
    if(atten<=0)continue;
   }
   // V204 station166.hlsli: correlated Smith visibility and rough diffuse.
   // Representative point on a spherical emitter nearest the reflected ray.
   float3 reflected=reflect(-v,n);
   float3 toRay=reflected*max(0,dot(delta,reflected))-delta;
   // A spot's attenuation radius overstates its visible aperture.
   float aperture=spot?.05:1;
   float sphereWeight=smoothstep(6,15,z)*(1-space)*(1-smoothstep(.32,.63,rough));
   float3 specDelta=delta+toRay*min(.95,power.w/max(.001,length(toRay)))*sphereWeight*aperture;
   float3 halfVector=normalize(normalize(specDelta)+v);
   float nh=saturate(dot(n,halfVector)), nv=saturate(dot(n,v));
   float lh=saturate(dot(normalize(specDelta),halfVector));
   float a2=rough*rough*rough*rough;
   float spread=min(1,a2+lerp(.005,.12,smoothstep(6,15,z)*(1-space))*power.w*power.w/max(.001,dist*dist));
   float den=nh*nh*(spread-1)+1;
   float3 f=lerp(reflectance,1,pow(1-lh,5));
   float visibility=.5/max(.00001,nl*sqrt(a2+(1-a2)*nv*nv)+nv*sqrt(a2+(1-a2)*nl*nl));
   float edge=2*rough*lh*lh-.5;
   float diffuse=(1+edge*pow(1-nv,5))*(1+edge*pow(1-nl,5));
   float3 spec=f*spread*visibility/max(1e-9,den*den);
   // Taper diffuse spill faster than the directional specular lobe.
   float surface=smoothstep(5,12,z);
   float stationLamp=smoothstep(3.2,4.2,length(light.xyz))*smoothstep(3.2,5,dist);
   float nearGain=lerp(lerp(.002,.007,space),.10,stationLamp*(1-space));
   float diffuseScale=lerp(1,lerp(lerp(.028*atten,.24,neutral),lerp(.24*sqrt(saturate(atten)),1,neutral),smoothstep(55,130,z)),surface*(1-space));
   float3 brdf=b*(1-f)*diffuse*diffuseScale+spec*lerp(2,lerp(lerp(4.5,.5,neutral),1,space),surface);
   if(spot)brdf=b*(1-f)*diffuse+spec*lerp(1,.55,surface);
   float spotGain=.0024*lerp(1,lerp(.14,.55,smoothstep(35,100,dist)),whiteRatio);
   float pointGain=lerp(.004+.14*neutral*smoothstep(3,14,dist),lerp(.065,.14,(1-whiteRatio)*smoothstep(20,50,z)),space);
   // Long throw white floodlights: reduce range spill independently of coloured guidance.
   float flood=whiteRatio*smoothstep(30,90,z)*smoothstep(8,28,dist)*space;
   float gain=area?.001:spot?lerp(.00075,spotGain,surface):lerp(nearGain,pointGain,surface);
   gain*=lerp(1,spot?.14:.09,flood);
   float3 contribution=brdf*power.rgb*nl*atten*atten*gain/(max(dist*dist,power.w*power.w)+.001);
   if(spot)contribution/=1+whiteRatio*smoothstep(60,130,z)*max(contribution.r,max(contribution.g,contribution.b))*2;
   float importance=max(contribution.x,max(contribution.y,contribution.z));
   if(importance<.00012)continue;
   // Stratified visibility over the projected source. A point has a single ray.
   float radius=power.w;
   if(area || (radius>.02 && radius>.003*dist && dist>radius)){
     float3 axis=normalize(cross(l,abs(l.z)<.95?float3(0,0,1):float3(1,0,0)));
     float3 other=cross(l,axis);
     float3 center=asfloat(read4(lamps+32*id)).xyz;
     float3 extent=area?asfloat(read4(lamps+16*(12291+id))).xyz:0;
     float visible=0;
     uint samples=z>12 || importance<.003?2:4;
     [loop]for(uint s=0;s<samples;s++){
       uint corner=samples==2?s*3:s;
       float2 rect=float2(corner&1,corner>>1)-.5;
       float3 target=area?center+cone.xyz*rect.x+extent*rect.y:
                           light.xyz+radius*(aperture*(axis*rect.x+other*rect.y)-l*sqrt(1-.5*aperture*aperture));
       float3 segment=target-origin;
       float reach=length(segment);
       if(reach>.001 && dot(n,segment)>0 && !blocked(origin,segment/reach,max(.0003,reach-(area?max(.0005,power.w):.0005))))visible+=1.0/samples;
     }
     contribution*=visible;
   }else if(dist>radius+.001 && blocked(origin,l,dist-radius))continue;
   float3 diffuseBRDF=b*(1-f)*diffuse*(spot?1:diffuseScale);
   diffuseExit+=contribution*saturate(diffuseBRDF/max(brdf,1e-8))*lerp(1,lerp(.85,.18,farWeight),space);
   localLight+=contribution*lerp(1,lerp(.85,.18,farWeight),space);
 }
 // Soft shoulder retains the hue of overlapping lamp clusters.
 // Compress the sum of overlapping lamps, leaving low-level diffuse light intact.
 float lampPeak=max(localLight.x,max(localLight.y,localLight.z));
 float shoulder=lerp(.24,lerp(.94,2.4,space),farWeight);
 // A gentler shoulder keeps differences between overlapping sources visible.
 float floodMix=smoothstep(.35,.68,min(localLight.x,min(localLight.y,localLight.z))/max(.001,lampPeak))*smoothstep(30,90,z);
 float compression=1+shoulder*lampPeak;
 rgb=color+localLight*lerp(rsqrt(compression),rcp(compression),space);
 rgb=lerp(rgb,color+localLight/(1+2.8*lampPeak),floodMix*space);
#else
   float3 pos=d*hit.CommittedRayT();
   float3 n=float3(0,0,-1);
   float3 l=float3(0,1,-1)-pos;
   RayDesc shadow={pos+.001*n,.001,normalize(l),length(l)};
   RayQuery<RAY_FLAG_FORCE_OPAQUE|RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
   q.TraceRayInline(world,0,255,shadow);while(q.Proceed()){}
   float f=q.CommittedStatus()==COMMITTED_TRIANGLE_HIT?0:saturate(dot(n,normalize(l)));
   rgb=base[p].rgb*(.12+.85*f);
#endif
 }
#ifdef LIT
 // Remote terrain can exceed the capture and primary ray range. Use
 // its material channels even when there is no local triangle to shade.
 if((!primitive || distanceZ>=30000) && !emptySurface(p)){
   float2 enc=normalMap[p].yz-.5;
   float h2=dot(enc,enc);
   float3 normal=float3(enc*sqrt(max(0,16-64*h2)),8*h2-1);
   float3 irradiance=star.w>0?intensity*saturate(dot(normal,star.xyz))/3.141593:0;
   float3 terrain=base[p].rgb*irradiance+emission[p];
   rgb=max(rgb,terrain);
 }
 uint sampleIndex=dstPixel.y*3840+dstPixel.x;
 hdr.Store(idsOffset+4*sampleIndex,primitive);
 hdr.Store2(diffuseOffset+8*sampleIndex,pack(diffuseExit,0));
 hdr.Store2(8*sampleIndex,pack(rgb,f32tof16(distanceZ)));
#else
 float4 ui=hud[p];

 image[p]=float4(lerp(rgb,ui.rgb,ui.a),1);
#endif
}

#ifdef LIT
groupshared float4 cabinFlux[64];
[numthreads(8,8,1)]
void glow(uint2 p:SV_DispatchThreadID){
 float focal=lensPixels();
 // Average a dense fixed grid before any partial group exits.
 uint lane=(p.y%8)*8+p.x%8;
 float4 sampleSum=0;
 [unroll]for(uint j=0;j<4;j++){
   uint2 q=((p%8)*2+uint2(j%2,j/2))*uint2(240,135)+uint2(120,67);
   uint index=renderIndex(q);
   float depth=f16tof32(hdr.Load(8*index+4)>>16);
   if(depth>.025 && depth<5)
     sampleSum+=float4(min(.24,unpack(hdr.Load2(diffuseOffset+8*index))),1);
 }
 cabinFlux[lane]=sampleSum;
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(uint stride=32;stride>0;stride>>=1){
   if(lane<stride)cabinFlux[lane]+=cabinFlux[lane+stride];
   GroupMemoryBarrierWithGroupSync();
 }
 if(any(p*4>=renderSize))return;
 float3 light=0;
 [unroll]for(uint y=0;y<4;y++)[unroll]for(uint x=0;x<4;x++){
   float3 col=unpack(hdr.Load2(8*((4*p.y+y)*3840+4*p.x+x)));
   light+=clamp(col-1,0,7);
 }
 uint cell=p.y*960+p.x;
 hdr.Store2(8*(pixels+cell),pack(light/16,0));
 // Bounce from observed surfaces only. Reject hidden hits with unrelated material.
 uint2 px=sourcePixel(4*p+2);
 uint i=(4*p.y+2)*3840+4*p.x+2;
 float z=f16tof32(hdr.Load2(8*i).y>>16);
 float3 bounce=0;
 float3 averageEmission=asfloat(hdr.Load3(solarOffset+32));
 float sceneSpace=asfloat(hdr.Load(solarOffset+28));
 // Only relax the path clamp for distant exterior receivers.
 float outdoorReceiver=sceneSpace*smoothstep(30,75,z)*(1-smoothstep(15000,30000,z));
 float3 indirectLimit=min(averageEmission,.05)*lerp(lerp(.75,2.4,smoothstep(6,35,z)),lerp(.085,.006,smoothstep(5,15,z)),sceneSpace);
 // Estimate cabin bounce from directly lit nearby surfaces.
 if(z<5 && z>0 && sceneSpace>0){
   float3 primary=unpack(hdr.Load2(8*i));
   float shadow=1-smoothstep(.001,.025,max(primary.r,max(primary.g,primary.b)));
   indirectLimit+=shadow*sceneSpace*.38*cabinFlux[0].rgb/max(64,cabinFlux[0].w);
 }
 // Vary radial strata and limit isolated bright hits on dim walls.
 bool dimWall=z>5 && max(light.r,max(light.g,light.b))<.1;
 uint paths=z>12?4:12;
 if(z>0){
   float2 u=normalMap[px].yz-.5;
   float h=dot(u,u);
   float3 n=float3(u*sqrt(max(0,16-64*h)),8*h-1);
   float3 pos=float3((px.x+.5-1920)/focal,(1079.5-px.y)/focal,1)*z;
   
   [loop]for(uint j=0;j<paths;j++){
     float3 throughput=1,origin=pos,normal=n;
     [loop]for(uint depth=0;depth<(z>12?2:3);depth++){
       float3 t=normalize(cross(normal,abs(normal.z)<.95?float3(0,0,1):float3(1,0,0)));
       float3 b=cross(t,normal);
       float st,ct;
       float seed=frac(dot(p,float2(.754877,.56984))+j*.381966);
       // Decorrelate subsequent directions without frame-dependent noise.
       uint hash=(cell*747796405u+j*2891336453u+depth*277803737u);
       hash=(hash^(hash>>16))*2246822519u;
       hash=(hash^(hash>>13))*3266489917u;
       hash^=hash>>16;
       if(dimWall)seed=frac(dot(p,float2(.754877,.56984))+j*.618034);
       sincos(6.283185*(depth?(hash&65535u)/65536.0:seed),st,ct);
       float k=depth?(hash>>16)/65536.0:(j+(dimWall?frac(dot(p,float2(.319,.847))):.5))/paths;
       float bias=max(.0006,origin.z*.0001);
       RayDesc r={origin+normal*bias,bias,(ct*t+st*b)*sqrt(k)+normal*sqrt(1-k),2400};
       RayQuery<RAY_FLAG_FORCE_OPAQUE> q;
       q.TraceRayInline(world,0,255,r);while(q.Proceed()){}
       if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT){bounce+=throughput*indirectLimit;break;}
       float3 hit=r.Origin+r.Direction*q.CommittedRayT();
       
       if(hit.z<=0){bounce+=throughput*indirectLimit;break;}
       float2 uv=hit.xy/hit.z*float2(focal,-focal)+float2(1920,1080);
       if(any(uv<0)||any(uv>=float2(3840,2160))){bounce+=throughput*indirectLimit;break;}
       uint2 samplePx=uint2(uv);
       uint dst=renderIndex(samplePx);
       if(hdr.Load(idsOffset+4*dst)!=q.CommittedPrimitiveIndex()+1){
         // Hidden secondary surfaces lack material samples. Use only a
         // low-frequency estimate of reflected radiance for nearby cabin hits.
         if(z<5 && sceneSpace>0 && hit.z<5)bounce+=throughput*indirectLimit;
         break;
       }
       float2 enc=normalMap[samplePx].yz-.5;
       float h2=dot(enc,enc);
       normal=float3(enc*sqrt(max(0,16-64*h2)),8*h2-1);
       if(dot(normal,r.Direction)>=0)break;
       float3 radiance=unpack(hdr.Load2(diffuseOffset+8*dst));
       float peak=max(radiance.r,max(radiance.g,radiance.b));
       float limit=dimWall?.085:lerp(.8,.42,smoothstep(6,15,z));
       if(outdoorReceiver>0 && hit.z>20){
         float3 source=emission[samplePx];
         float luminous=smoothstep(.02,.35,max(source.r,max(source.g,source.b)));
         limit+=outdoorReceiver*(dimWall?.08:1.35)*luminous;
       }
       bounce+=throughput*radiance/max(1,peak/limit);
       // Cosine PDF cancels Lambertian cosine / pi.
       uint mat=uint(base[samplePx].a*255+.5);
       float3 specular=specMap[samplePx].rgb;
       if((mat&64) && !(mat&128))specular=specular.rrr;
       throughput*=saturate(base[samplePx].rgb)*(1-saturate(specular));
       if(max(throughput.r,max(throughput.g,throughput.b))<.001)break;
       origin=hit;
     }
   }
 }
 // Integrate clipped light volumes along this ray. Each logarithmic slice
 // owns a disjoint interval. Stop before opaque geometry, including the cabin.
 float3 scatter=0;
 if(z>6){
   float3 dir=float3((px.x+.5-1920)/focal,(1079.5-px.y)/focal,1);
   float len=length(dir);
   dir/=len;
   [loop]for(uint slab=13;slab<36;slab++){
     float low=exp2(slab*.5-4);
     if(low>=z)break;
     float high=min(z,low*1.41421356);
     uint4 candidates=read4(32*((slab*68+px.y/32)*120+px.x/32));
     [unroll]for(uint k=0;k<4;k++){
       uint id=candidates[k];
       if(!id)break;
       float4 lamp=asfloat(read4(lamps+32*id));
       if(dot(lamp.xyz,lamp.xyz)<36)continue;
       float along=dot(lamp.xyz,dir);
       float3 perp=lamp.xyz-dir*along;
       float d2=dot(perp,perp);
       float r2=.25*lamp.w*lamp.w;
       if(d2>=r2)continue;
       float extent=sqrt(r2-d2);
       float lo=max(low*len-along,-extent),hi=min(high*len-along,extent);
       if(hi<=lo)continue;
       float4 power=asfloat(read4(lamps+32*id+16));
       if(any(asfloat(read4(lamps+16*(8194+id))).xyz))continue;
       float width=sqrt(d2+power.w*power.w+.1);
       float integral=(atan(hi/width)-atan(lo/width))/width;
       float fade=1-d2/r2;
       float3 energy=power.rgb*integral*fade*fade;
       if(max(energy.x,max(energy.y,energy.z))<45)continue;
       // Shadow the dominant contribution along the clipped segment.
       float3 midpoint=dir*(along+.5*(lo+hi));
       float3 toward=lamp.xyz-midpoint;
       float reach=length(toward);
       if(reach>power.w+.001 && blocked(midpoint,toward/reach,reach-power.w))continue;
       scatter+=energy;
     }
   }
 }
 hdr.Store2(8*(pixels+2*960*540+cell),pack(scatter*.000002/(1+.00004*max(scatter.x,max(scatter.y,scatter.z))),0));
 hdr.Store2(8*(pixels+960*540+cell),pack(bounce/paths,f32tof16(min(z,65000))));
}
// Filter the indirect buffer before reconstruction. Keep original depth
// for the full resolution bilateral gather. No colour samples from the HUD.
static const uint filteredOffset=diffuseOffset+8*pixels;
[numthreads(8,8,1)]
void filterGI(uint2 p:SV_DispatchThreadID){
 if(p.y>=540)return;
 uint cell=p.y*960+p.x;
 uint2 raw=hdr.Load2(8*(pixels+960*540+cell));
 float z=f16tof32(raw.y>>16);
 if(z>5 && z<30000){
  float2 n=normalMap[p*4+2].yz;
  float3 sum=0;
  float weight=0;
  [loop]for(int y=-5;y<=5;y++)[loop]for(int x=-5;x<=5;x++){
   int2 q=clamp(int2(p)+int2(x,y),0,int2(959,539));
   uint2 v=hdr.Load2(8*(pixels+960*540+q.y*960+q.x));
   float dz=abs(f16tof32(v.y>>16)-z)/z;
   float2 dn=normalMap[q*4+2].yz-n;
   float3 bounce=unpack(v);
   float w=saturate(1-20*dz)*exp2(-.042*(x*x+y*y)-72*dot(dn,dn));
   w/=1+35*max(bounce.r,max(bounce.g,bounce.b));
   sum+=w*bounce;weight+=w;
  }
  raw=pack(sum/max(.00001,weight),raw.y>>16);
 }
 hdr.Store2(filteredOffset+8*cell,raw);
}
[numthreads(8,8,1)]
void finish(uint2 p:SV_DispatchThreadID){
 float focal=lensPixels();
 uint i=p.y*3840+p.x;
 if(any(p>=renderSize))return; uint2 low=p; p=sourcePixel(p);
 uint2 h=hdr.Load2(i*8);
 float3 c=unpack(h);
 float space=asfloat(hdr.Load(solarOffset+28));
 float3 bloom=0,gi=0,volume=0;
 float weight=0,fogWeight=0;
 float2 centerNormal=normalMap[p].yz;
 float z=max(.001,f16tof32(h.y>>16));
 [unroll]for(int y=-2;y<=2;y++)[unroll]for(int x=-2;x<=2;x++){
  int2 s=clamp(int2(low/4)+int2(x,y),0,int2(renderSize/4)-1);
  uint2 sampleGI=hdr.Load2(filteredOffset+8*(s.y*960+s.x));
  float w=saturate(1-abs(f16tof32(sampleGI.y>>16)-z)*25/z)*(3-abs(y))*(3-abs(x));
  if(z>6){
   uint2 fog=hdr.Load2(8*(pixels+2*960*540+s.y*960+s.x));
   volume+=unpack(fog)*w;
   
  }
  float2 dn=centerNormal-normalMap[sourcePixel(4*s+2)].yz;
  float edge=rcp(1+96*dot(dn,dn));
  gi+=unpack(sampleGI)*w*edge;
  weight+=w*edge;
  fogWeight+=w;

  bloom+=unpack(hdr.Load2(8*(pixels+s.y*960+s.x)))*((3-abs(y))*(3-abs(x)));
 }
 gi/=max(.001,weight);
 
 // Attenuate indirect spill on nearby surfaces, leaving emission and HUD intact.
 float exterior=smoothstep(5,12,z);
 // Retain measured bounce illumination in shadowed cabin recesses.
 float cabinShadow=space*(1-smoothstep(5,12,z))*step(.025,z)*(1-smoothstep(.001,.025,max(c.r,max(c.g,c.b))));
 gi*=lerp(lerp(.47,1,space),1,exterior)*(1+1.5*cabinShadow);
 c+=lerp(.065,.012,space)*volume/max(.001,fogWeight)+bloom*lerp(.0009,.0025,exterior);
 // Metals have almost no diffuse albedo. Reflect the previous, immutable
 // direct-light pass. For off-screen or hidden hits use diffuse irradiance.
 float3 f0=specMap[p].rgb;
 uint flags=uint(base[p].a*255+.5);
 if((flags&64) && !(flags&128))f0=f0.rrr;
 // Preserve incident variation on station metal, even when the mirror ray misses.
 float wall=(1-space)*smoothstep(12,65,z);
 // Resolve sub-tile occlusion on the full-resolution receiver before applying GI.
 if(wall>0){
   float3 viewRay=float3((p.x+.5-1920)/focal,(1079.5-p.y)/focal,1);
   float2 encN=centerNormal-.5;
   float n2=dot(encN,encN);
   float3 N=float3(encN*sqrt(max(0,16-64*n2)),8*n2-1);
   float occ=0,curvature=0;
   [unroll]for(int k=0;k<4;k++){
     int2 shift=(k<2?int2(5,0):int2(0,5))*(k%2?1:-1);
     int2 q=clamp(int2(p)+shift,0,int2(3839,2159));
     float dz=f16tof32(hdr.Load(8*renderIndex(q)+4)>>16)-z;
     // Signed change of the shading normal distinguishes raised seams
     // from grooves even when both share a single depth plane.
     int2 adjacent=clamp(int2(p)+shift/5,0,int2(3839,2159));
     float2 dn=normalMap[adjacent].yz-centerNormal;
     curvature+=dot(dn,float2(shift.x,-shift.y)*.8)*(1-smoothstep(.01,.04,abs(dz)/z));
     float3 delta=viewRay*dz+float3(float2(shift)*float2(1,-1)*(z+dz)/focal,0);
     occ+=saturate(dot(N,delta)/max(.001,length(delta))-.08)*(1-smoothstep(.01,.06,abs(dz)/z));
   }
   float exposed=smoothstep(.04,.55,curvature);
   float cavity=smoothstep(.04,.55,-curvature);
   gi*=lerp(1,exp2(-1.7*occ*(1-exposed)-1.4*cavity)*(1+2*exposed),wall);
 }
 float reflectionDistance=0;
 float3 diffuseGI=base[p].rgb*(1-saturate(f0))*gi;
 c+=diffuseGI*(1+wall*2.7);
 if(z>.025 && max(f0.r,max(f0.g,f0.b))>(z<5?.035:.06)){
   float3 dir=float3((p.x+.5-1920)/focal,(1079.5-p.y)/focal,1);
   float2 u=normalMap[p].yz-.5;
   float h=dot(u,u);
   float3 n=float3(u*sqrt(max(0,16-64*h)),8*h-1);
   float3 v=-normalize(dir);
   float3 l=reflect(-v,n);
   float rough=normalMap[p].x;
   float farWeight=smoothstep(5,15,z);
   float3 environment=gi*(1+wall*2.2);
   float3 rad=environment;
   if(rough<.75 && dot(n,v)>0){
     float eps=max(.0006,z*.0001);
     RayDesc r={dir*z+n*eps,eps,l,lerp(15,2400,farWeight)};
     RayQuery<RAY_FLAG_FORCE_OPAQUE> q;
     q.TraceRayInline(world,0,255,r);while(q.Proceed()){}
     if(q.CommittedStatus()==COMMITTED_TRIANGLE_HIT){
       reflectionDistance=q.CommittedRayT();
       float3 hit=r.Origin+l*reflectionDistance;
       float2 uv=hit.xy/max(.001,hit.z)*float2(focal,-focal)+float2(1920,1080);
       if(hit.z>0 && !(z>12 && hit.z<6) && all(uv>=0)&&all(uv<float2(3840,2160))){
         uint2 reflected=hdr.Load2(8*renderIndex(uint2(uv)));
         if(hdr.Load(idsOffset+4*renderIndex(uint2(uv)))==q.CommittedPrimitiveIndex()+1)
           rad=lerp(environment,min(4,unpack(reflected)),.82*(1-smoothstep(.15,.75,rough)));
       }
     }
   }
   float3 fresnel=lerp(f0,1,pow(1-saturate(dot(n,v)),5));
   c+=rad*fresnel*(1-.5*rough);
 }
 // Lower the shadow toe before compositing transparent instruments.
 float luminance=dot(c,float3(.2126,.7152,.0722));
 // Deepen dim indoor surfaces while retaining lamp cores and bright reflections.
 float station=(1-space)*smoothstep(12,65,z);
 // Raise the shadow response without adding a black-level offset.
 c*=1+2*station/(1+64*luminance);
 
 c*=lerp(lerp(.59,1,station),1.04,smoothstep(.005,.31,luminance));
 float4 ui=hud[p];
 bool openSky=z<=.001 && emptySurface(p);

 // Glare from distant lights cannot cross an opaque near-field hit.
 if(z>6||z<=.001){
   float3 g=glare[p].rgb;
   c+=g*g*.85*(z<=.001?1:smoothstep(6,12,z));
 }
 // Suppress the low radiance pedestal after glare, before UI.
 if((z<=.001||z>=30000)&&!emptySurface(p))c+=.48*glare[p].a*glare[p].a;
 // Restore the compressed exterior emitter core only on the visible surface.
 // This display adjustment cannot feed the cockpit reflection or bloom passes.
 float outdoorSurface=space*smoothstep(30,75,z)*(1-smoothstep(15000,30000,z));
 if(outdoorSurface>0){
   float3 source=emission[p];
   float guidance=smoothstep(.1,.32,1-min(source.r,min(source.g,source.b))/max(.001,max(source.r,max(source.g,source.b))));
   c+=outdoorSurface*guidance*source*1.25/(1+.35*max(source.r,max(source.g,source.b)));
 }
 // Reduce broad saturated spill on station surfaces. Keep small emitters and HUD independent.
 if(z>12 && z<30000){
   float m=max(c.r,max(c.g,c.b));
   float neutral=smoothstep(.35,.68,min(c.r,min(c.g,c.b))/max(.001,m));
   float hot=smoothstep(.06,.3,c.r)*smoothstep(.42,.75,(c.r-c.g)/max(.001,m));
   float extent=smoothstep(12,65,z);
   float3 lit=emission[p];
   float lamp=smoothstep(.12,1.5,max(lit.r,max(lit.g,lit.b)));
   c*=1-.76*hot*wall*(1-.8*lamp);
   c/=1+extent*neutral*(1-.85*lamp)*max(0,m-.16)*1.65;
 }
 float peakScene=max(c.r,max(c.g,c.b));
 float colored=(z>30 && z<30000)?smoothstep(.25,.65,1-min(c.r,min(c.g,c.b))/max(.0001,peakScene)):0;
 c*=lerp(smoothstep(.00035,lerp(.003,.009,space*(1-colored)*smoothstep(0,1,abs(z-3)/6)),peakScene),1,cabinShadow);
 // Retain measured chromatic scatter around the resolved stellar disc.
 float largeHalo=0;
 float4 disc=asfloat(hdr.Load4(solarOffset));
 if(z<=.001 && disc.w>0 && emptySurface(p)){
   float3 ray=normalize(float3((p.x+.5-1920)/focal,(1079.5-p.y)/focal,1));
   float radius=length(ray-disc.xyz)/disc.w;
   // Use visible area so distant stars keep their existing falloff.
   largeHalo=smoothstep(32,90,disc.w*focal)*(1-smoothstep(2,4.8,radius));
   float weightSun=1-smoothstep(1,5,radius);
   // Wide-angle glare from the measured HDR emitter, before UI composition.
   float3 flux=asfloat(hdr.Load3(solarOffset+16));
   float r=max(1,radius);
   c+=.16*flux/(1+.2*flux)*weightSun/(r*r*r*r);
   float3 sky=skyLayer[p];
   float chroma=max(sky.r,max(sky.g,sky.b))-min(sky.r,min(sky.g,sky.b));
   c+=weightSun*smoothstep(.0001,.004,chroma)*sky*2*(1-smoothstep(.2,1,max(sky.r,max(sky.g,sky.b))));
 }
 // Shape faint sky scatter in linear light without changing incident flux.
 if(openSky){
   float m=max(c.r,max(c.g,c.b));
   float warmSky=smoothstep(.12,.45,(c.r-c.b)/max(.0001,m));
   // Unresolved emitters can still have a wide late flare. Suppress its
   // low-intensity skirt while retaining the bright core and resolved discs.
   float unresolved=1-smoothstep(24,52,disc.w*focal);
   float skirt=unresolved*(1-smoothstep(.23,.66,m));
   c*=lerp(1,smoothstep(.028,.38,m),skirt*max(warmSky,smoothstep(.001,.02,max(glare[p].r,glare[p].b))));
   float gain=m/(m+.17);
   c*=lerp(smoothstep(0,.012,m),gain*(1+.48*smoothstep(.08,.44,m)),warmSky);
   // Recover the warm scatter lost to sky compression, leaving the core alone.
   float halo=largeHalo*warmSky*(1-smoothstep(.55,2,m));
   float3 recovery=float3(1.95,.76,.32)*(m+.17)/(m+.018);
   c*=lerp(float3(1,1,1),recovery,halo);
   c*=1+warmSky*smoothstep(.8,2,m)*float3(5,2,.4);
 }
 if(rrEnabled){
   float2 enc=normalMap[p].yz-.5;
   float len=dot(enc,enc);
   float3 normal=float3(enc*sqrt(max(0,16-64*len)),8*len-1);
   rrNormal[p]=float4(normal,normalMap[p].x);
   rrDiffuse[p]=float4(base[p].rgb*(1-saturate(f0)),1);
   rrSpecular[p]=float4(f0,1);
   rrDistance[p]=reflectionDistance;
   nativeColor[low]=float4(c,1);
   nativeDepth[low]=z>.001?saturate(.01/z):0;
   return;
 }
 float3 combined=c*(1-ui.a)+ui.rgb*ui.rgb*5;
 float3 display=pow(saturate(combined/(1+combined)),1/2.2);
 if(openSky && ui.a==0 && !any(ui.rgb)){
   float noise=frac(52.9829189*frac(dot(float2(p),float2(.06711056,.00583715))))-.5;
   display+=noise/255*saturate(display*255);
 }
 image[p]=float4(saturate(display),1);
}

[numthreads(8,8,1)]
void compose(uint2 p:SV_DispatchThreadID){
 float4 ui=hud[p];
 float3 c=(rrEnabled==2||nativeDepth[p]==0)?nativeColor[p].rgb:resolved[p].rgb;
 float3 combined=max(0,c)*(1-ui.a)+ui.rgb*ui.rgb*5;
 image[p]=float4(pow(saturate(combined/(1+combined)),1/2.2),1);
}
#endif
