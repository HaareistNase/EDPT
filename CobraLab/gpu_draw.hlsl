#include "material.hlsli"
RaytracingAccelerationStructure world : register(t0);
Texture2D<float4> base : register(t1);
Texture2D<float4> normals : register(t3);
Texture2D<float4> specular : register(t4);
Texture2D<float3> emission : register(t5);
Texture2D<uint4> records : register(t6);
Texture2D<float3> beforeFlare : register(t15);
Texture2D<float3> afterFlare : register(t16);
cbuffer LayerFlags : register(b0) { uint activeLayers; uint nvW,nvH,nvRR,nvReset,nvOnlyFG;  };
Texture2D<float3> envBefore:register(t22);
Texture2D<float3> envAfter:register(t23);
Texture2D<float3> headBefore:register(t19);
Texture2D<float> cockpitRidge:register(t21);
float ridgeAt(uint2 p){
    [branch] if(activeLayers&512u)return cockpitRidge[p];
    return 0;
}
float specVisibility(float ao,float ridge){
    return ao+.5*ridge*ao*(1-ao);
}
Texture2D<float3> headAfter:register(t20);
Texture2D<float4> planetHDR : register(t18);
Texture2D<float3> cones : register(t17);
Texture2D<float3> sky : register(t8);
RWTexture2D<float4> image : register(u0);


bool overlay(uint4 r){
    if(r.y==0xffffffff)return false;
    if(r.y==0xfffffffe)return r.x==20||r.x==21||(r.x>=30&&r.x<=41);
    return (r.x&0x80000000)!=0;
}

