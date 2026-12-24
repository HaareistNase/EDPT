// One measured emitter per angular sector. Keep the representative on real geometry.
static const uint lampBase165=84*A;
groupshared float4 power165[64],mean165[64];
groupshared uint index165[64];
void collect165(uint2 tile,uint lane){
 float4 sum=0,avg=0;
 uint best=0;
 float peak=0;
 [loop]for(uint k=lane;k<25600;k+=64){
  uint2 xy=tile*160+uint2(k%160,k/160);
  uint i=xy.y*2560+xy.x;
  float z=depth16(i);
  if(z<10||z>1800)continue;
  uint2 code=surface16.Load2(addr16(i)+16);
  float3 e=unpack165(code.x),lit=unpack165(code.y);
  avg+=float4(min(e+lit*.5,4),1);
  float intensity=max(e.r,max(e.g,e.b));
  if(intensity<.05)continue;
  if(intensity>peak){peak=intensity;best=i;}
 }
 // Select the dominant depth band before integrating projected area.
 power165[lane]=float4(0,0,0,peak);index165[lane]=best;
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(uint step=32;step;step/=2){
  if(lane<step&&power165[lane+step].w>power165[lane].w){
   power165[lane]=power165[lane+step];index165[lane]=index165[lane+step];
  }
  GroupMemoryBarrierWithGroupSync();
 }
 uint source=index165[0];
 float depth=depth16(source);
 float strength=power165[0].w;
 GroupMemoryBarrierWithGroupSync();
 if(strength>0){
  [loop]for(uint j=lane;j<25600;j+=64){
   uint2 xy=tile*160+uint2(j%160,j/160);
   uint i=xy.y*2560+xy.x;
   float z=depth16(i);
   if(abs(z-depth)<.08*depth)sum.xyz+=unpack165(surface16.Load(addr16(i)+16))*z*z;
  }
 }
 power165[lane]=sum;mean165[lane]=avg;
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(uint stride=32;stride;stride/=2){
  if(lane<stride){power165[lane]+=power165[lane+stride];mean165[lane]+=mean165[lane+stride];}
  GroupMemoryBarrierWithGroupSync();
 }
 if(lane==0){
  float2 ndc=(float2(source%2560,source/2560)+.5)*float2(2./2560,-2./1440)+float2(-1,1);
  float3 delta=depth*(farH.xyz+ax.xyz*ndc.x+ay.xyz*ndc.y);
  uint slot=lampBase165+48*(tile.y*16+tile.x);
  float area=4*length(ax.xyz)*length(ay.xyz)/float(A);
  pixels.Store4(slot,asuint(float4(delta,strength)));
  pixels.Store4(slot+16,asuint(float4(power165[0].xyz*area,depth)));
  pixels.Store4(slot+32,asuint(mean165[0]/25600.));
 }
}
float3 station165(float3 eye,float3 p,float3 n,float3 v,Mat m,float3 color){
 float3 offset=p-eye;
 float dist=length(offset);
 float3 sky=0,direct=0,air=0,bounce=0;
 float coverage=0;
 float eps=max(.0002,dist*.00065);
 [loop]for(uint i=0;i<144;i++){
  uint slot=lampBase165+48*i;
  float4 avg=asfloat(pixels.Load4(slot+32));
  coverage+=avg.w;sky+=avg.rgb;
  if(dist<10 && avg.w>0){
   float2 angular=(float2(i%16,i/16)+.5)*float2(2./16,-2./9)+float2(-1,1);
   float3 r=farH.xyz+ax.xyz*angular.x+ay.xyz*angular.y;
   float inv=rsqrt(dot(r,r));
   float omega=4*length(ax.xyz)*length(ay.xyz)*inv*inv*inv/144.;
   Mat broad=m;broad.r=max(.36,m.r);
   bounce+=avg.rgb*omega*brdf(broad,n,v,r*inv);
  }
  float4 emitter=asfloat(pixels.Load4(slot));
  if(emitter.w<=0)continue;
  float4 flux=asfloat(pixels.Load4(slot+16));
  float3 toLight=emitter.xyz-offset;
  float r2=dot(toLight,toLight);
  if(r2>16*eps*eps&&dot(toLight,n)>0){
   float3 energy=min(emitter.w,flux.rgb/(3.141593*r2));
   if(max(energy.x,max(energy.y,energy.z))>.0005){
    float3 ray=toLight-n*eps;
    float reach=length(ray)-max(eps,flux.w*.001);
    if(reach>eps){
     Mat soft=m;soft.r=max(.2,m.r);
     direct+=transmission(p+n*eps,normalize(ray),reach)*energy*brdf(soft,n,v,normalize(toLight));
    }
   }
  }
  if(dist>6){
   float t=clamp(dot(emitter.xyz,-v),6.,min(1800.,dist));
   float3 sep=emitter.xyz+t*v;
   float radius=max(1.,.006*flux.w);
   float b=sqrt(dot(sep,sep)+radius*radius);
   float extent=atan((min(dist,1800.)-t)/b)-atan((6-t)/b);
   air+=flux.rgb*(.00026*extent/(12.56637*b));
  }
 }
 float atmosphere=saturate((coverage/144.-.05)*4);
 float haze=atmosphere*(1-exp(-.00026*clamp(dist-6,0,1794)));
 float3 field=sky/144.;
 return color*(1-haze)+bounce+direct+field*(haze+.5*(m.diffuse+m.f0))+air*atmosphere;
}
