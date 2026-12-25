// ReSTIR DI on distant primary surfaces. The ship keeps exact visibility.
// Two 16-byte histories in the display UAV after NGX and the diagnostics.
static uint index199;
static uint4 save199;
static const uint history199=100*2560*1440;
uint addr199(uint i,uint parity){return history199+16*(i+parity*2560*1440);}
struct Pick199 {uint slot; float total,target,mass;};
float3 source199(uint slot,out float3 power,out uint id){
 float4 data=asfloat(emitterLoad199(slot));
 id=uint(data.x);power=data.yzw;
 float z=.025/asfloat(surface16.Load(addr16(id)));
 float2 ndc=(float2(id%3840,id/3840)+.5)*float2(2./3840,-2./2160)+float2(-1,1);
 return float3(ndc*float2(length(ax.xyz),length(ay.xyz)),1)*z;
}
void add199(inout Pick199 r,uint slot,float factor,float mass,float3 p,float3 n,inout uint seed){
 float3 energy;uint id;
 float3 d=source199(slot,energy,id)-p;
 float q=max(1e-6,dot(d,d));
 float3 flux=min(energy/(3.14159265*q),unpack165(surface16.Load(addr16(id)+16)));
 float target=max(1e-15,lum178(flux)*max(.01,dot(d,n)*rsqrt(q)));
 float weight=target*factor;
 r.mass+=mass;r.total+=weight;
 if(rand93(seed)*r.total<weight){r.slot=slot;r.target=target;}
}
uint normal199(float3 n){
 uint3 a=uint3(round(saturate(n*.5+.5)*255));
 return a.x|(a.y<<8)|(a.z<<16);
}
uint select199(uint count,float3 p,float3 n,out float gain){
 uint seed=hash93(index199^hash93(padding));
 Pick199 r=(Pick199)0;
 // Stratified fresh candidates, each with inverse uniform PDF.
 [loop]for(uint k=0;k<8;k++){
  uint slot=1+min(count-1,uint((k+rand93(seed))*count/8));
  add199(r,slot,count,1,p,n,seed);
 }
 if((mode&2097152) && padding>0 && !(mode&20)){
  int2 xy=int2(index199%2560,index199/2560);
  [unroll]for(int j=0;j<2;j++){
   int2 sampleXY=xy;
   if(j)sampleXY+=int2(int(rand93(seed)*7)-3,int(rand93(seed)*7)-3);
   if(any(sampleXY<0)||any(sampleXY>=int2(2560,1440))||(j && all(sampleXY==xy)))continue;
   uint4 old=pixels.Load4(addr199(sampleXY.y*2560+sampleXY.x,1-((mode>>1)&1)));
   uint slot=old.x&255;
   float3 on=float3(old.w&255,(old.w>>8)&255,(old.w>>16)&255)*(2./255)-1;
   if(slot==0||slot>count||((old.x>>8)&255)!=count||abs(asfloat(old.z)-p.z)>.01*p.z||dot(on,n)<.96)continue;
   float m=min(j?4u:12u,old.x>>16);
   add199(r,slot,asfloat(old.y)*m,m,p,n,seed);
  }
 }
 gain=r.total/max(1e-20,r.mass*r.target);
 // Bound rare outliers, especially on newly exposed surfaces.
 gain=clamp(gain,0.,float(count)*2);
 save199=uint4(r.slot|(count<<8)|(uint(r.mass)<<16),asuint(gain),asuint(p.z),normal199(n));
 return max(1u,r.slot);
}