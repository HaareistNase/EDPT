// Standalone light prepass. Scratch follows the two DI histories in the display UAV.
ByteAddressBuffer scene199:register(t3);
RWByteAddressBuffer output199:register(u0);
cbuffer Params199:register(b0){uint stage,energyOffset,num,scaleBits;}
static const uint root199=132*2560*1440;
static const uint probes=root199+1024, sectors=root199+65536;
static const uint buckets=112*160;
void addFloat(uint a,float x){
 uint old=output199.Load(a),seen;
 [allow_uav_condition]while(true){
  output199.InterlockedCompareExchange(a,old,asuint(asfloat(old)+x),seen);
  if(seen==old)break;
  old=seen;
 }
}
void fit199(uint i){
 uint tile=i%576;
 float4 lhs[4];float3 rhs[4];
 [unroll]for(uint k=0;k<4;k++){lhs[k]=0;rhs[k]=0;}
 uint samples=0;
 [loop]for(uint j=0;j<100;j++){
  uint x=tile%32*10+j%10,y=tile/32*10+j/10;
  uint4 raw=scene199.Load4(24*((12*y+6)*3840+12*x+6));
  float d=asfloat(raw.x);
  float3 base=float3(raw.z&255,(raw.z>>8)&255,(raw.z>>16)&255)/255.;
  if(!(d>=.025/100000 && d<=1) || (d<.0025)!=(i>=576) || max(base.r,max(base.g,base.b))<=.045)continue;
  float2 u=float2((raw.y>>10)&1023,(raw.y>>20)&1023)/1023.-.5;
  float r=dot(u,u);
  float4 v=float4(1,u*sqrt(max(0,16-64*r)),8*r-1);
  float3 e=asfloat(scene199.Load3(energyOffset+12*(y*320+x)));
  float3 b=min(6,e/max(.08,base));
  [unroll]for(uint t=0;t<4;t++){lhs[t]+=v[t]*v;rhs[t]+=v[t]*b;}
  samples++;
 }
 // Ridge regularization keeps the system positive definite.
 [unroll]for(uint a=0;a<4;a++)lhs[a][a]+=max(1u,samples)*(a?.08:.01);
 [unroll]for(uint p=0;p<4;p++){
  float inv=rcp(lhs[p][p]);lhs[p]*=inv;rhs[p]*=inv;
  [unroll]for(uint q=0;q<4;q++)if(q!=p){
   float f=lhs[q][p];lhs[q]-=f*lhs[p];rhs[q]-=f*rhs[p];
  }
 }
 [unroll]for(uint c=0;c<3;c++)
  output199.Store4(probes+i*48+c*16,asuint(samples>=8?.5*float4(rhs[0][c],rhs[1][c],rhs[2][c],rhs[3][c]):0));
}
void emitter199(uint id){
 if(id>=3840*2160)return;
 uint a=id*24,code=scene199.Load(a+16);
 float z=.025/asfloat(scene199.Load(a));
 float3 rgb=float3(code&511,(code>>9)&511,(code>>18)&511)*exp2(float(code>>27)-24.);
 if(!(z>=.025 && z<50000) || max(rgb.x,max(rgb.y,rgb.z))<=.05)return;
 uint2 xy=uint2(id%3840,id/3840);
 uint key=uint(floor(log2(z)*5)+28)*160+xy.x/240*10+xy.y/216;
 if(key>=buckets)return;
 uint b=sectors+key*32;
 if(stage==1){
  float w=dot(rgb,float3(1,1,1))/3;
  float s=asfloat(scaleBits)*z;
  addFloat(b,w*xy.x);addFloat(b+4,w*xy.y);addFloat(b+8,w);
  [unroll]for(uint k=0;k<3;k++)addFloat(b+12+k*4,rgb[k]*s*s);
 }else{
  float3 t=asfloat(output199.Load3(b));float2 diff=float2(xy)-t.xy/t.z;
  uint score=asuint(dot(diff,diff));
  if(stage==2)output199.InterlockedMin(b+24,score);
  else if(output199.Load(b+24)==score)output199.InterlockedMin(b+28,id);
 }
}
groupshared float scores[256];
groupshared uint keys[256];
// Each lane scans its portion of the sectors. Revisit only the winning lane.
void top199(uint lane){
 float best=0;uint winner=0;
 bool update=true;
 [loop]for(uint round199=0;round199<48;round199++){
  if(update || round199==16){
   best=0;
   [loop]for(uint j=lane;j<buckets;j+=256){
    uint b=sectors+j*32,id=output199.Load(b+28);
    if(id==0xffffffff)continue;
    float d=asfloat(scene199.Load(id*24));
    if((round199<16)!=(d>.0025))continue;
    float rank=dot(asfloat(output199.Load3(b+12)),float3(1,1,1))*d*d;
    if(rank>best){best=rank;winner=j;}
   }
  }
  scores[lane]=best;keys[lane]=winner;
  GroupMemoryBarrierWithGroupSync();
  [unroll]for(uint step=128;step;step>>=1){
   if(lane<step && scores[lane+step]>scores[lane]){
    scores[lane]=scores[lane+step];keys[lane]=keys[lane+step];
   }
   GroupMemoryBarrierWithGroupSync();
  }
  uint selected=keys[0];
  update=(selected%256==lane && scores[0]>0);
  if(update){
   uint b=sectors+selected*32;
   uint dst=uint(asfloat(output199.Load(root199)))+1;
   output199.Store4(root199+dst*16,uint4(asuint(float(output199.Load(b+28))),output199.Load3(b+12)));
   output199.Store(root199,asuint(float(dst)));
   output199.Store(b+28,0xffffffff);
  }
  AllMemoryBarrierWithGroupSync();
 }
}
[numthreads(256,1,1)]
void main(uint i:SV_DispatchThreadID,uint lane:SV_GroupIndex){
 if(stage==6){
  // One independent list per tile/slice. Long lists retain CPU ordering.
  if(i>=5184)return;
  uint header=3840*2160*28+56608;
  uint2 h=scene199.Load2(header+(i%576)*8);
  if(h.y>256)return;
  uint ids=header+4608;
  uint2 last=scene199.Load2(ids-8);
  uint data=ids+4*(last.x+last.y);
  uint z=i/576, dst=134*2560*1440+i*1028, count=0;
  float edge[10]={-3e38,2,5,10,20,40,80,160,320,3e38};
  for(uint j=0;j<h.y;j++){
   uint id=scene199.Load(ids+4*(h.x+j));
   float2 v=asfloat(scene199.Load2(data+48*id+8));
   if(v.x-v.y-.125<=edge[z+1] && v.x+v.y+.125>=edge[z])
    output199.Store(dst+4+4*count++,id);
  }
  output199.Store(dst,count);
 }else if(stage==0){
  if(i==0)output199.Store(root199,0);
  if(i<buckets){output199.Store4(sectors+32*i,0);output199.Store4(sectors+32*i+16,uint4(0,0,0xffffffff,0xffffffff));}
 }else if(stage<=3){
  if(i>=(num&0x7fffffff))return;
  uint word=scene199.Load(energyOffset+691200+i*4);
  if(num&0x80000000){
   [loop]while(word){
    uint bit=firstbitlow(word);word&=word-1;
    emitter199(i*32+bit);
   }
  }else emitter199(word);
 }
 else if(stage==4)top199(lane);
 else if(i<1152)fit199(i);
}
