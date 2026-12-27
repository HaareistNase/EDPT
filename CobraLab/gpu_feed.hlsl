Buffer<float4> positions:register(t0);
RWTexture2D<float4> xyz:register(u0);
StructuredBuffer<float4> cameraLights:register(t11);
float3 viewPoint(uint i){
 float4 v=positions[i];
 float f=cameraLights[1].w;
 return float3(v.xy*float2(1920,1080)/(f>0?f:1870.615),v.w);
}
[numthreads(64,1,1)]
void convert(uint2 p:SV_DispatchThreadID){
 uint i=3*(p.y*4096+p.x);
 uint capacity;positions.GetDimensions(capacity);
 if(i+2>=capacity)return;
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

struct Recorded {float4 p:SV_Position;};
Recorded recorded(float3 pos:POSITION){
 Recorded o;o.p=float4(pos.x*.97427863,pos.y*1.7320508,.025,pos.z);return o;
}
Texture2D<float3> beforePanel:register(t1);
Texture2D<float3> afterPanel:register(t2);
Texture2D<float3> afterFlare:register(t3);
Texture2D<float3> afterUi:register(t4);
RWTexture2D<float4> isolated:register(u1);
RWTexture2D<float4> glare:register(u2);
Texture2D<float3> beforeEffects:register(t5);
Texture2D<float4> lateBefore:register(t6);
Texture2D<float4> lateAfter:register(t7);
Texture2D<float3> dockedFlag:register(t10);
Texture2D<float3> sideFlag:register(t9);
Texture2D<float3> menuFlag:register(t8);
// Estimate transmitted background from the channel least affected by added light.
float4 foreground(float3 bg,float3 fg){
 float3 loss=saturate((bg-fg)/max(bg,.003));
 float alpha=max(loss.r,max(loss.g,loss.b));
 float3 ink=max(0,fg-bg*(1-alpha));
 return float4(ink,alpha);
}
// Bright artwork can hide the channel loss used to infer alpha. Recover
// coverage from nearby backing pixels before subtracting the background.
float4 panelLayer(uint2 p,float3 bg,float3 fg,uint stage){
 float4 layer=foreground(bg,fg);
 if(layer.a<.99 && any(abs(fg-bg)>.00001)){
   float backing=0;
   [unroll]for(int i=0;i<4;i++){
     int2 q=clamp(int2(p)+int2((i&1)?40:-40,(i&2)?24:-24),0,int2(3839,2159));
     float3 x,y;
     if(stage==0){x=beforePanel[q];y=afterPanel[q];}
     else if(stage==1){x=afterFlare[q];y=afterUi[q];}
     else{x=pow(saturate(lateBefore[q].rgb),2.2);y=pow(saturate(lateAfter[q].rgb),2.2);}
     backing+=smoothstep(.86,.99,foreground(x,y).a);
   }
   float coverage=smoothstep(1,3,backing)*smoothstep(.006,.026,dot(layer.rgb,float3(.2126,.7152,.0722)));
   layer=lerp(layer,float4(fg,1),coverage);
 }
 return layer;
}
groupshared uint dimVotes,changedVotes;
[numthreads(8,8,1)]
void isolate(uint2 p:SV_DispatchThreadID){
 // Identical full-frame probes per group, independent of the menu layout.
 uint2 cell=p%8;
 if(!any(cell)){dimVotes=0;changedVotes=0;}
 GroupMemoryBarrierWithGroupSync();
 uint2 probe=cell*uint2(480,270)+uint2(240,135);
 uint lw,lh;lateBefore.GetDimensions(lw,lh);
 float3 weights=float3(.2126,.7152,.0722);
 float pre=dot(afterFlare[probe],weights),post=dot(afterUi[probe],weights);
 float prev=lw?dot(lateBefore[probe].rgb,weights):0;
 float nextValue=lw?dot(lateAfter[probe].rgb,weights):0;
 uint votes=(pre>.006?1u:0u)+(pre>.006 && post<pre*.14?256u:0u)
           +(prev>.09?65536u:0u)+(prev>.09 && nextValue<prev*.34?16777216u:0u);
 InterlockedAdd(dimVotes,votes);
 // Full-screen artwork may replace even dark pixels without dimming them.
 InterlockedAdd(changedVotes,(abs(post-pre)>.001?1u:0u)+(abs(prev-nextValue)>.008?256u:0u));
 GroupMemoryBarrierWithGroupSync();
 uint dark=(dimVotes>>8)&255,lateDark=dimVotes>>24;
 bool modal=dark>=6 && dark*5>2*(dimVotes&255);
 bool lateModal=lateDark>=6 && lateDark*5>2*((dimVotes>>16)&255);
 bool lateCover=lw>0 && ((changedVotes>>8)&255)>=38;
 lateModal=lateModal || lateCover;
 modal=modal || (changedVotes&255)>=38;
 float3 a=beforePanel[p],b=afterPanel[p],c=afterFlare[p],d=afterUi[p];
 float4 first=panelLayer(p,a,b,0),last=panelLayer(p,c,d,1);
 uint menuWidth,menuHeight;menuFlag.GetDimensions(menuWidth,menuHeight);
 if(menuWidth>0 || modal || lateModal){
  // A full-screen replacement already contains its own black backing.
  float3 menu=lateModal?0:(modal || menuWidth>0?d:last.rgb);
  uint w,h;lateBefore.GetDimensions(w,h);
  if(w>0){
   float3 bg=pow(saturate(lateBefore[p].rgb),2.2),fg=pow(saturate(lateAfter[p].rgb),2.2);
   float4 layer=panelLayer(p,bg,fg,2);
   if(lateModal)layer=float4(fg,1);
   menu=menu*(1-layer.a)+layer.rgb/max(.2,5*(1-fg));
  }
  glare[p]=0;
  isolated[p]=float4(sqrt(saturate(menu)),1);
  return;
 }
 float3 ui=first.rgb*(1-last.a)+last.rgb;
 // Reduce green only on warm HUD glyphs, before merging the scene effects.
 float warm=smoothstep(.01,.08,ui.r-ui.g)*saturate((ui.g-ui.b)*40);
 ui.g*=1-.47*warm;
 // Compress weak additive fringes before display gamma, retaining thin strokes.
 float peak=max(ui.r,max(ui.g,ui.b));
 ui*=lerp(.30,1,smoothstep(.0004,.018,peak));
 float opacity=1-(1-first.a)*(1-last.a);
 // Keep scene effects in linear light and behind both HUD layers.
 
 float3 fx=max(0,a-beforeEffects[p]);
 // Recover concentrated shafts above the slowly varying atmospheric layer.
 float3 broad=0;
 [unroll]for(int k=0;k<4;k++){
  int2 offset=int2((k&1)?52:-52,(k&2)?52:-52);
  int2 q=clamp(int2(p)+offset,int2(0,0),int2(3839,2159));
  broad+=max(0,beforePanel[q]-beforeEffects[q])*.25;
 }
 float excess=dot(fx-broad,float3(.2126,.7152,.0722));
 float3 ink=.84*ui+fx*(1-opacity)*.68*smoothstep(.002,.085,excess);
 uint width,height;lateBefore.GetDimensions(width,height);
 if(width!=0){
  // Reverse the display curve for the overlay only. Unchanged pixels contribute zero.
  float3 bg=pow(lateBefore[p].rgb,2.2),fg=pow(lateAfter[p].rgb,2.2);
  float4 overlay=panelLayer(p,bg,fg,2);
  ink=ink*(1-overlay.a)+overlay.rgb/max(.2,5*(1-fg));
  opacity+=overlay.a*(1-opacity);
 }
 uint sideWidth,sideHeight;sideFlag.GetDimensions(sideWidth,sideHeight);
 // The status feed stays independent of head pose and moving radar contacts.
 uint dockWidth,dockHeight;dockedFlag.GetDimensions(dockWidth,dockHeight);
 float2 screen=(float2(p)+.5)/float2(3840,2160);
 float peripheral=smoothstep(.115,.215,abs(screen.x-.5));
 float panel=smoothstep(.15,.55,opacity);
 float stroke=smoothstep(.025,.11,peak);
 float original=opacity;
 opacity=lerp(original,1,panel);
 if(sideWidth){
   // Darken only covered pixels on focused instrument panels.
   opacity=max(opacity,.94*smoothstep(.035,.24,original));
 }else{
   float radar=dockWidth?0:smoothstep(.48,.64,screen.y)*(1-smoothstep(.17,.33,abs(screen.x-.5)));
   float glass=lerp(peripheral*(1-smoothstep(.01,.12,last.a)),1,radar);
   float backing=glass*(1-smoothstep(.003,.035,peak));
   opacity=lerp(opacity,original*lerp(.69,.28,radar),backing);
 }
 ink*=lerp(1,lerp(.46,1.35,stroke),panel);
 opacity=max(opacity,.97*stroke);
 glare[p]=float4(sqrt(saturate((c-b)*.5)),sqrt(saturate(min(fx.r,min(fx.g,fx.b))*(1-smoothstep(.002,.085,excess))*(1-opacity))));
 isolated[p]=float4(sqrt(saturate(ink)),opacity);
}