// PS 8fe221f3. VS 0e35f1fe emits isFar=1. The view rotation preserves length.
bool accepts(uint4 record,uint primitive,float2 bary,bool front,float distanceToEye,uint2 p){
    if(record.y==0xffffffff)return false;
    if(record.y!=0xfffffffe)return front;
    if(record.x==27||record.x==42){
        if(record.x==42&&!front)return false;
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
#include "direct.hlsli"
#endif
#include "transfer.hlsli"

#if defined(LIT) && defined(ENV_SPECULAR)
float3 terrainTap(float2 pixel,uint2 size){
    if(any(pixel<0)||any(pixel>=float2(size)))return 0;
    float4 sampleHDR=planetHDR[uint2(pixel)];
    return sampleHDR.rgb*sampleHDR.a;
}
float3 reflectedTerrain(float3 R,float rough,float focal,uint2 size){
    if(R.z<=0)return 0;
    float2 uv=.5*float2(size)+float2(R.x,-R.y)*(focal/R.z);
    // Five samples across the reflection lobe. Uncovered taps stay black.
    float radius=focal*rough*rough/R.z;
    float2 a=float2(radius,0),b=a.yx;
    return .4*terrainTap(uv,size)+.15*(terrainTap(uv+a,size)+terrainTap(uv-a,size)
          +terrainTap(uv+b,size)+terrainTap(uv-b,size));
}
#endif

#ifdef NV_TRACE
RWTexture2D<float4> nvColor:register(u1);
RWTexture2D<float> nvDepth:register(u2);
RWTexture2D<float4> nvDiff:register(u4);
RWTexture2D<float4> nvSpec:register(u5);
RWTexture2D<float4> nvNormal:register(u6);
RWTexture2D<float> nvDist:register(u7);
RWTexture2D<uint> nvLuma:register(u8);
void storeNV(uint2 q,float3 col,float depth,float3 diffuse,float3 spec,float3 n,float rough,float dist){
 col=all(isfinite(col))?clamp(col,0,65504):0;
 if(nvOnlyFG)image[q]=float4(col,1);
 else nvColor[q]=float4(col,1);
 nvLuma[q]=uint(1024*log2(1+dot(col,float3(.2126,.7152,.0722))));
 nvDepth[q]=depth;
 if(nvRR){
  nvDiff[q]=float4(saturate(diffuse),1);
  nvSpec[q]=float4(saturate(spec),1);
  nvNormal[q]=float4(n,saturate(rough));
  nvDist[q]=dist;
 }
}
#endif
[numthreads(8,8,1)]
void main(uint2 p : SV_DispatchThreadID) {
    uint2 extent;image.GetDimensions(extent.x,extent.y);
#ifdef NV_TRACE
    uint2 q=p;
    if(any(q>=uint2(nvW,nvH)))return;
    p=min(extent-1,uint2((q+.5)*float2(extent)/float2(nvW,nvH)));
#endif
    if(any(p>=extent))return;
    float2 samplePos=float2(p)+.5;

#ifdef LIT
    // Neither sky nor a verified native planet pixel uses a primary hit.
    bool surface=any(base[p]) || any(normals[p]) || any(specular[p]);
    float4 originalPlanet=0;
    [branch] if(activeLayers & 4)originalPlanet=planetHDR[p];
    [branch] if(!surface || originalPlanet.a>0){
        float3 rgb=originalPlanet.rgb;
        // The terrain snapshot already includes sky scattering and light shafts.
        if(originalPlanet.a==0 && !(activeLayers & 64)){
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
#ifdef NV_TRACE
        storeNV(q,rgb,0,0,0,float3(0,0,-1),1,0);
#else
        image[p]=float4(rgb,0);
#endif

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
    uint depthPrimitive=0xffffffff;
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
            uint candidate=(hit.CandidateInstanceID()+hit.CandidatePrimitiveIndex());
            uint4 record=links[uint2(candidate%4096,candidate/4096)];
            // Null PS prepass has depth writes but no material. Keep it
            // separate so equal-depth colour draws can still pass GreaterEqual.
            if(record.y==0xffffffff && record.x==0){
                if(hit.CandidateTriangleRayT()<depthOnly){
                    depthOnly=hit.CandidateTriangleRayT();depthPrimitive=candidate;
                }
                continue;
            }
            if(accepts(record,candidate,hit.CandidateTriangleBarycentrics(),hit.CandidateTriangleFrontFace(),hit.CandidateTriangleRayT()*length(ray.Direction),p)){
                if(overlay(record))nearestOverlay=min(nearestOverlay,hit.CandidateTriangleRayT());
                else hit.CommitNonOpaqueTriangleHit();
            }else if(!i && record.x==6 && record.y==0xffffffff)normalPrimitive=candidate;
        }
        visible=hit.CommittedStatus()==COMMITTED_TRIANGLE_HIT;
#ifdef LIT
        // An overlay alone supplies no receiver position. A real depth
        // prepass, however, can locate a surface without a colour link.
        if(visible||depthOnly<=ray.TMax){edgeHit=i!=0;break;}
#else
        if(visible||nearestOverlay<=ray.TMax){edgeHit=i!=0;break;}
#endif
        if(!surface||!(any(base[p])||any(specular[p])||normals[p].x>0))break;
    }
    if(!surface && depthOnly<=ray.TMax){
        visible=false;
        ray.TMax=depthOnly;
    }
    uint id=visible?(hit.CommittedInstanceID()+hit.CommittedPrimitiveIndex()):0;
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
        uint k=(hit.CandidateInstanceID()+hit.CandidatePrimitiveIndex());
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
#ifdef LIT
    if(!visible && depthOnly<=ray.TMax && surface && !normalOnly){
        hitSolid=depthPrimitive;
        ray.TMax=depthOnly;
        visible=true;
    }
    // A material buffer is indexed by the camera pixel. Its final blend
    // remains valid even when no decal triangle survived the ray traversal.
    // Keep the ray hit for position, geometric normal and shadow queries.
    if(visible && surface){
        mat.diffuse=base[p].rgb;
        mat.f0=specular[p].rgb;
        mat.roughness=max(.001,normals[p].x);
        mat.opacity=1;
        bound=true;
    }
#else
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
                uint k=(hit.CandidateInstanceID()+hit.CandidatePrimitiveIndex());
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
#endif
#ifdef ENABLE_DIRECT
#ifdef LIT
    // Native far terrain can write the G-buffer outside the traced mesh.
    // Use the resolved HDR sample only with a complete terrain snapshot.
    [branch] if((activeLayers&68)==68 && (!visible || !bound || ray.TMax>500.0)){
#ifdef NV_TRACE
        storeNV(q,originalPlanet.rgb,0,0,0,float3(0,0,-1),1,0);
#else
        image[p]=float4(originalPlanet.rgb,0);
#endif
        return;
    }
#endif
    float vis=1;
    float3 radiance=surface?emission[p]:sky[p];
    if(visible && bound && surface)
        radiance=illuminate(mat,p,ray,hitSolid,vis);
#ifdef LIT
    // Visible radiance fills the near field as the far ground term fades out.
    [branch] if((activeLayers&96)==96 && visible && bound && surface && ray.TMax<20){
        float4 flux=planetHDR[uint2(2,extent.y)];
        float2 center=planetHDR[uint2(3,extent.y)].xy;
        float3 L=safeUnit(float3(center,focal/extent.y));
        float3 N=shadingNormal(p,L);
        float cosine=saturate(dot(N,L));
        // Projected solid angle per screen area evaluated at the radiance centroid.
        float omega=extent.x*float(extent.y)*L.z*L.z*L.z/(focal*focal);
        float weight=(1-smoothstep(10,20,ray.TMax))*saturate(specular[p].w);
        radiance+=flux.rgb*saturate(mat.diffuse)*(weight*cosine*omega*.318309886);
#ifdef ENV_SPECULAR
        float3 V=-safeUnit(ray.Direction);
        float3 R=reflect(-V,N);
        float nv=dot(N,V);
        [branch] if(nv>0 && weight>0 && R.z>0){
            uint flags=uint(round(255*base[p].w));
            float3 f0=((flags&64)&&!(flags&128))?mat.f0.xxx:mat.f0;
            radiance+=(1-smoothstep(10,20,ray.TMax))*specVisibility(specular[p].w,ridgeAt(p))*envResponse(f0,mat.roughness,nv)*
                      reflectedTerrain(R,saturate(mat.roughness),focal,extent);
        }
#endif
    }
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
        float fade=specVisibility(specular[p].w,ridgeAt(p))*smoothstep(10,20,ray.TMax);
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
    // Two independent HDR intervals. Intervening direct lights already run in DXR.
    [branch] if(activeLayers & 8){
        float3 lamp=headAfter[p]-headBefore[p];
        if(all(isfinite(lamp)))radiance+=max(0,lamp);
    }
    [branch] if((activeLayers & 128) && surface && !normalOnly){
        float3 prior=envBefore[p];
        float3 lamp=envAfter[p]-prior;
        if(all(isfinite(lamp))){
            lamp=max(0,lamp);
            float3 steps=asfloat(asuint(prior) & 0x7f800000u)*float3(1./64,1./64,1./32);
            float y=dot(lamp,float3(.2126,.7152,.0722));
            float3 error=abs(lamp-y)/max(steps,1e-12);
            float confidence=smoothstep(.5,2.,max(error.x,max(error.y,error.z)));
            radiance+=lerp(y.xxx,lamp,confidence);
        }
    }
    [branch] if(activeLayers & 2){
        float3 shafts=cones[p];
        if(all(isfinite(shafts))) radiance+=shafts;
    }
    [branch] if(activeLayers & 1){
        float3 flareDelta=afterFlare[p]-beforeFlare[p];
        radiance+=all(isfinite(flareDelta)) ? max(0,flareDelta) : 0;
    }
#ifdef NV_TRACE
    float3 nvN=float3(0,0,-1);
    float dist=0;
    bool valid=visible&&bound&&surface;
    if(nvRR&&valid){
        nvN=shadingNormal(p,-safeUnit(ray.Direction));
        if(mat.roughness<.65 && any(mat.f0>.01)){
            RayDesc refl={ray.Direction*ray.TMax+nvN*.003,.003,reflect(safeUnit(ray.Direction),nvN),500};
            RayQuery<RAY_FLAG_FORCE_OPAQUE|RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> rq;
            rq.TraceRayInline(world,0,255,refl);
            while(rq.Proceed()){}
            dist=rq.CommittedStatus()==COMMITTED_TRIANGLE_HIT?rq.CommittedRayT():500;
        }
    }
    storeNV(q,radiance,valid?saturate(.025/ray.TMax):0,valid?mat.diffuse:0,valid?mat.f0:0,nvN,valid?mat.roughness:1,dist);
#else
    image[p]=float4(radiance,vis);
#endif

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
