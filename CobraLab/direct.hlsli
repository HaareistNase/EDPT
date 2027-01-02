#include "light_layout.h"
#ifdef ENV_SPECULAR
#include "environment.hlsli"
#endif
// Path28: direct illumination before post and HUD. All distances in view space.
static const uint lampBase=36*68*120*2;
uint4 cellAt(uint i){return records[uint2(i%1024,i/1024)];}
float4 lampAt(uint i){return asfloat(cellAt(lampBase+i));}
float3 safeUnit(float3 x){return x*rsqrt(max(dot(x,x),1e-22));}
float3 shadingNormal(uint2 p,float3 face){
    // GB0 is the post-decal normal for all material families.
    float2 q=4*normals[p].yz-2;
    float d=dot(q,q);
    return d<=4.012 ? safeUnit(float3(q*sqrt(saturate(1-d*.25)),d*.5-1)):face;
}
float3 reflectance(Material m,float3 N,float3 V,float3 L,uint flags,float ao,float specGain){
    if((flags&32) && dot(N,L)<0)N=-N;
    float nl=saturate(dot(N,L)),nv=saturate(dot(N,V));
    float3 H=safeUnit(V+L);
    float nh=saturate(dot(N,H));
    float a=clamp(m.roughness,.05,1);a*=a;
    float term=min(1.,1.000001+nh*nh*(a*a-1));
    float D=a*a/(3.14159265*term*term);
    float G=rcp((nv*(2-a)+a)*(nl*(2-a)+a));
    float3 f0=((flags&64)&&!(flags&128))?m.f0.xxx:m.f0;
    float3 F=lerp(f0,1,pow(saturate(1-abs(dot(L,H))),5));
    float diffuseAO=(flags&128)?1:ao;
    float glossAO=specVisibility(diffuseAO,float(flags>>8)/255.);
    return nl*(diffuseAO*m.diffuse*.318309886+glossAO*D*G*F*specGain);
}
bool blocker(float3 origin,float3 dir,float nearT,float farT,uint self,uint2 p,out uint kHit){
    RayDesc shadow={origin,nearT,dir,farT};
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES|RAY_FLAG_FORCE_NON_OPAQUE|RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
    q.TraceRayInline(world,0,255,shadow);
    while(q.Proceed()){
        uint k=(q.CandidateInstanceID()+q.CandidatePrimitiveIndex());
        if(k==self)continue;
        uint4 r=links[uint2(k%4096,k/4096)];
        // Exclude screen-space decals, normal-only passes and the dithered glass.
        if(overlay(r)||(r.y==0xffffffff && r.x!=0 && r.x!=28)||(r.y==0xfffffffe && r.x==13))continue;
#ifdef FAST_SHADOW
        [branch] if(r.y==0xfffffffe && (r.x==27||r.x==42)) if(!accepts(r,k,q.CandidateTriangleBarycentrics(),true,0,p))continue;
#else
        if(r.y==0xfffffffe && (r.x==27||r.x==42) && !accepts(r,k,q.CandidateTriangleBarycentrics(),true,0,p))continue;
#endif
        q.CommitNonOpaqueTriangleHit();
    }
    kHit=0xffffffff;
    if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)return false;
    uint id=(q.CommittedInstanceID()+q.CommittedPrimitiveIndex());
    if(links[uint2(id%4096,id/4096)].y==0)kHit=id;
    return true;
}

bool occluded(float3 origin,float3 dir,float nearT,float farT,uint self,uint2 p){
    uint ignored;
    return blocker(origin,dir,nearT,farT,self,p,ignored);
}
// Secondary shadow samples can reuse a confirmed opaque triangle only
// after testing their own origin and direction. Ambiguous hits, masks,
// glass and misses always go through normal traversal.
bool coversRay(float3 o,float3 dir,float bias,uint k,float limit=1e7){
    float3 a=vertices[k*3].xyz;
    float3 e1=vertices[k*3+1].xyz-a,e2=vertices[k*3+2].xyz-a;
    float3 h=cross(dir,e2),s=o-a,q=cross(s,e1);
    float det=dot(e1,h);
    if(!(abs(det)>1e-20))return false;
    float3 u=float3(dot(s,h),dot(dir,q),dot(e2,q))/det;
    float scale=max(length(e1),length(e2));
    float safety=0.00002*(length(o)+length(a)+scale+abs(u.z));
    float edge=min(min(u.x,u.y),1-u.x-u.y);
    // Only accept well-conditioned interior hits. At grazing angles
    // the axial error grows with the inverse projected triangle area.
    float margin=min(u.z-bias,limit-u.z);
    return edge*abs(det)>2*scale*safety && margin*abs(det)>scale*scale*safety;
}
// Positions are snapped to 1/256 pixel in viewPoint. Allow two
// subpixel units for snap differences and a relative FP32 error bound.
// A full pixel here can otherwise move the origin through a nearby wall.

