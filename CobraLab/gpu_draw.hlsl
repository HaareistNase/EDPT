#include "material.hlsli"
RaytracingAccelerationStructure world : register(t0);
Texture2D<float4> base : register(t1);
Texture2D<float4> normals : register(t3);
Texture2D<float4> specular : register(t4);
Texture2D<float3> emission : register(t5);
Texture2D<uint4> records : register(t6);
Texture2D<float3> beforeFlare : register(t15);
Texture2D<float3> afterFlare : register(t16);
cbuffer LayerFlags : register(b0) { uint activeLayers;  };
Texture2D<float3> headBefore:register(t19);
Texture2D<float3> headAfter:register(t20);
Texture2D<float4> planetHDR : register(t18);
Texture2D<float3> cones : register(t17);
Texture2D<float3> sky : register(t8);
RWTexture2D<float4> image : register(u0);


bool overlay(uint4 r){
    if(r.y==0xffffffff)return false;
    if(r.y==0xfffffffe)return r.x==20||r.x==21||r.x>=30;
    return (r.x&0x80000000)!=0;
}

// PS 8fe221f3. VS 0e35f1fe emits isFar=1. The view rotation preserves length.
bool accepts(uint4 record,uint primitive,float2 bary,bool front,float distanceToEye,uint2 p){
    if(record.y==0xffffffff)return false;
    if(record.y!=0xfffffffe)return front;
    if(record.x==27){
        uint4 d=packedAt(record.z);
        float4 mask;float ignored,alpha;
        if(!sampleLayer(vertexUV(3*primitive),vertexUV(3*primitive+1),vertexUV(3*primitive+2),
           bary,d.zw,(d.xy&16383)+uint2(0,16384),mask,ignored,alpha,true,false,mipLimit(d)))return false;
        return mask.r>=f16tof32(packedAt(record.z+11).x);
    }
    if(!front)return false;
    if(record.x!=13)return true;
    static const uint bayer[64]={
      0,48,12,60,3,51,15,63,32,16,44,28,35,19,47,31,
      8,56,4,52,11,59,7,55,40,24,36,20,43,27,39,23,
      2,50,14,62,1,49,13,61,34,18,46,30,33,17,45,29,
      10,58,6,54,9,57,5,53,42,26,38,22,41,25,37,21};
    float2 fade=f16tof32(packedAt(record.z+12).xy);
    return distanceToEye>=lerp(fade.x,fade.y,(bayer[(p.y&7)*8+(p.x&7)]+.5)/64.);
}

#if defined(PATH28_LIGHT) || defined(LIT)
#define ENABLE_DIRECT
#ifdef EDPT_REFERENCE77
#include "direct77.hlsli"
#else
#include "direct.hlsli"
#endif
#endif
#include "transfer.hlsli"

