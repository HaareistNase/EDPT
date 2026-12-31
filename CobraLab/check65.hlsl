cbuffer ViewportSize : register(b3) { float2 viewportPixels; };
Buffer<float2> uvIn:register(t12);
RWTexture2D<float4> uvOut:register(u3);
Buffer<float4> positions:register(t0);
RWTexture2D<float4> xyz:register(u0);
StructuredBuffer<float4> cameraLights:register(t11);
float3 viewPoint(uint i){
 float4 v=positions[i];
 float f=cameraLights[1].w;
 float2 projected=v.xy*(viewportPixels*.5);
 // Rasterizer uses 8 fractional bits after viewport translation.
 if(v.w>=.025){
    float2 center=(viewportPixels*.5);
    float2 screen=(v.xy/v.w)*(viewportPixels*float2(.5,-.5))+center;
    projected=(round(screen*256)/256-center)*float2(v.w,-v.w);
 }
 return float3(projected/((f>0?f:1870.615)*(viewportPixels.y/2160.0)),v.w);
}
[numthreads(64,1,1)]
void convert(uint2 p:SV_DispatchThreadID){
 uint i=3*(p.y*4096+p.x);
 uint capacity;positions.GetDimensions(capacity);
 if(i+2>=capacity)return;
 [unroll]for(uint j=i;j<i+3;j++)uvOut[uint2(j%4096,j/4096)]=float4(uvIn[j],positions[j].xy*(viewportPixels*float2(.5,-.5))/positions[j].w);
 float3 a=viewPoint(i),b=viewPoint(i+1),c=viewPoint(i+2);
 // Reject the whole triangle, including triples crossing a row boundary.
 bool valid=all(isfinite(a))&&all(isfinite(b))&&all(isfinite(c))&&
            all(max(abs(a),max(abs(b),abs(c)))<1e7);
 xyz[uint2(i%4096,i/4096)]=float4(valid?a:0,1);
 xyz[uint2((i+1)%4096,(i+1)/4096)]=float4(valid?b:0,1);
 xyz[uint2((i+2)%4096,(i+2)/4096)]=float4(valid?c:0,1);
}
cbuffer Frame:register(b0){float4 value;}
struct V{float4 p:SV_Position; float3 color:COLOR;};
V vertex(uint id:SV_VertexID){
 float2 xy[3]={float2(-.65,-.65),float2(0,.65),float2(.65,-.65)};
 V o;o.p=float4((xy[id]+float2(value.x,0))*2,.025,2);o.color=value.yzw;return o;
}
float4 material(V v):SV_Target{return float4(v.color,1);}

struct Recorded {nointerpolation uint4 ids:__USER_MATERIALMODULATION_DATAID;
 float4 glass:__USER_GLASSCOLOURTINTRANGE;
 float4 text:__USER_TEXT_COLOUR;
 float4 icon:__USER_ICON_BASECOLOUR;
 float4 decal:TEXCOORD4;float4 uv:__USER_VERTEX_M_TEXCOORD;float2 third:__USER_VERTEX_M_TEXCOORD2;float4 p:SV_Position;};
Recorded recorded(float3 pos:POSITION,float2 tex:TEXCOORD,uint4 ids:BLENDINDICES){
 Recorded o;o.ids=ids;o.third=asfloat(ids.zw);o.glass=o.text=o.icon=asfloat(ids);o.decal=float4(tex,asfloat(ids.xy));o.uv=float4(tex,asfloat(ids.xy));o.p=float4(pos.x*.97427863,pos.y*1.7320508,.025,pos.z);return o;
}
Texture2DArray<float4> metalMap:register(t1);
Texture2DArray<float4> colorMap:register(t2);
RWTexture2D<uint4> layerAtlas:register(u3);
Texture3D<float4> volA:register(t7);
Texture3D<float4> volB:register(t8);
RWTexture2D<uint4> atlas:register(u1);
RWTexture2D<uint4> links:register(u2);
struct Modulation {uint4 words[10];};
StructuredBuffer<Modulation> mods:register(t6);
uint2 halves(uint bits){return uint2(bits&65535,bits>>16);}
struct Paint {float4 padding[4];float4 tint;float4 tail;};
StructuredBuffer<Paint> paints:register(t3);
Buffer<uint> idsIn:register(t4);
cbuffer Tile:register(b1){uint4 rect;uint firstTriangle,triangleCount,fresh,flags;uint uvStart;uint3 reserved;uint4 layerMaps[11];}
RWTexture2D<float4> detailLevels:register(u4);
Texture2D<float4> detailMap:register(t5);
uint2 cell(uint i){return uint2(i%16384,i/16384);}
cbuffer Material:register(b2){float4 materialCB[64];}
uint4 secondaryUV(uint i){
 uint2 bits=asuint(asfloat(uint2(idsIn[i],idsIn[i+1]))*materialCB[2].yz);
 return uint4(bits&65535,bits>>16);
}

