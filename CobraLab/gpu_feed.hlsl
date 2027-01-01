cbuffer ViewportSize : register(b3) { float2 viewportPixels; };
// One bit per 64-triangle group, not a visibility mask. Only complete
// groups whose material never samples vertexUV can omit the UV write.
cbuffer StaticUV:register(b4){ uint4 skipUV[683]; }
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
#ifdef CHECK_XYZ
RWBuffer<uint> changed:register(u1);
#endif
[numthreads(64,1,1)]
void convert(uint2 p:SV_DispatchThreadID){
 uint i=3*(p.y*4096+p.x);
 uint capacity;positions.GetDimensions(capacity);
 if(i+2>=capacity)return;
 uint g=p.y*64+p.x/64;
 [branch]if(!(skipUV[min(g/128,682u)][(g>>5)&3]&(1u<<(g&31)))){
  [unroll]for(uint j=i;j<i+3;j++)uvOut[uint2(j%4096,j/4096)]=float4(uvIn[j],positions[j].xy*(viewportPixels*float2(.5,-.5))/positions[j].w);
 }
 float3 a=viewPoint(i),b=viewPoint(i+1),c=viewPoint(i+2);
 // Reject the whole triangle, including triples crossing a row boundary.
 bool valid=all(isfinite(a))&&all(isfinite(b))&&all(isfinite(c))&&
            all(max(abs(a),max(abs(b),abs(c)))<1e7);
#ifdef CHECK_XYZ
 uint3 d0=asuint(xyz[uint2(i%4096,i/4096)].xyz)^asuint(valid?a:0);
 uint3 d1=asuint(xyz[uint2((i+1)%4096,(i+1)/4096)].xyz)^asuint(valid?b:0);
 uint3 d2=asuint(xyz[uint2((i+2)%4096,(i+2)/4096)].xyz)^asuint(valid?c:0);
 // Every group of 4096 triangles owns one dirty word. All sampled UV data
 // above is current even if all three position writes can be skipped.
 if(!any(d0|d1|d2))return;
 InterlockedMax(changed[p.y],p.x+1); // One-based witness within this 4096-triangle row.
#endif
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
Buffer<uint4> idsIn:register(t4);
#ifdef GROUPED
Buffer<uint4> table70:register(t9);
cbuffer Range70:register(b1){uint groupBase,groupCount;}
#else
cbuffer Tile:register(b1){uint4 rect;uint firstTriangle,triangleCount,fresh,flags;uint uvStart;uint3 reserved;uint4 layerMaps[11];}
#endif
RWTexture2D<float4> detailLevels:register(u4);
Texture2D<float4> detailMap:register(t5);
uint2 cell(uint i){return uint2(i%16384,i/16384);}
#ifdef GROUPED
cbuffer Slot0:register(b2){float4 gain0[64];}
cbuffer Slot1:register(b3){float4 gain1[64];}
cbuffer Slot2:register(b4){float4 gain2[64];}
cbuffer Slot3:register(b5){float4 gain3[64];}
cbuffer Slot4:register(b6){float4 gain4[64];}
cbuffer Slot5:register(b7){float4 gain5[64];}
cbuffer Slot6:register(b8){float4 gain6[64];}
cbuffer Slot7:register(b9){float4 gain7[64];}
cbuffer Slot8:register(b10){float4 gain8[64];}
cbuffer Slot9:register(b11){float4 gain9[64];}
cbuffer Slot10:register(b12){float4 gain10[64];}
cbuffer Slot11:register(b13){float4 gain11[64];}
float4 readCB(uint slot,uint index){
 [branch]switch(slot){
 case 0:return gain0[index];
 case 1:return gain1[index];
 case 2:return gain2[index];
 case 3:return gain3[index];
 case 4:return gain4[index];
 case 5:return gain5[index];
 case 6:return gain6[index];
 case 7:return gain7[index];
 case 8:return gain8[index];
 case 9:return gain9[index];
 case 10:return gain10[index];
 case 11:return gain11[index];
 default:return 0;
 }
}
#else
cbuffer Material:register(b2){float4 materialCB[64];}
float4 readCB(uint slot,uint index){return materialCB[index];}
#endif
// Exact integer addressing for each mip, including narrow rectangular tails.
uint2 atlasXY(uint n,uint width){
 [branch]if((width&(width-1))==0)return uint2(n&(width-1),n>>firstbithigh(width));
 return uint2(n%width,n/width);
}
uint4 secondaryUV(uint i,uint slot){
 uint2 bits=asuint(asfloat(idsIn[i].xy)*readCB(slot,2).yz);
 return uint4(bits&65535,bits>>16);
}

[numthreads(8,8,1)]
void bake(uint3 p:SV_DispatchThreadID,uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
 uint block=group.x+1024*group.y;
#ifdef GROUPED
 if(block>=groupCount)return;
 uint gid=groupBase+block;
 uint packed=table70[57344+gid/4][gid%4];
 uint base=(packed&4095)*14,cbSlot=(packed>>12)&15;
 block=packed>>16;
 uint4 rect=table70[base],info=table70[base+1],tail=table70[base+2];
 uint firstTriangle=info.x,triangleCount=info.y,fresh=0,flags=info.w,uvStart=tail.x;
 uint3 reserved=tail.yzw;
 #define LAYER(i) table70[base+3+i]
#else
 uint cbSlot=0;
 #define LAYER(i) layerMaps[i]
#endif
 // The final layer can share the draw dispatch. No reads depend on it.
 uint metaGroups=(max(triangleCount,11u+rect.y)+63)/64;
 if(flags==512&&block<metaGroups){
  uint i=block*64+lane;
  if(i<11)atlas[cell(uvStart+i)]=LAYER(i);
  if(i<rect.y){
   float4 cb=readCB(cbSlot,i);
   if((rect.x==12||rect.x==15)&&i==35)cb.w=asuint(cb.w)!=0?1:0;
   if(rect.x==11&&i==21)cb.y=asuint(cb.y)!=0?1:0;
   if(rect.x>=31&&rect.x<40&&i>=12){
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
    uint k=id*3+j;
    atlas[cell(start+j)]=f32tof16(asfloat(idsIn[k]));
   }
   links[uint2(id%4096,id/4096)]=uint4(rect.x,0xfffffffe,uvStart,start);
  }
  return;
 }
#ifdef GROUPED
 if(flags==512)return;
#else
 if(flags==1024||flags==512){
  uint4 layer=rect;
  if(flags==512){
   if(!reserved.y)return;
   block-=metaGroups;
   layer=uint4(reserved.x,reserved.z,reserved.y&65535,reserved.y>>16);
  }
  uint index=block*64+lane,n=index,level=0;
  uint2 dim=layer.zw;
  while(n>=dim.x*dim.y){
   if(all(dim==1))return;
   n-=dim.x*dim.y;dim=max(1,dim>>1);level++;
  }
  uint2 xy=atlasXY(n,dim.x);
  float4 val;
  if(layer.y)val=colorMap.Load(int4(xy,0,level));
  else val=detailMap.Load(int3(xy,level));
  uint4 encoded=uint4(round(saturate(val.rgb)*1023),uint(round(saturate(val.a)*255))<<8);
#ifdef DELTA_ATLAS
  if(all(layerAtlas[cell(layer.x+index)]==encoded))return;
#endif
  layerAtlas[cell(layer.x+index)]=encoded;
  return;
 }
#endif
 uint batches=(triangleCount+63)/64;
 if(block<batches){
   uint i=64*block+lane;
   if(i<triangleCount){
     uint id=firstTriangle+i;
     if(flags==256){links[uint2(id%4096,id/4096)]=rect.x==0xffffffff?uint4(0,0,0,0):uint4(rect.x,0xffffffff,0,0);return;}
     float4 gains=readCB(cbSlot,flags&7);
     uint z=f32tof16(gains.x)|(f32tof16(gains.y)<<16),w=asuint(gains.z);
     if((flags&48)==32)w=0x40000000|f32tof16(gains.z);
     if(flags&64){
       z=uvStart+4*i;
       [unroll]for(uint j=0;j<3;j++)atlas[cell(z+j)]=secondaryUV(3*id+j,cbSlot);
       atlas[cell(z+3)]=uint4(halves(asuint(readCB(cbSlot,0).w)),halves(asuint(readCB(cbSlot,2).w)));
     }
     if(flags&16){
       uint4 v=idsIn[3*id]; uint3 ids=uint3(v.x,0,(flags>>16)==14?v.y:(flags>>16)==17?v.w:v.z);uint num,stride;paints.GetDimensions(num,stride);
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
#ifndef GROUPED
 if(!fresh)return;
 block-=batches;
 uint linearIndex=block*64+lane;
 uint n=linearIndex,level=0;
 uint2 dim=rect.zw;
 while(n>=dim.x*dim.y){
  if(all(dim==1))return;
  n-=dim.x*dim.y;++level;
  dim=max(1,dim>>1);
 }
 uint2 texel=atlasXY(n,dim.x);
 uint w,h,l,levels;
 metalMap.GetDimensions(0,w,h,l,levels);
 // A matching full mip chain already has exactly the requested footprint.
 uint mip=level;
 uint2 coord=texel;
 [branch]if(w!=rect.z||h!=rect.w||level>=levels){
  mip=min(levels-1,firstbithigh(max(1u,max(w/dim.x,h/dim.y))));
  coord=texel*max(1,uint2(w,h)>>mip)/dim;
 }
 float2 channels=metalMap.Load(int4(coord,0,mip)).rg;
 float metal=channels.r;
 colorMap.GetDimensions(0,w,h,l,levels);
 mip=level;coord=texel;
 [branch]if(w!=rect.z||h!=rect.w||level>=levels){
  mip=min(levels-1,firstbithigh(max(1u,max(w/dim.x,h/dim.y))));
  coord=texel*max(1,uint2(w,h)>>mip)/dim;
 }
 float4 t=colorMap.Load(int4(coord,0,mip));
 uint3 rgb=uint3(round(saturate(t.rgb)*1023));
 float coverage=channels.g;
 if(flags&64){
  detailMap.GetDimensions(0,w,h,levels);
  level=min(levels-1,firstbithigh(max(1u,max(w/dim.x,h/dim.y))));
  coverage=detailMap.Load(int3(texel,level)).r;
  if(reserved.x)detailLevels[texel+uint2(2048-2*dim.x,0)]=float4(coverage,t.a,0,0);
 }
 if(flags&96){
  uint value=uint(round(saturate(coverage)*255));
  rgb.x|=(value&63)<<10;rgb.y|=(value>>6)<<10;
 }
 uint dst=rect.x+16384*rect.y+linearIndex;
 uint4 encodedTile=uint4(rgb,uint(round(metal*255))|(uint(round(t.a*255))<<8));
#ifdef DELTA_ATLAS
 if(all(atlas[cell(dst)]==encodedTile))return;
#endif
 atlas[cell(dst)]=encodedTile;
#endif
}