[numthreads(8,8,1)]
void main(uint2 p : SV_DispatchThreadID) {
    uint2 extent;image.GetDimensions(extent.x,extent.y);
    if(any(p>=extent))return;
    float2 samplePos=float2(p)+.5;

#ifdef LIT
    // Neither sky nor a verified native planet pixel uses a primary hit.
    bool surface=any(base[p]) || any(normals[p]) || any(specular[p]);
    float4 originalPlanet=0;
    [branch] if(activeLayers & 4)originalPlanet=planetHDR[p];
    [branch] if(!surface || originalPlanet.a>0){
        float3 rgb=originalPlanet.rgb;
        if(originalPlanet.a==0){
            rgb=max(sky[p],0);
            [branch] if(activeLayers & 2){
                float3 shafts=cones[p];
                if(all(isfinite(shafts)))rgb+=shafts;
            }
        }
        [branch] if(activeLayers & 1){
            float3 delta=afterFlare[p]-beforeFlare[p];
            if(all(isfinite(delta)))rgb+=max(0,delta);
        }
        image[p]=float4(rgb,0);

        return;
    }
#endif
    const uint slot=36*68*120*2;
    float focal=asfloat(records[uint2(slot%1024+1,slot/1024)].w);
    if(!(focal>300 && focal<30000)) focal=1870.615;
    focal*=extent.y/2160.0;
    float2 xy=(samplePos-float2(extent)*.5)*float2(1,-1);
    RayDesc ray={float3(0,0,0),0.025,float3(xy/focal,1),1e7};
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES|RAY_FLAG_FORCE_NON_OPAQUE> hit;
    uint normalPrimitive=0xffffffff;
#ifndef LIT
    bool surface=any(base[p]) || any(normals[p]) || any(specular[p]);
#endif
    bool visible=false,edgeHit=false;
    float nearestOverlay, depthOnly;
    // Depth-writing geometry alone limits the GreaterEqual decal pass.
    for(uint i=0;i<=12;i++){
        if(i){
            uint j=i-1;
            float radius=j<4?1./256:(j<8?1./16:.499);
            float2 offset=float2((j&1)?radius:-radius,(j&2)?radius:-radius);
            ray.Direction=float3((xy+offset)/focal,1);
        }
        nearestOverlay=1e30; depthOnly=1e30;
        hit.TraceRayInline(world,0,255,ray);
        while(hit.Proceed()){
            uint candidate=hit.CandidatePrimitiveIndex();
            uint4 record=links[uint2(candidate%4096,candidate/4096)];
            // Null PS prepass has depth writes but no material. Keep it
            // separate so equal-depth colour draws can still pass GreaterEqual.
            if(record.y==0xffffffff && record.x==0){
                depthOnly=min(depthOnly,hit.CandidateTriangleRayT());
                continue;
            }
            if(accepts(record,candidate,hit.CandidateTriangleBarycentrics(),hit.CandidateTriangleFrontFace(),hit.CandidateTriangleRayT()*length(ray.Direction),p)){
                if(overlay(record))nearestOverlay=min(nearestOverlay,hit.CandidateTriangleRayT());
                else hit.CommitNonOpaqueTriangleHit();
            }else if(!i && record.x==6 && record.y==0xffffffff)normalPrimitive=candidate;
        }
        visible=hit.CommittedStatus()==COMMITTED_TRIANGLE_HIT;
        if(visible||nearestOverlay<=ray.TMax){edgeHit=i!=0;break;}
        if(!surface||!(any(base[p])||any(specular[p])||normals[p].x>0))break;
    }
    if(!surface && depthOnly<=ray.TMax){
        visible=false;
        ray.TMax=depthOnly;
    }
    uint id=visible?hit.CommittedPrimitiveIndex():0;
    uint hitSolid=id;
    float2 solidBary=visible?hit.CommittedTriangleBarycentrics():0;
    if(visible)ray.TMax=hit.CommittedRayT();

#ifdef NORMAL_DECAL_AUDIT
    // DX11 reads a snapshot and replaces GB0.yz. Last submitted visible
    // decal wins, independently of BVH visitation and material binding.
    ray.TMax=min(depthOnly,ray.TMax);
    hit.TraceRayInline(world,0,255,ray);
    uint winner=0;
    while(hit.Proceed()){
        uint k=hit.CandidatePrimitiveIndex();
        uint4 d=links[uint2(k%4096,k/4096)];
        if(d.y==0xffffffff && d.x==6 && hit.CandidateTriangleFrontFace())
            winner=max(winner,k+1);
    }
    image[p]=float4(uint4(winner,winner>>8,winner>>16,winner>>24)&255)/255.;
    return;
#endif
#ifdef DEPTH_AUDIT
    // Raw D32-compatible reversed depth of the accepted solid, before overlays.
    uint bits=(visible||depthOnly<=ray.TMax)?asuint(.025/min(depthOnly,ray.TMax)):0;
    image[p]=float4(uint4(bits,bits>>8,bits>>16,bits>>24)&255)/255.;
    return;
#endif
    bool hasOverlay=nearestOverlay<=ray.TMax;
    bool normalOnly=!visible&&!hasOverlay&&normalPrimitive!=0xffffffff&&surface&&
        !any(base[p])&&!any(specular[p])&&!any(emission[p])&&normals[p].x==0;
    float3 color=surface&&!normalOnly?0:sky[p];
    Material mat=(Material)0;
    bool bound=false;
    uint layers=0,cursor=0;
    // Primitive ranges are appended in draw order. Revisit only pixels with
    // overlays, selecting the next submitted triangle including equal depths.
    for(;;){
        uint next=0xffffffff;
        float2 bary=solidBary;
        if(!visible && cursor==0)cursor=1;
        if(cursor==0 && visible)next=id;
        else if(hasOverlay){
            uint largestCandidate=0;
            hit.TraceRayInline(world,0,255,ray);
            while(hit.Proceed()){
                uint k=hit.CandidatePrimitiveIndex();
#ifdef FAST_OVERLAY
                // All overlay types pass accepts exactly when front-facing.
                if(k<cursor-1 || !hit.CandidateTriangleFrontFace())continue;
                if(overlay(links[uint2(k%4096,k/4096)])){
                    largestCandidate=max(largestCandidate,k);
                    if(k>=next)continue;
#else
                largestCandidate=max(largestCandidate,k);
                if(k<cursor-1 || k>=next)continue;
                uint4 r=links[uint2(k%4096,k/4096)];
                if(overlay(r)&&accepts(r,k,hit.CandidateTriangleBarycentrics(),hit.CandidateTriangleFrontFace(),0,p)){
#endif
                    next=k;bary=hit.CandidateTriangleBarycentrics();
                }
            }
            // Same ray and bounds on every replay. The next search would require
            // an ID strictly larger than every candidate, even rejected ones.
            if(next==largestCandidate)hasOverlay=false;
        }
        if(next==0xffffffff)break;
        Material current;
        if(!materialAt(next,bary,xy,current)){bound=false;break;}
        if(cursor==0 && visible){
            mat=current;bound=true;cursor=1;
        }else{
            uint4 desc=links[uint2(next%4096,next/4096)];
            bool preserve=desc.y==0xfffffffe && (desc.x==33||desc.x==34||desc.x==36||desc.x==37);
            float a=saturate(current.opacity);
            mat.diffuse=lerp(mat.diffuse,saturate(current.diffuse),a);
            mat.f0=lerp(mat.f0,saturate(current.f0),a);
            if(!preserve)mat.roughness=lerp(mat.roughness,saturate(current.roughness),a);
            if(a>0)layers++;
            if(a>=1&&!preserve){bound=true;id=next;}
            cursor=next+2;
        }
        if(!hasOverlay)break;
    }
    if(bound&&surface)color=mat.diffuse;
#ifdef ENABLE_DIRECT
    float vis=1;
    float3 radiance=surface?emission[p]:sky[p];
    if(visible && bound && surface)
        radiance=illuminate(mat,p,ray,hitSolid,vis);
#ifdef LIT
    // Single ground bounce. No replacement for missing hits or materials.
    [branch] if((activeLayers&96)==96 && visible && bound && surface && ray.TMax>10){
        float4 soil=planetHDR[uint2(0,extent.y)];
        float3 up=safeUnit(planetHDR[uint2(1,extent.y)].xyz);
        float4 sun=lampAt(0);
        float3 N=shadingNormal(p,up);
        float incidence=sun.w>0?saturate(dot(up,sun.xyz)):0;
        float hemisphere=saturate(.5-.5*dot(up,N));
        float3 groundLight=lampAt(1).rgb*soil.rgb*(incidence*soil.a*hemisphere*.318309886);
#ifndef ENV_SPECULAR
        radiance+=groundLight*saturate(mat.diffuse)*saturate(specular[p].w)*smoothstep(10,20,ray.TMax);
#else
        float fade=saturate(specular[p].w)*smoothstep(10,20,ray.TMax);
        radiance+=groundLight*saturate(mat.diffuse)*fade;
        float3 V=-safeUnit(ray.Direction);
        float3 R=reflect(-V,N);
        uint flags=uint(round(255*base[p].w));
        float3 f0=((flags&64)&&!(flags&128))?mat.f0.xxx:mat.f0;
        float3 F=envResponse(f0,mat.roughness,abs(dot(N,V)));
        float coverage=groundCoverage(-dot(R,up),mat.roughness);
        radiance+=lampAt(1).rgb*soil.rgb*(incidence*soil.a*coverage*.318309886*fade)*F;
#endif
    }
#endif
    radiance=max(radiance,0);
    // The sky and planet paths above already use original game pixels.
    [branch] if(activeLayers & 8){
        float3 lamp=headAfter[p]-headBefore[p];
        if(all(isfinite(lamp))) radiance+=max(0,lamp);
    }
    [branch] if(activeLayers & 2){
        float3 shafts=cones[p];
        if(all(isfinite(shafts))) radiance+=shafts;
    }
    [branch] if(activeLayers & 1){
        float3 flareDelta=afterFlare[p]-beforeFlare[p];
        radiance+=all(isfinite(flareDelta)) ? max(0,flareDelta) : 0;
    }
    image[p]=float4(radiance,vis);

#elif defined(SPEC_AUDIT)
    image[p]=float4(bound?saturate(mat.f0):specular[p].rgb,1);
#elif defined(PRIM_AUDIT)
    if(normalOnly)id=normalPrimitive;
    image[p]=float4(uint4(id,id>>8,id>>16,id>>24)&255)/255.;
#elif defined(MATERIAL_AUDIT)
    image[p]=float4(bound?(edgeHit?.5:1):0,min(layers,255u)/255.,bound?saturate(mat.roughness):(normalOnly?1:0),1);
#else
    image[p]=float4(encodeSRGB(color),1);
#endif
}



