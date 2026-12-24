// One stochastic continuation per pixel and frame. No recursive shader calls.
uint hash93(uint x){
 x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
float rand93(inout uint state){
 state+=0x9e3779b9u;
 return ((hash93(state)>>9)+.5)/8388608.;
}
float high93(float3 a){return max(a.x,max(a.y,a.z));}
// Only attenuate the fitted ambient term. Direct and bounce paths trace visibility.
float contact98(float3 p,float3 n,float3 face,inout uint rng){
 float u=rand93(rng),phi=6.283185307*rand93(rng);
 float3 t=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
 float3 d=n*sqrt(1-u)+sqrt(u)*(t*cos(phi)+cross(n,t)*sin(phi));
 if(dot(face,d)<=0)return 1;
 return .44+.56*transmission(p+face*.0002,d,.035+.125*rand93(rng));
}
float3 path93(float3 p,float3 n,float3 face,float3 v,Mat m,uint depth,inout uint rng,inout uint flags){
 float3 sum=0,weight=1;
 [loop] for(uint j=0;j<depth;j++){
   float nv=max(.0001,dot(n,v));
   float3 F=schlick(m.f0,nv);
   float spec=high93(F),diff=high93((1-F)*m.diffuse);
   float prob=diff<=1e-6?1:clamp(spec/(diff+spec),.08,.92);
   bool glossyLobe=rand93(rng)<prob;
   float u=rand93(rng),phi=6.283185307*rand93(rng);
   float3 t=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
   float3 r=t*cos(phi)+cross(n,t)*sin(phi);
   float3 d;
   if(glossyLobe){
     float a2=pow(max(.025,m.r),4);
     // Isotropic GGX visible normals by sampling the stretched spherical cap.
     float alpha=sqrt(a2);
     float3 vhView=normalize(n*nv+alpha*(v-n*dot(n,v)));
     float z=1-u*(1+saturate(dot(vhView,n)));
     float3 cap=vhView+n*z+r*sqrt(saturate(1-z*z));
     float3 h=normalize(alpha*cap+(1-alpha)*max(0,dot(cap,n))*n);
     float vh=dot(v,h);
     if(vh<=0)break;
     d=reflect(-v,h);
     float nl=dot(n,d);
     if(nl<=0)break;
     // Visible-normal PDF cancels the view masking and NDF terms.
     weight*=schlick(m.f0,saturate(vh))*g1(nl,a2)/prob;
   }else{
     d=n*sqrt(1-u)+r*sqrt(u);
     weight*=m.diffuse*(1-schlick(m.f0,dot(v,normalize(v+d))))/(1-prob);
   }
   if(dot(face,d)<=0||high93(weight)<=0)break;
   if(j>=2){
     float survive=clamp(high93(weight),.08,.95);
     if(rand93(rng)>=survive)break;
     weight/=survive;
   }
   float3 x,y,f,e; Mat b;uint id;float tr;
   bool hit=segment(p+face*.0001,d,.00005,span*6,x,y,id,f,b,e,true,tr);
   if(!hit){
     sum+=weight*e;
     if(opts()&1048576)sum+=weight*tr*radianceAt(d,glossyLobe?m.r*.45:1.);
     break;
   }
   flags|=32;

   if(any(e>0))flags|=64;
   uint addr=16384+96*b.rid,kind=decoded.Load(addr);
   if(kind==2)e*=asfloat(decoded.Load(addr+8));
   sum+=weight*e;
   weight*=tr;
   if(high93(weight)<=0)break;
   p=x;n=y;face=f;v=-d;m=b;
   float3 l=normalize(sunDir.xyz);
   float3 direct=0;
   if(dot(n,l)>0&&dot(face,l)>0)
      direct=visibility(p+face*.0001,l)*brdf(m,n,v,l)*sunRGB.rgb*sunRGB.w;
   if(opts()&524288)direct+=localLighting(p,n,face,v,m);
   // V9.2 calibrated illumination on secondary surfaces.
   float3 fill=kind==1?(m.diffuse+m.f0)*hangar(addr,n):.09*m.diffuse;
   sum+=weight*(direct+fill);
 }
 return sum;
}
