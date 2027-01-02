RWTexture2D<float2> motion:register(u3);
RWTexture2D<uint> nowL:register(u8);
RWTexture2D<uint> oldL:register(u9);
cbuffer Config:register(b0){uint layers,w,h,rr,reset;};
// Conservative block flow in input pixels, current -> previous.
// Reject weak texture and prefer zero motion on repeated patterns.
[numthreads(8,8,1)]
void flow(uint2 tile:SV_DispatchThreadID){
 int2 p=tile*8;
 if(p.x>=w||p.y>=h)return;
 int2 hi=int2(w,h)-1;
 int2 best=0;
 if(!reset){
  uint samples[9];uint lo=65535,high=0;
  [unroll]for(int i=0;i<9;i++){
   uint v=nowL[min(hi,p+int2(i%3,i/3)*3+1)];
   samples[i]=v;lo=min(lo,v);high=max(high,v);
  }
  if(high-lo>20){
   uint score=0xffffffff;
   [loop]for(int stride=8;stride;stride/=2){
    int2 origin=best;
    [loop] for(int k=0;k<9;k++){
     int2 shift=origin+(int2(k%3,k/3)-1)*stride;
     uint err=2*(abs(shift.x)+abs(shift.y));
     [unroll]for(int j=0;j<9;j++){
      int2 t=clamp(p+int2(j%3,j/3)*3+1+shift,0,hi);
      err+=abs(int(samples[j])-int(oldL[t]));
     }
     if(err<score){score=err;best=shift;}
    }
    if(score==0)break;
   }
   if(score>3*(high-lo))best=0;
  }
 }
 for(int y=0;y<8&&p.y+y<h;y++)for(int x=0;x<8&&p.x+x<w;x++)motion[p+int2(x,y)]=float2(best);
}
