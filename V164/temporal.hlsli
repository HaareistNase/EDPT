static const uint W94=768*EDPT_SCALE,H94=432*EDPT_SCALE,S94=W94*H94;
uint addr94(uint i,bool previous){
 uint bank=((mode>>1)&1)^(previous?1u:0u);
 return 4*S94+48*(i+bank*S94);
}
void store94(uint2 xy,uint i,float3 c,float3 p,float3 n,uint rid,uint flags,float tr){
 if(!all(isfinite(c)))c=0;
 uint dst=addr94(i,false),src=addr94(i,true);
 bool moving=(mode&4)!=0;
 bool valid=padding>0;
 if(moving){
  valid=false;
  if((opts()&8388608)&&padding>0&&rid!=0&&tr>.9999){
   float3 eye=(oldNear.xyz-oldFar.xyz)/oldNear.w;
   float3 rel=p-eye;
   float z=dot(oldFar.xyz,rel)/max(dot(oldFar.xyz,oldFar.xyz),1e-12);
   float2 clip=float2(dot(oldX.xyz,rel)/dot(oldX.xyz,oldX.xyz),dot(oldY.xyz,rel)/dot(oldY.xyz,oldY.xyz))/max(z,.0001);
   float2 screen=(clip*float2(.5,-.5)+.5)*float2(W94,H94);
   if(z>rcp(oldNear.w) && all(screen>=0)&&all(screen<float2(W94,H94))){
    uint2 q=uint2(screen);
    src=addr94(q.y*W94+q.x,true);
    float4 oldPoint=asfloat(pixels.Load4(src+16));
    float4 normal=asfloat(pixels.Load4(src+32));
    float3 delta=oldPoint.xyz-p;
    float footprint=max(.0006,z*2*length(oldY.xyz)/H94);
    valid=asuint(oldPoint.w)==rid && normal.w>.9999 && dot(normal.xyz,n)>.94 &&
          length(delta)<4*footprint && abs(dot(delta,n))<.55*footprint;
   }
  }
 }
 uint count=1;
 if(valid){
   float4 old=asfloat(pixels.Load4(src));
   count=min(asuint(old.w),moving?7u:((mode&16)?12u:4095u))+1;
   c=old.xyz+(c-old.xyz)/float(count);
   if(moving)flags|=128;
 }
 pixels.Store4(dst,uint4(asuint(c),count));
 pixels.Store4(dst+16,uint4(asuint(p),rid));
 pixels.Store4(dst+32,asuint(float4(n,tr)));
 pixels.Store(4*i,((flags&1u)!=0u?((rid<<1)|1u):0u)<<24);
}
void resolve94(uint2 xy,uint i){
 uint dst=addr94(i,false);
 float4 cur=asfloat(pixels.Load4(dst));
 float4 pos=asfloat(pixels.Load4(dst+16));
 float4 norm=asfloat(pixels.Load4(dst+32));
 uint count=asuint(cur.w),rid=asuint(pos.w);
 float3 c=cur.xyz;
 if((opts()&4194304)&&rid!=0&&norm.w>.9999&&count<128){
  float3 sum=0;float denom=0;
  float3 eye=(nearH.xyz-farH.xyz)/nearH.w;
  float radius=max(.001,length(pos.xyz-eye)*2*length(ay.xyz)/max(length(farH.xyz),1e-6)/H94);
  float luma=dot(c,float3(.2126,.7152,.0722));
  float strength=rsqrt(1+count*.18);
  [loop] for(int y=-2;y<=2;y++) [loop] for(int x=-2;x<=2;x++){
    int2 q=int2(xy)+int2(x,y);
    if(any(q<0)||any(q>=int2(W94,H94)))continue;
    uint a=addr94(q.y*W94+q.x,false);
    float4 p=asfloat(pixels.Load4(a+16));
    if(asuint(p.w)!=rid)continue;
    float4 normal=asfloat(pixels.Load4(a+32));
    float nd=saturate(dot(norm.xyz,normal.xyz));
    if(nd<.80||normal.w<.9999)continue;
    float3 v=asfloat(pixels.Load3(a));
    float d=abs(dot(p.xyz-pos.xyz,norm.xyz))/radius;
    float color=length(v-c)/max(.015,(.08+luma)*strength);
    float w=exp2(-.37*(x*x+y*y)-18*(1-nd)-2*d-color);
    sum+=w*v;denom+=w;
  }
  c=lerp(c,sum/max(denom,1e-6),strength*(1-count/128.));
 }
 // Gentle contrast pivot and a highlight shoulder in linear light.
 float3 t=c/(1+c);
 float luminance=dot(t,float3(.2126,.7152,.0722));
 float gain=1+.14*(luminance-.09)/(luminance+.09);
 t=lerp(t,saturate(t*gain),1-smoothstep(.35,.95,luminance));
 uint3 rgb=round(255*sqrt(saturate(t)));
 pixels.Store(i*4,rgb.x|(rgb.y<<8)|(rgb.z<<16)|pixels.Load(4*i));
}

// V73 receives at most 1536x864. Keep uncovered pixels out of the hit color.
void downsample96(uint2 xy){
 uint width=W94/2;
 uint src=4*(xy.x*2+xy.y*2*W94);
 float3 allColor=0,hitColor=0;uint hits=0,flags=0;
 [unroll]for(uint j=0;j<4;j++){
   uint v=pixels.Load(src+4*((j&1)+(j>>1)*W94));
   float3 c=float3(v&255,(v>>8)&255,(v>>16)&255);
   allColor+=c*c;
   if(v&0x01000000){hits++;hitColor+=c*c;flags=v>>24;}
 }
 uint3 rgb=round(sqrt(hits>=2?hitColor/max(1u,hits):allColor*.25));
 pixels.Store(100*S94+4*(xy.x+xy.y*width),rgb.x|(rgb.y<<8)|(rgb.z<<16)|((hits>=2?flags:0)<<24));
}
