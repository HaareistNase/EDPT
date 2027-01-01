float medianRGB(float3 s){return min(max(s.r,s.g),max(min(s.r,s.g),s.b));}
#define CB(i) f16tof32(packedAt(link.z+11+(i)))
uint mipLimit(uint4 d){return (d.x>>14)|((d.y>>14)<<2);}
#define READ(j,coord,scale,outVar) {uint4 descriptor=packedAt(link.z+j); if(any(descriptor.zw==0))return false; float4 va=a,vb=b,vc=c;va.xy=coord[0]*scale;vb.xy=coord[1]*scale;vc.xy=coord[2]*scale;float dummy0,dummy1;if(!sampleLayer(va,vb,vc,bary,descriptor.zw,(descriptor.xy&16383)+uint2(0,16384),outVar,dummy0,dummy1,true,link.x>=31&&link.x<40&&j==0,mipLimit(descriptor)))return false;}
bool layered(uint4 link,float4 a,float4 b,float4 c,float2 bary,out Material m){
 m=(Material)0;m.opacity=1;
 float2 uv[3]={a.xy,b.xy,c.xy},second[3],third[3];
 [unroll]for(uint i=0;i<3;i++){
  float4 coords=f16tof32(packedAt(link.w+i));
  second[i]=coords.xy;third[i]=coords.zw;
 }
 float4 paint,grain,mask,control;
 float3 bary3=float3(1-bary.x-bary.y,bary);
 float4 vertex=0;
 [unroll]for(uint k=0;k<3;k++)vertex+=f16tof32(packedAt(link.w+k))*bary3[k];
 // UV-only, depth-tested alpha decals. Semantic slots are resolved per shader.
 if(link.x==40){
  READ(0,uv,1,mask)
  READ(1,uv,1,paint)
  m.diffuse=paint.rgb*(1-mask.r)*CB(8).x;
  m.f0=lerp(.04,paint.rgb,mask.r)*CB(8).y;
  m.roughness=max(.001,paint.a*CB(8).z);
  m.opacity=mask.g;
  return true;
 }
 if(link.x==41){
  READ(0,uv,CB(3).yz,control)
  READ(1,uv,1,mask)
  READ(2,uv,CB(4).xy,grain)
  READ(3,uv,1,paint)
  float3 pigment=saturate(lerp(paint.rgb,paint.rgb*CB(0).w,grain.r));
  m.diffuse=pigment*(1-mask.r);
  m.f0=lerp(.04,pigment,mask.r);
  m.roughness=max(.001,saturate(paint.a*CB(2).z+grain.r*CB(4).z));
  m.opacity=saturate(lerp(1,control.r,CB(3).w)*mask.g);
  return true;
 }
 if(link.x==13){
  READ(1,uv,1,mask)
  READ(2,uv,1,paint)
  float3 tinted=saturate(paint.rgb*(1-mask.r)*CB(0).x*vertex.rgb);
  m.diffuse=tinted*(1-vertex.a);
  m.f0=lerp(lerp(.04,paint.rgb,mask.r)*CB(0).y,saturate(paint.rgb*tinted),max(mask.r,vertex.a));
  m.roughness=max(.001,paint.a*CB(0).z);
  return true;
 }
 if(link.x==20||link.x==21){
  if(link.x==20){
   READ(1,uv,1,paint)
   READ(2,uv,1,mask)
  }else{
   READ(0,uv,1,paint)
   READ(1,uv,1,mask)
  }
  m.diffuse=vertex.rgb*paint.g;
  m.f0=.04;
  m.roughness=max(.001,paint.r);
  m.opacity=saturate(mask.r*vertex.a);
  return true;
 }
 if(link.x==27||link.x==42){
  float4 gain=CB(link.x==42?1:2);
  READ(2,uv,1,mask)
  READ(3,uv,1,paint)
  m.diffuse=paint.rgb*(1-mask.r)*gain.x;
  m.f0=lerp(.04,paint.rgb,mask.r)*gain.y;
  m.roughness=max(.001,paint.a*gain.z);
  return true;
 }
 if(link.x==25){
  // PS 9296df93 uses the independent tiled BC4 detail at t3.
  READ(5,uv,1,mask)
  READ(6,uv,1,paint)
  READ(3,uv,CB(7).yz,grain)
  m.diffuse=paint.rgb*(1-mask.r)*CB(3).x;
  m.f0=lerp(.04,paint.rgb,mask.r)*CB(3).y;
  m.roughness=max(.001,saturate(paint.a*CB(3).z+grain.r*CB(7).w));
  return true;
 }
 if(link.x==30){
  READ(6,uv,1,mask)
  READ(7,uv,1,paint)
  // The captured hologram has neutral HSV adjustment and a disabled second layer.
  float3 baseCol=paint.rgb*(1-mask.r)*CB(12).x;
  m.diffuse=baseCol*(1-mask.r);m.f0=lerp(.04,baseCol,mask.r);
  m.opacity=mask.g;m.roughness=max(.001,paint.a*CB(12).z);
  return true;
 }
 if(link.x>=31){
  READ(0,uv,1,mask)
  READ(4,second,1,control)
  float4 sel=step(.5,CB(4));
  float4 t=lerp(mask,step(.5,mask),sel);
  float3 paired=step(.5,CB(6).xyz);
  t.xyz=lerp(t.xyz,min(t.xyz,t.yzw),paired);
  t.yzw*=1-paired;
  float4 w=t;
  w.y=min(w.y,1-w.x);w.z=min(w.z,saturate(1-w.x-w.y));
  w.w=min(w.w,saturate(1-w.x-w.y-w.z));w=lerp(t,w,sel);
  if(sel.w)w.w=saturate(1-w.x-w.y-w.z);
  float4 base=0;float3 props=0;
  [unroll]for(uint j=0;j<4;j++){
   base+=w[j]*max(0,CB(12+j));props+=w[j]*max(0,CB(16+j).rgb);
  }
  m.diffuse=base.rgb*saturate(1-props.z);
  m.f0=props.x*lerp(1,base.rgb,props.z);
  m.roughness=props.y;
  m.opacity=saturate(base.a*CB(1).w*saturate(.5+(CB(9).x-control.r)/max(.00001,CB(9).y)));
  return true;
 }
 if(link.x==11){
  READ(9,uv,1,mask)
  READ(10,uv,1,paint)
  READ(7,uv,1,control)
  float metal=mask.r;
  m.diffuse=paint.rgb*(1-metal)*CB(5).x;
  m.f0=lerp(.04,paint.rgb,metal)*CB(5).y;
  m.roughness=paint.a*CB(5).z;
  if(control.r>.00001){
   READ(5,uv,CB(21).x,mask)
   READ(6,uv,CB(21).x,grain)
   float f=mask.r;
   float3 tint=saturate(grain.r*lerp(CB(9).yzw,CB(10).xyz,f)+grain.g*lerp(CB(11).xyz,CB(12).xyz,f)+grain.b*lerp(CB(13).xyz,CB(14).xyz,f));
   float rough=saturate(dot(grain.rgb,lerp(float3(CB(14).w,CB(15).yw),float3(CB(15).xz,CB(16).x),f)));
   float2 pair=saturate(grain.r*lerp(CB(16).yz,CB(17).xy,f)+grain.g*lerp(CB(17).zw,CB(18).xy,f)+grain.b*lerp(CB(18).zw,CB(19).xy,f));
   uint4 d=packedAt(link.z+10);
   uint tail=(d.x&16383)+16384*(d.y&16383);
   for(uint k=0;k<min(12u,mipLimit(d))&&any(d.zw>1);k++){tail+=d.z*d.w;d.zw=max(1,d.zw>>1);}
   rough=saturate(rough+m.roughness-(layerAtlas[uint2(tail%16384,tail/16384)].w>>8)/255.);
   float newMetal=lerp(metal,pair.x,pair.y);
   float3 col=pow(tint,2.2)*dot(lerp(m.diffuse,m.f0,metal),float3(.3086,.6094,.082));
   float3 diffuse=col*(1-newMetal);
   if(newMetal>.0001&&newMetal<.9999)diffuse*=1-pow(newMetal,.25);
   m.diffuse=lerp(m.diffuse,diffuse,control.r);
   m.f0=lerp(m.f0,lerp(.04,col,newMetal),control.r);
   m.roughness=lerp(m.roughness,rough,control.r);
  }
  m.roughness=max(.001,m.roughness);
  return true;
 }
 float metal,rough,weight;
 float3 col,coat;
 if(link.x==18){
  READ(0,uv,1,mask)
  READ(1,second,1,grain)
  READ(2,uv,1,paint)
  READ(3,uv,1,control)
  float wear=saturate(grain.g+(mask.g*2-1)*CB(6).w);
  float edge=saturate(.5+(wear-CB(6).z)/max(CB(7).x,.00001));
  weight=saturate(mask.r*saturate(grain.r*CB(3).z));
  rough=lerp(saturate(lerp(paint.a+CB(0).y*(grain.b-.5),control.a,edge)),CB(3).y,weight);
  float3 exposed=lerp(control.rgb,CB(5).rgb,CB(5).a);
  float3 base=lerp(paint.rgb,CB(4).rgb,CB(4).a)*(1+CB(0).x*(grain.b-1));
  col=saturate(lerp(base,edge>.00001&&edge<.99999?float3(.04,.04,.04):exposed,edge));
  metal=edge*CB(7).w;
  coat=lerp(CB(1).rgb,CB(2).rgb,CB(2).w);
 }else if(link.x==10){
  READ(0,uv,1,mask)
  READ(1,second,1,grain)
  READ(2,uv,1,paint)
  weight=saturate(mask.r*saturate(grain.r*CB(3).x));
  rough=lerp(saturate(paint.a+CB(2).w*(grain.b-.5)),CB(2).y,weight);
  col=saturate(lerp(paint.rgb,CB(5).rgb,CB(5).w)*(1+CB(2).z*(grain.b-1)));
  metal=CB(7).w;
  coat=lerp(CB(0).rgb,CB(1).rgb,CB(1).w);
 }else{
  READ(2,uv,1,mask)
  READ(3,uv,1,control)
  READ(4,uv,1,paint)
  READ(9,second,1,grain)
  float3 w;
  if(CB(35).w!=0){
   float4 x,y,z;
   READ(6,third,1,x)
   READ(7,third,1,y)
   READ(8,third,1,z)
   w=step(.5,float3(medianRGB(y.rgb),medianRGB(z.rgb),medianRGB(x.rgb)));
  }else{
   float4 t;
   READ(5,third,1,t)
   t=lerp(t,step(.5,t),CB(33));
   float3 bmask=step(.5,CB(34).xyz);
   w=lerp(t.yzx,min(t.xyz,t.yzw).yzx,bmask.yzx);
   w.xy*=1-bmask.xy;
  }
  w.x=min(w.x,1-w.z);w.y=min(w.y,saturate(1-w.z-w.x));
  float4 weights=float4(saturate(1-w.x-w.y-w.z),w.zxy);
  float4 swatch=CB(23)*weights.x+CB(24)*weights.y+CB(25)*weights.z+CB(26)*weights.w;
  float wear=saturate(grain.g+(mask.g*2-1)*CB(45).z);
  float edge=saturate(.5+(wear-CB(45).y)/max(CB(45).w,.00001));
  float light=lerp(control.g,CB(29).y,CB(29).w);
  float3 base=swatch.rgb*light*(1+CB(0).x*(grain.b-1));
  float3 exposed=lerp(paint.rgb,CB(30).rgb,CB(30).w);
  col=saturate(lerp(base,edge>.00001&&edge<.99999?float3(.04,.04,.04):exposed,edge));
  metal=lerp(max(0,dot(weights,CB(27))),CB(57).y,edge);
  weight=saturate(saturate(grain.r*CB(36).w)*mask.r);
  rough=lerp(saturate(lerp(lerp(swatch.a,1.,control.a)+CB(0).y*(grain.b-.5),paint.a,edge)),CB(5).y,weight);
  coat=lerp(CB(3).rgb,CB(4).rgb,CB(4).w);
 }
 m.diffuse=lerp(col*(1-metal),coat,weight);
 m.f0=lerp(lerp(.04,col,metal),.04,weight);
 m.roughness=max(.001,rough);
 return true;
}
#undef READ
#undef CB