[numthreads(8,8,1)]
void bake(uint3 p:SV_DispatchThreadID,uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
 uint block=group.x+1024*group.y;
 if(flags==512){
  uint i=block*64+lane;
  if(i<11)atlas[cell(uvStart+i)]=layerMaps[i];
  if(i<rect.y){
   float4 cb=materialCB[i];
   if((rect.x==12||rect.x==15)&&i==35)cb.w=asuint(cb.w)!=0?1:0;
   if(rect.x==11&&i==21)cb.y=asuint(cb.y)!=0?1:0;
   if(rect.x>=31&&i>=12){
    // First z slice per decal PS, from the four sample_l coordinates.
    static const uint firstZ[7]={0,4,20,12,8,16,24};
    uint3 xyz=uint3(0,0,firstZ[rect.x-31]+i%4);
    cb=i<16?volA.Load(int4(xyz,0)):volB.Load(int4(xyz,0));
   }
   atlas[cell(uvStart+11+i)]=f32tof16(cb);
  }
  if(i<triangleCount){
   uint id=firstTriangle+i,start=uvStart+11+rect.y+3*i;
   [unroll]for(uint j=0;j<3;j++){
    uint k=id*12+j*4;
    atlas[cell(start+j)]=f32tof16(asfloat(uint4(idsIn[k],idsIn[k+1],idsIn[k+2],idsIn[k+3])));
   }
   links[uint2(id%4096,id/4096)]=uint4(rect.x,0xfffffffe,uvStart,start);
  }
  return;
 }
 if(flags==1024){
  uint index=block*64+lane,n=index,level=0;
  uint2 dim=rect.zw;
  while(n>=dim.x*dim.y){
   if(all(dim==1))return;
   n-=dim.x*dim.y;dim=max(1,dim>>1);level++;
  }
  uint2 xy=uint2(n%dim.x,n/dim.x);
  float4 val;
  if(rect.y)val=colorMap.Load(int4(xy,0,level));
  else val=detailMap.Load(int3(xy,level));
  layerAtlas[cell(rect.x+index)]=uint4(round(saturate(val.rgb)*1023),uint(round(saturate(val.a)*255))<<8);
  return;
 }
 uint batches=(triangleCount+63)/64;
 if(block<batches){
   uint i=64*block+lane;
   if(i<triangleCount){
     uint id=firstTriangle+i;
     if(flags==256){links[uint2(id%4096,id/4096)]=rect.x==0xffffffff?uint4(0,0,0,0):uint4(rect.x,0xffffffff,0,0);return;}
     float4 gains=materialCB[flags&7];
     uint z=f32tof16(gains.x)|(f32tof16(gains.y)<<16),w=asuint(gains.z);
     if((flags&48)==32)w=0x40000000|f32tof16(gains.z);
     if(flags&64){
       z=uvStart+4*i;
       [unroll]for(uint j=0;j<3;j++)atlas[cell(z+j)]=secondaryUV(12*id+4*j);
       atlas[cell(z+3)]=uint4(halves(asuint(materialCB[0].w)),halves(asuint(materialCB[2].w)));
     }
     if(flags&16){
       uint3 ids=uint3(idsIn[12*id],0,idsIn[12*id+((flags>>16)==14?1:(flags>>16)==17?3:2)]);uint num,stride;paints.GetDimensions(num,stride);
       if(ids.z>=num || stride!=96){links[uint2(id%4096,id/4096)]=0;return;}
       int slot=asint(paints[ids.z].tail.x);
       if(ids.x!=0 && slot>=0){
        if(!(flags&128)||slot>=6){links[uint2(id%4096,id/4096)]=0;return;}
        mods.GetDimensions(num,stride);
        if(ids.x>=num||stride!=160){links[uint2(id%4096,id/4096)]=0;return;}
        Modulation entry=mods[ids.x];
        if(entry.words[9].z&(1u<<slot)){
         uint modes=(entry.words[9][slot/4]>>(8*(slot%4)))&63;
         uint2 pair=uint2(entry.words[slot/2][(slot%2)*2],entry.words[slot/2][(slot%2)*2+1]);
         uint r=entry.words[6+slot/4][slot%4];
         uint m=entry.words[7+(slot+2)/4][(slot+2)%4];
         uint addr=uvStart+3*i;
         atlas[cell(addr)]=uint4(halves(pair.x),halves(pair.y));
         atlas[cell(addr+1)]=uint4(halves(r),halves(m));
         atlas[cell(addr+2)]=uint4(modes,f32tof16(gains.xyz));
         links[uint2(id%4096,id/4096)]=uint4(rect.x|(rect.y<<16)|0x8000|((flags&32)?0x80000000:0),rect.z|(rect.w<<16),addr,0);
         return;
        }
       }
       // f56b8240 applies cb2[0] even when the palette is not modulated.
       if((flags>>16)==14 && (flags&128)){
         uint addr=uvStart+3*i;
         atlas[cell(addr)]=f32tof16(paints[ids.z].tint);
         atlas[cell(addr+1)]=0;
         atlas[cell(addr+2)]=uint4(64,f32tof16(gains.xyz));
         links[uint2(id%4096,id/4096)]=uint4(rect.x|(rect.y<<16)|0x80008000,rect.z|(rect.w<<16),addr,0);
         return;
       }
       uint4 tint=uint4(round(saturate(paints[ids.z].tint)*255));
       z=tint.x|(tint.y<<8)|(tint.z<<16)|(tint.w<<24);
       w|=0x80000000;
     }
     links[uint2(id%4096,id/4096)]=uint4(rect.x|(rect.y<<16)|((flags&32)?0x80000000:((flags&64)?0x40000000:0)),rect.z|(rect.w<<16),z|((flags&64)&&reserved.x?0x80000000u:0),w);
   }
   return;
 }
 if(!fresh)return;
 block-=batches;
 uint linearIndex=block*64+lane;
 uint n=linearIndex;
 uint2 dim=rect.zw;
 while(n>=dim.x*dim.y){
  if(all(dim==1))return;
  n-=dim.x*dim.y;
  dim=max(1,dim>>1);
 }
 uint2 texel=uint2(n%dim.x,n/dim.x);
 uint w,h,l,levels;
 metalMap.GetDimensions(0,w,h,l,levels);
 uint mip=min(levels-1,firstbithigh(max(1u,max(w/dim.x,h/dim.y))));
 uint2 scale=max(1,uint2(w,h)>>mip);
 float2 channels=metalMap.Load(int4(texel*scale/dim,0,mip)).rg;
 float metal=channels.r;
 colorMap.GetDimensions(0,w,h,l,levels);
 mip=min(levels-1,firstbithigh(max(1u,max(w/dim.x,h/dim.y))));
 scale=max(1,uint2(w,h)>>mip);
 float4 t=colorMap.Load(int4(texel*scale/dim,0,mip));
 uint3 rgb=uint3(round(saturate(t.rgb)*1023));
 float coverage=channels.g;
 if(flags&64){
  detailMap.GetDimensions(0,w,h,levels);
  uint level=min(levels-1,firstbithigh(max(1u,max(w/dim.x,h/dim.y))));
  coverage=detailMap.Load(int3(texel,level)).r;
  if(reserved.x)detailLevels[texel+uint2(2048-2*dim.x,0)]=float4(coverage,t.a,0,0);
 }
 if(flags&96){
  uint value=uint(round(saturate(coverage)*255));
  rgb.x|=(value&63)<<10;rgb.y|=(value>>6)<<10;
 }
 uint dst=rect.x+16384*rect.y+linearIndex;
 atlas[uint2(dst%16384,dst/16384)]=uint4(rgb,uint(round(metal*255))|(uint(round(t.a*255))<<8));
}