#ifdef FOOT_SHADOWS
// Only exchange opaque triangle IDs, never a visibility bit. Read active lanes only.
uint neighborID(uint cached,uint2 p){
    uint lane=WaveGetLaneIndex(), peer=lane^1u;
    uint4 active=WaveActiveBallot(true);
    bool paired=(active[peer>>5] & (1u<<(peer&31)))!=0;
    uint3 other=WaveReadLaneAt(uint3(cached,p),paired?peer:lane);
    return paired && all(other.yz==(p^uint2(1,0))) ? other.x:0xffffffff;
}
bool neighborBlocks(uint k,uint self,float3 origin,float3 dir,float bias,float endT){
    [branch] if(k==0xffffffff || k==self)return false;
    return coversRay(origin,dir,bias,k,endT);
}
#endif
float shadowBias(float3 P){
    float scale=max(abs(P.x),max(abs(P.y),abs(P.z)));
    return max(.004,abs(P.z)/(128*lampAt(1).w)+scale*0.000002);
}
bool tubeVisible(float3 P,float3 face,float3 d,float emitterRadius,uint solid,uint2 p,inout uint lastTube){
    float bias=shadowBias(P);
    float3 offset=face*(dot(face,d)<0?-bias:bias);
    float3 path=d-offset;
    float endT=length(path)-max(emitterRadius,bias);
#ifdef FAST_SHADOW
    [branch] if(endT<=bias)return true;
    float3 dir=safeUnit(path);

    [branch] if(lastTube!=0xffffffff)if(coversRay(P+offset,dir,bias,lastTube,endT))return false;


#ifdef FOOT_SHADOWS
    bool lead=(p.x&1)==0;
    bool closed=false;
    [branch] if(lead)closed=blocker(P+offset,dir,bias,endT,solid,p,lastTube);
    uint peer=neighborID(lead?lastTube:0xffffffff,p);
    [branch] if(!lead){
        [branch] if(neighborBlocks(peer,solid,P+offset,dir,bias,endT)){
            lastTube=peer;
            closed=true;
        }else closed=blocker(P+offset,dir,bias,endT,solid,p,lastTube);
    }
    return !closed;
#else
    return !blocker(P+offset,dir,bias,endT,solid,p,lastTube);
#endif
#else
    return endT<=bias || !occluded(P+offset,safeUnit(path),bias,endT,solid,p);
#endif
}
// A binary visibility with exactly zero projected weight cannot affect the numerator.
// Keep the denominator and the unweighted checkerboard center sample unchanged.
float weightedHit(float weight,float3 P,float3 face,float3 d,float emitterRadius,uint solid,uint2 p,inout uint lastTube){
    [branch] if(weight==0)return 0;
    return tubeVisible(P,face,d,emitterRadius,solid,p,lastTube)?1:0;
}
// Finite segment illumination. Diffuse integrates the two endpoint directions.
// The specular representative point follows the reflected view ray instead.
float3 tubeLight(Material m,float3 P,float3 face,float3 N,float3 V,uint flags,float ao,
                 float3 center,float3 axis,float4 profile,uint solid,uint2 p){
    uint lastTube=0xffffffff;
    // End shadow rays at the emitting surface, even when its mesh enters view.
    float emitterRadius=(activeLayers&256)?max(.1,profile.x):.1;
    float3 mid=center-P;
    float axis2=max(dot(axis,axis),1e-10);
    float3 nearest=mid-axis*clamp(dot(mid,axis)/axis2,-1.,1.);
    float d2=max(.01,dot(nearest,nearest));
    if(d2>=profile.w*profile.w)return 0;
    float u=d2/(profile.w*profile.w);
    float fall=1-u*u;
    if((flags&32)&&dot(N,mid)<0)N=-N;
    float3 A=mid-axis,B=mid+axis;
    uint mask=asuint(profile.z);
    float2 occ=(flags&128)?float2(1,1):1-(1-ao)*float2(f16tof32(mask),f16tof32(mask>>16));
    float cosine=saturate(.5*dot(N,safeUnit(A)+safeUnit(B)));
    float3 result=0;
    // This guard affects only the diffuse term. Black diffuse can still have Fresnel.
    [branch] if(cosine>0 && any(m.diffuse!=0) && occ.x!=0){
        // A single blocked point cannot determine visibility of a long tube.
        // Split at the angular bisector, sample the three visible directions
        // on the actual segment and weight by projected incidence.
        float visibility=0;
        if(axis2<=.01*d2)visibility=tubeVisible(P,face,nearest,emitterRadius,solid,p,lastTube)?1:0;
        else{
            float3 M=lerp(A,B,length(A)/max(length(A)+length(B),1e-6));
            float3 left=lerp(A,M,length(A)/max(length(A)+length(M),1e-6));
            float3 right=lerp(M,B,length(M)/max(length(M)+length(B),1e-6));
            float3 weights=max(0,float3(dot(N,safeUnit(left)),dot(N,safeUnit(M)),dot(N,safeUnit(right))));
            [branch] if(activeLayers&16){
                [branch] if((p.x^p.y)&1){
                    visibility=tubeVisible(P,face,M,emitterRadius,solid,p,lastTube)?1:0;
                }else{
                    float a=weightedHit(weights.x,P,face,left,emitterRadius,solid,p,lastTube);
                    float b=weightedHit(weights.z,P,face,right,emitterRadius,solid,p,lastTube);
                    visibility=(a*weights.x+b*weights.z)/max(1e-6,weights.x+weights.z);
                }
            }else{
            float3 hits=float3(weightedHit(weights.x,P,face,left,emitterRadius,solid,p,lastTube),
                                weightedHit(weights.y,P,face,M,emitterRadius,solid,p,lastTube),
                                weightedHit(weights.z,P,face,right,emitterRadius,solid,p,lastTube));
            visibility=dot(hits,weights)/max(1e-6,weights.x+weights.y+weights.z);
            }
        }
        result=m.diffuse*(visibility*occ.x*cosine*(2/3.14159265)*max(1.,2*length(axis))
                         /max(2.,2+length(A)*length(B)+dot(A,B)));
    }
    // occ.y already equals one for the AO bypass flag.
    [branch] if(profile.y>0 && occ.y!=0){
        float3 R=reflect(-V,N);
        float3 perp=axis-R*dot(axis,R);
        float t=clamp(-dot(mid,perp)/max(dot(perp,perp),1e-10),-1.,1.);
        float3 target=mid+t*axis;
        float3 radial=R*dot(target,R)-target;
        float3 l=target+radial*saturate(profile.x/max(length(radial),1e-6));
        float3 L=safeUnit(l);
#ifdef FAST_SHADOW
        [branch] if(dot(N,L)>0)if(tubeVisible(P,face,target,emitterRadius,solid,p,lastTube)){
#else
        if(dot(N,L)>0 && tubeVisible(P,face,target,emitterRadius,solid,p,lastTube)){
#endif
            float rough=clamp(m.roughness,.05,1);
            float alpha=rough*rough;
            float width=saturate(alpha+profile.x/max(2*length(l),1e-6));
            float norm=alpha/width;
            m.diffuse=0;
            result+=reflectance(m,N,V,L,flags&~32u,occ.y,profile.y*norm*norm/d2);
        }
    }
    return result*(fall*fall);
}
float3 sampleField(float3 coord,uint level,float3 face){
    uint3 b=(uint3)coord;
    float3 t=frac(coord);
    float3 sum=0;
    [unroll]for(uint k=0;k<8;k++){
        uint3 offset=uint3(k&1,(k>>1)&1,k>>2);
        uint3 c=b+offset;
        float3 w=lerp(1-t,t,float3(offset));
        uint4 v=cellAt(lampBase+PROBE_BASE+level*PROBE_COUNT+c.x+32*c.y+768*c.z);
        // Reject light concentrated behind the receiver plane. A broad
        // distribution straddling it fades continuously across the plane.
        float3 mean=(float3((v.w>>uint3(0,8,16))&255)-127)*(576./127);
        float3 toLight=mean+(float3(offset)-t)*(32u<<level);
        float width=max(5.,(v.w>>24)*(576./255));
        float front=smoothstep(-width,width,dot(face,toLight));
        sum+=w.x*w.y*w.z*asfloat(v.xyz)*front;
    }
    return sum;
}
float3 indirectField(float3 P,float3 face){
    // Keep the near-plane fade independent of cascade selection. Blend only
    // across side and far edges, never add two full contributions.
    float3 nearCoord=P/32+float3(15.5,11.5,0);
    float3 edge=min(nearCoord,float3(31,23,47)-nearCoord);
    float weightNear=saturate(min(edge.x,min(edge.y,47-nearCoord.z)));
    float3 result=0;
    if(weightNear>0){
        float3 nearSample=sampleField(nearCoord,0,face);
        if(weightNear==1)return nearSample*saturate(min(edge.x,min(edge.y,edge.z)));
        result=nearSample*(weightNear*saturate(nearCoord.z));
    }
    float remaining=(1-weightNear)*saturate(nearCoord.z);
    [loop]for(uint level=1;level<PROBE_LEVELS;level++){
        float3 coord=P/(32u<<level)+float3(15.5,11.5,0);
        float2 side=min(coord.xy,float2(31,23)-coord.xy);
        float weight=saturate(min(min(side.x,side.y),47-coord.z));
        if(weight>0){
            result+=remaining*weight*sampleField(coord,level,face);
            if(weight==1)break;
            remaining*=1-weight;
        }
    }
    return result;
}
float3 illuminate(Material m,uint2 p,RayDesc ray,uint solid,out float visibility){
    float3 P=ray.Direction*ray.TMax,V=-safeUnit(P);
    float3 a=vertices[3*solid].xyz;
    float3 face=safeUnit(cross(vertices[3*solid+1].xyz-a,vertices[3*solid+2].xyz-a));
    if(dot(face,V)<0)face=-face;
    float3 N=shadingNormal(p,face);
    uint flags=uint(round(255*base[p].w));
    // Low byte remains the original material flags.
    flags|=uint(round(255*ridgeAt(p)))<<8;
    float ao=specular[p].w;
    float4 sun=lampAt(0);
    float3 direct=0,local=0;
    visibility=1;
    if(sun.w>0 && (dot(N,sun.xyz)>0 || (flags&32))){
        // One projected pixel in view-space units, with a 4 mm near-field floor.
        float footprint=abs(P.z)/lampAt(1).w;
        const float minimumBias=.004;
        float bias=shadowBias(P);
        float3 offset=face*(dot(face,sun.xyz)<0?-bias:bias);
        float3 L=sun.xyz;
        float3 U=safeUnit(cross(L,abs(L.y)<.9?float3(0,1,0):float3(1,0,0)));
        float3 W=cross(L,U);
        // Fixed symmetric quadrature over a small solar disk.
        float3 origin=P+offset;
        bool reduced=(activeLayers&16)!=0;
        bool useCenter=!reduced || ((p.x^p.y)&1)==0;
        uint lastBlock=0xffffffff;
        float center=0;
        [branch] if(useCenter)center=blocker(origin,L,bias,1e7,solid,p,lastBlock)?0:1;
        float lit=center;
        float3 openAxis=0;
        float radius=min(.55*footprint,bias);
        [loop] for(int j=0;j<(reduced?2:4);j++){
            float3 axis=(reduced?((p.x&1)?W:U):(j<2?U:W))*((j&1)?-1:1);
            float3 side=axis*.0035;
            float3 tangent=axis-face*dot(axis,face);
            float3 o=origin+radius*tangent,dir=safeUnit(L+side);

    [branch] if(lastBlock!=0xffffffff){
                if(coversRay(o,dir,bias,lastBlock))continue;
            }

    if(!blocker(o,dir,bias,1e7,solid,p,lastBlock)){
                openAxis=axis;
                lit+=1;
            }
        }
        visibility=reduced?lit/(useCenter?3.0:2.0):lit*.2;
        // An isolated outer tap represents a 90 degree sector. Replace it
        // with equal-area samples on either side of the original direction.
        // Fade out as the projected footprint overtakes the near-field bias.
        float contact=1-smoothstep(.5*minimumBias,minimumBias,footprint);
        [branch] if(!reduced && lit==1 && center==0 && contact>0){
            float3 ortho=cross(L,openAxis);
            float sector=0;
            [loop] for(int k=0;k<4;k++){
                float3 axis=(.92387953*openAxis+((k&1)?.38268343:-.38268343)*ortho)
                    *((k&2)?.89442719:.63245553);
                float3 tangent=axis-face*dot(axis,face);
                sector+=occluded(origin+radius*tangent,safeUnit(L+axis*.0035),bias,1e7,solid,p)?0:1;
            }
            visibility=lerp(visibility,sector*.05,contact);
        }
        direct=visibility*lampAt(1).xyz*reflectance(m,N,V,sun.xyz,flags,ao,1);
    }
    uint z=(uint)clamp(floor(2*log2(max(P.z,.0625))+8),0.,35.);
    uint2 gridExtent;base.GetDimensions(gridExtent.x,gridExtent.y);
    uint2 cellXY=((2*p+1)*uint2(3840,2160))/(64*gridExtent);
    uint tile=2*((z*68+cellXY.y)*120+cellXY.x);
    uint4 portal=records[uint2(0,LIGHT_ROWS-1)];
     // Keep the tube model stable while walking across the 10 m depth boundary.
    bool useTubes=(activeLayers&256)!=0 || portal.x!=0 || (portal.y!=0 && P.z>10);
    uint4 hiIDs=cellAt(tile+1);
    uint start=hiIDs.w>>16;
    bool scan=start==65535;
    uint total=scan?portal.z:(hiIDs.w&65535);
    uint block=(z*5+(cellXY.y>>4))*8+(cellXY.x>>4);
    uint lastLocal=0xffffffff;
#if LIGHT_TEST == 5 || LIGHT_TEST == 7
    uint olderLocal=0xffffffff;
#endif
#if LIGHT_TEST >= 1 && LIGHT_TEST <= 4 || LIGHT_TEST == 7
    float3 skipped=0;
#endif
    uint4 ids=cellAt(tile);
    [loop]for(uint n=0;n<total;n++){
            if(n==8)ids=hiIDs;
            [branch] if(!scan && n>=14 && ((n-14)&7)==0)
                ids=cellAt(EXTRA_BASE+block*EXTRA_BLOCK+start+((n-14)>>3));
            uint i=scan?n+1:ids.x&65535u;
            ids=(ids>>16)|(ids.yzwx<<16);
            float4 pos=lampAt(2*i);
            float3 gap=pos.xyz-P;
            if(dot(gap,gap)>=pos.w*pos.w)continue;
            float4 shape=lampAt(SHAPE_BASE+i);
            float4 profile=lampAt(PROFILE_BASE+i);
            bool area=shape.w==-1 || shape.w==-2;
            bool spot=!area&&any(shape.xyz);
            float exposure=profile.x,specGain=profile.y;
            float angular=1;
            // The receiving triangle is skipped during traversal. Reject
            // emitters wholly behind a one-sided surface before offsetting.
            if(!(flags&32)){
                float reach=area?abs(dot(face,shape.xyz)):0;
                if(shape.w==-2)reach+=abs(dot(face,profile.xyz));
                if(dot(face,pos.xyz-P)+reach<=0)continue;
            }
            if(shape.w==-1){
                if(useTubes){
                    float3 tubeColor=lampAt(2*i+1).rgb;
                    float tubeExposure=lampAt(PROFILE_BASE).x;
                    [branch] if(!any(tubeColor!=0) || tubeExposure==0)continue;
                    local+=tubeColor*tubeExposure*
                        tubeLight(m,P,face,N,V,flags,ao,pos.xyz,shape.xyz,profile,solid,p);
                    continue;
                }
                profile.xyz=0;
            }
            if(area){
                // Closest point on a segment or an oriented rectangular emitter.
                float3 fromCenter=P-pos.xyz;
                if(shape.w==-2 && dot(fromCenter,cross(shape.xyz,profile.xyz))<0)continue;
                pos.xyz+=shape.xyz*clamp(dot(fromCenter,shape.xyz)/max(1e-8,dot(shape.xyz,shape.xyz)),-1.,1.);
                pos.xyz+=profile.xyz*clamp(dot(fromCenter,profile.xyz)/max(1e-8,dot(profile.xyz,profile.xyz)),-1.,1.);
                pos.w=profile.w;
                exposure=lampAt(PROFILE_BASE).x;
                specGain=1;
            }
            if(pos.w<=0)continue;
            float3 d=pos.xyz-P;
            float4 col=lampAt(2*i+1);
            float d2=max(dot(d,d),max(col.w*col.w,1e-9));
            float u=d2/(pos.w*pos.w);
            if(u>=1)continue;
            if(spot){
                if(dot(d,d)<profile.x*profile.x)continue;
                float outer=f16tof32(asuint(shape.w)),inner=f16tof32(asuint(shape.w)>>16);
                float t=saturate((-dot(safeUnit(d),shape.xyz)-outer)/max(.0001,inner-outer));
                if(t<=0)continue;
                angular=pow(t,max(.01,profile.y));
                exposure=lampAt(PROFILE_BASE).x;
                specGain=1;
            }
#ifdef FAST_SHADOW
            if(!(flags&32) && dot(N,safeUnit(d))<=0)continue;
#endif
#ifdef FOOT_SHADOWS
            float fall=1-u*u;
            float3 proposed=local+col.rgb*(angular*exposure*fall*fall/d2)*reflectance(m,N,V,safeUnit(d),flags,ao,specGain);
            [branch] if(all(asuint(proposed)==asuint(local)))continue;
#if LIGHT_TEST >= 1 && LIGHT_TEST <= 4 || LIGHT_TEST == 7
            // Bound total omitted RGB per pixel, including the specular response.
            // Never assume a weak light is unshadowed.
            float3 nextSkipped=skipped+abs(proposed-local);
#if LIGHT_TEST == 1
            float3 limit=abs(local)/4096.;
#elif LIGHT_TEST == 2 || LIGHT_TEST == 7
            float3 limit=abs(local)/1024.;
#elif LIGHT_TEST == 3
            float3 limit=abs(local)/256.;
#else
            float3 limit=abs(local)*smoothstep(4.,12.,sqrt(d2))/256.;
#endif
            [branch] if(all(nextSkipped<=limit)){
                skipped=nextSkipped;
                continue;
            }
#endif
#endif
            // Stop at the spot's inner cutoff to exclude its own housing.
            // The attenuation radius alone can be much smaller than the fixture.
            {
                // Only structural zeros. A zero F0 does not imply zero Schlick response.
                [branch] if((!(flags&128) && ao==0) || !any(col.rgb!=0) || exposure==0 || angular==0)continue;
                float bias=shadowBias(P);
                float3 origin=P+face*(dot(face,d)<0?-bias:bias);
                float3 delta=pos.xyz-origin;
                float endT=length(delta)-max(bias,spot?max(col.w,profile.x):col.w);
#ifdef FAST_SHADOW
                [branch] if(endT>bias){
                    float3 dir=safeUnit(delta);

    [branch] if(lastLocal!=0xffffffff)if(coversRay(origin,dir,bias,lastLocal,endT))continue;


#ifdef FOOT_SHADOWS
#if LIGHT_TEST == 5 || LIGHT_TEST == 7
    // Re-test a second opaque triangle against this exact light segment.
    [branch] if(neighborBlocks(olderLocal,solid,origin,dir,bias,endT))continue;
    if(lastLocal!=0xffffffff)olderLocal=lastLocal;
#endif
#if LIGHT_TEST == 6
    // The wave's first active lane supplies a candidate, never a visibility bit.
    uint peerHit=WaveReadLaneFirst(lastLocal);
    [branch] if(peerHit!=lastLocal && neighborBlocks(peerHit,solid,origin,dir,bias,endT))continue;
#endif
    bool first=(p.x&1)==0;
    bool shadowed=false;
    [branch] if(first)shadowed=blocker(origin,dir,bias,endT,solid,p,lastLocal);
    uint candidate=neighborID(first?lastLocal:0xffffffff,p);
    [branch] if(!first){
        [branch] if(neighborBlocks(candidate,solid,origin,dir,bias,endT)){
            lastLocal=candidate;
            shadowed=true;
        }else shadowed=blocker(origin,dir,bias,endT,solid,p,lastLocal);
    }
    if(shadowed)continue;
#else
    if(blocker(origin,dir,bias,endT,solid,p,lastLocal))continue;
#endif

                }
#else
                if(endT>bias && occluded(origin,safeUnit(delta),bias,endT,solid,p))continue;
#endif
            }
#ifdef FOOT_SHADOWS
            local=proposed;
#else
            float fall=1-u*u;
            local+=col.rgb*(angular*exposure*fall*fall/d2)*reflectance(m,N,V,safeUnit(d),flags,ao,specGain);
#endif
    }
#ifdef SUN_ONLY
    return direct;
#elif defined(LOCAL_ONLY)
    return local;
#else
    float3 bounce=0;
    [branch] if((activeLayers&160)==32 && P.z>10 && records[uint2(0,LIGHT_ROWS-1)].x!=0)
    {
        float3 response=m.diffuse;
#ifdef ENV_SPECULAR
        float3 f0=((flags&64)&&!(flags&128))?m.f0.xxx:m.f0;
        response+=envResponse(f0,m.roughness,abs(dot(N,V)));
#endif
        bounce=indirectField(P,face)*smoothstep(10,20,P.z)*response*ao*(.25/3.14159265);
    }
    return direct+local+emission[p]+bounce;
#endif
}
