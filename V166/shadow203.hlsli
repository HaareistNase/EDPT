// Cache one opaque cockpit blocker for successive lights at the same hit.
// The cockpit TLAS instances have identity transforms. Never cache panels,
// world-grid primitives or a previous visibility boolean.
bool blocked203(uint3 at,float3 o,float3 d,float eps,float endT){
 float3 a=asfloat(vertices.Load3(at.x));
 float3 u=asfloat(vertices.Load3(at.y))-a,v=asfloat(vertices.Load3(at.z))-a;
 float3 h=cross(d,v),s=o-a,q=cross(s,u);
 float det=dot(u,h);
 if(abs(det)<max(1e-10,1e-4*length(u)*length(v)))return false;
 float3 uvT=float3(dot(s,h),dot(d,q),dot(v,q))/det;
 return min(uvT.x,uvT.y)>.002 && uvT.x+uvT.y<.998 &&
        uvT.z>2*eps && uvT.z<endT-eps;
}
bool lamp203(float3 p,float eps,float3 d,float endT,inout uint3 at){
#if OMIT202 == 3
 return true;
#else
 float3 o=eye166()+ship166(p),dir=ship166(d);
 if(at.x && blocked203(at,o,dir,eps,endT))return false;
 RayDesc ray={o,eps,dir,endT};
 RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
 query.TraceRayInline(scene,0,255,ray);
 while(query.Proceed()){}
 if(query.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)return true;
 uint inst=query.CommittedInstanceIndex();
 if(inst>=33)return false;
 if(decoded.Load(4096+256*inst)==4){
  float3 x,n,f,g;uint id;Mat m;float tr;
  if(segment(o,dir,eps,endT,x,n,id,f,m,g,false,tr))return false;
  return tr>.5;
 }
 uint base=query.CommittedInstanceID()*4;
 at=base+8+12*vertices.Load3(base+8+12*vertices.Load(base)+query.CommittedPrimitiveIndex()*12);
 return false;
#endif
}
