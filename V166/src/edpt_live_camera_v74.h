#pragma once
#include "edpt_geometry.h"
#include "edpt_compositor_v74.h"
#include <d3d11_1.h>
#include <cmath>
#include <smmintrin.h>
#include <cstring>
#include <cstddef>
#include <cstdio>
#include <share.h>
#include <cwchar>
#include <unordered_map>
#include <atomic>
#include <map>
#include <tuple>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <chrono>
namespace edpt_live_camera {
using Microsoft::WRL::ComPtr;
struct Packet { char magic[8]; uint32_t version,size; uint64_t seq,frame; uint32_t flags,pid; double origin[3],pos[3],view[16],projection[16],vp[16],inverse[16]; };
static_assert(sizeof(Packet)==600 && offsetof(Packet,view)==88);
inline std::mutex guard;
inline ComPtr<ID3D11DeviceContext> owner;
struct Slot { ComPtr<ID3D11Buffer> buffer; uint64_t frame=0; bool pending=false; };
inline Slot slots[8];
inline unsigned cursor=0;
inline uint64_t drawOrdinal=0, nextCandidateDraw=0, slotFull=0;
inline double rejectFovMin=0, rejectFovMax=0, rejectAspectMin=0, rejectAspectMax=0, rejectNearMin=0, rejectNearMax=0;
inline void refresh_pending() noexcept;
inline uint64_t frame=0, sampled=0, pendingFrame=0, seq=0;
inline uint64_t publishedFrame=0, attemptFrame=0, accepted=0, rejected=0, invalid=0, busy=0;
inline unsigned attempts=0;
inline bool pending=false, enabled=false, key=false;
inline void refresh_pending() noexcept {pending=false;pendingFrame=0;for(auto& slot:slots)if(slot.pending){pending=true;if(!pendingFrame||slot.frame<pendingFrame)pendingFrame=slot.frame;}}
inline void reset_slots() noexcept {for(auto& slot:slots){slot.pending=false;slot.frame=0;slot.buffer.Reset();}cursor=0;refresh_pending();attemptFrame=0;attempts=0;drawOrdinal=nextCandidateDraw=0;}
inline HANDLE mapping=nullptr, mutex=nullptr;
inline Packet* shared=nullptr;
inline void close_channel(){if(shared)UnmapViewOfFile(shared);if(mapping)CloseHandle(mapping);if(mutex)CloseHandle(mutex);shared=nullptr;mapping=mutex=nullptr;}
inline bool channel(){if(shared)return true;mutex=CreateMutexW(nullptr,FALSE,L"Local\\EDPT.Camera.V1.Mutex");mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Packet),L"Local\\EDPT.Camera.V1");if(mapping&&mutex)shared=static_cast<Packet*>(MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,sizeof(Packet)));if(!shared)close_channel();return shared!=nullptr;}
// Cumulative counters; no extra GPU copies or waits.
struct Diagnostics { uint64_t presents=0, draws=0, otherContext=0, maps=0, still=0, mapError=0, completed=0, limit=0, shaderMiss=0, shaderHit=0, cbMissing=0, cbRange=0, stagingError=0, copies=0, badPosition=0, badRotation=0, badProjection=0, badCenter=0, stale=0, channelError=0; };
inline Diagnostics diag;
inline uint64_t lastLog=0, startTick=0, lastPublishTick=0, lastPresentFrame=0;
inline FILE* logFile=nullptr;
inline uint64_t cpuMaps=0,cpuUnmaps=0,cpuUpdates=0,cpuWindows=0,cpuSignatures=0,cpuMapPublished=0,cpuUpdatePublished=0;
// QPC throttle: at most one nonblocking Map per 100 microseconds.
inline LONGLONG pollInterval=0, nextPoll=0;
inline LONGLONG poll_clock() noexcept { LARGE_INTEGER t{}; QueryPerformanceCounter(&t); return t.QuadPart; }
inline void reset_poll() noexcept { LARGE_INTEGER f{}; QueryPerformanceFrequency(&f); pollInterval=(f.QuadPart+9999)/10000; nextPoll=0; }

// Bounded per-second census. Pointer identity is diagnostic, not persistent identity.
using CensusKey=std::tuple<uintptr_t,UINT,UINT,int,int,int,int>;
struct CensusRow { uint64_t count=0,first=0,last=0; double pos[3]{},dir[3]{}; };
inline std::map<CensusKey,CensusRow> census;
inline FILE* censusFile=nullptr;
inline uint64_t censusDropped=0, censusSession=0;
inline void census_flush() noexcept {
    if(censusFile){for(const auto& item:census){const auto& k=item.first;const auto& r=item.second;
        std::fprintf(censusFile,"%llu,%llu,%llu,%llu,%llu,%u,%u,%d,%d,%d,%d,%llu,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",
        (unsigned long long)censusSession,(unsigned long long)(GetTickCount64()-startTick),(unsigned long long)r.first,(unsigned long long)r.last,(unsigned long long)std::get<0>(k),std::get<1>(k),std::get<2>(k),std::get<3>(k),std::get<4>(k),std::get<5>(k),std::get<6>(k),(unsigned long long)r.count,r.pos[0],r.pos[1],r.pos[2],r.dir[0],r.dir[1],r.dir[2]);}
        std::fflush(censusFile);}
    census.clear();
}
inline void census_open() noexcept {
    census.clear();censusDropped=0;censusSession=GetTickCount64();
    wchar_t path[MAX_PATH]{};DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);if(!n||n>=MAX_PATH)return;
    auto* slash=wcsrchr(path,L'\\');if(!slash)return;
    const wchar_t name[]=L"edpt_live_camera_v51_census.csv";
    if(size_t(slash-path)+1+sizeof(name)/sizeof(wchar_t)>MAX_PATH)return;
    std::memcpy(slash+1,name,sizeof(name));if(((censusFile=_wfsopen(path,L"a+",_SH_DENYNO))==nullptr))return;
    std::fseek(censusFile,0,SEEK_END);if(std::ftell(censusFile)==0)std::fputs("session,elapsed_ms,first_frame,last_frame,resource,bytes,offset,fov_x10,aspect_x100,near_x1000,profile_match,count,px,py,pz,fx,fy,fz\n",censusFile);
}
// Shared profile predicate for census and publication; FOV is measured, not clamped.
inline bool main_profile(double sx,double sy,double n) noexcept {
    if(!std::isfinite(sx)||!std::isfinite(sy)||!std::isfinite(n)||sx<=0||sy<=0)return false;
    const double fov=2*std::atan(1/sy)*180/3.141592653589793;
    return std::abs(sy/sx-16./9.)<=0.02 && fov>=50.0 && fov<=80.0 && std::abs(n-0.025)<=0.001;
}
inline void census_record(ID3D11Resource* res,UINT bytes,UINT off,const float* b) {
    if(!censusFile)return;
    double sx=2./b[236*4],sy=-2./b[237*4+1],n=1./b[239*4+2];
    if(!std::isfinite(sx)||!std::isfinite(sy)||!std::isfinite(n)||sx<=0||sy<=0||n<=0||n>1)return;
    double aspect=sy/sx,fov=2*std::atan(1/sy)*180/3.141592653589793;
    if(!std::isfinite(aspect)||aspect>100)return;
    for(int i=0;i<3;++i)for(int j=0;j<3;++j){double dot=0;for(int k=0;k<3;++k)dot+=double(b[(232+k)*4+i])*b[(232+k)*4+j];if(!std::isfinite(dot)||std::abs(dot-(i==j?1.:0.))>0.002)return;}
    int match=main_profile(sx,sy,n);
    CensusKey key{reinterpret_cast<uintptr_t>(res),bytes,off,int(std::lround(fov*10)),int(std::lround(aspect*100)),int(std::lround(n*1000)),match};
    auto it=census.find(key);if(it==census.end()){if(census.size()>=4096){++censusDropped;return;}it=census.emplace(key,CensusRow{}).first;}
    auto& r=it->second;if(!r.count)r.first=frame;++r.count;r.last=frame;for(int i=0;i<3;++i){r.pos[i]=b[240*4+i];r.dir[i]=b[(232+i)*4+2];}
}
// Diagnostic sidecar: exact source blocks of each successfully published packet.
inline FILE* originFile=nullptr;
inline void origin_open() noexcept {
    wchar_t path[MAX_PATH]{};DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!n||n>=MAX_PATH)return;auto* slash=wcsrchr(path,L'\\');if(!slash)return;
    const wchar_t name[]=L"edpt_live_camera_v51_origin.csv";
    if(size_t(slash-path)+1+sizeof(name)/sizeof(wchar_t)>MAX_PATH)return;
    std::memcpy(slash+1,name,sizeof(name));if(((originFile=_wfsopen(path,L"a+",_SH_DENYNO))==nullptr)){OutputDebugStringA("EDPT V5.1 origin log open failed\n");return;}
    std::fseek(originFile,0,SEEK_END);
    if(std::ftell(originFile)==0)std::fputs("session,elapsed_ms,seq,frame,resource,bytes,offset,cb35_x,cb35_y,cb35_z,cb35_w,cb36_x,cb36_y,cb36_z,cb36_w,cb37_x,cb37_y,cb37_z,cb37_w,cb38_x,cb38_y,cb38_z,cb38_w,cb64_x,cb64_y,cb64_z,cb64_w,cb65_x,cb65_y,cb65_z,cb65_w,cb66_x,cb66_y,cb66_z,cb66_w,cb232_x,cb232_y,cb232_z,cb232_w,cb233_x,cb233_y,cb233_z,cb233_w,cb234_x,cb234_y,cb234_z,cb234_w,cb235_x,cb235_y,cb235_z,cb235_w,cb236_x,cb236_y,cb236_z,cb236_w,cb237_x,cb237_y,cb237_z,cb237_w,cb238_x,cb238_y,cb238_z,cb238_w,cb239_x,cb239_y,cb239_z,cb239_w,cb240_x,cb240_y,cb240_z,cb240_w,cb241_x,cb241_y,cb241_z,cb241_w,cb269_x,cb269_y,cb269_z,cb269_w,cb270_x,cb270_y,cb270_z,cb270_w,cb271_x,cb271_y,cb271_z,cb271_w,cb272_x,cb272_y,cb272_z,cb272_w,cb273_x,cb273_y,cb273_z,cb273_w,cb274_x,cb274_y,cb274_z,cb274_w,cb275_x,cb275_y,cb275_z,cb275_w,cb276_x,cb276_y,cb276_z,cb276_w,cb277_x,cb277_y,cb277_z,cb277_w,cb278_x,cb278_y,cb278_z,cb278_w,cb279_x,cb279_y,cb279_z,cb279_w,cb331_x,cb331_y,cb331_z,cb331_w\n",originFile);
}
// Experimental session-local translation tracker; never modifies Packet.
inline FILE* trackerFile=nullptr;
inline bool trackerReady=false, velocityReady=false, trackerValid=true;
inline uint64_t trackerFrame=0;
inline double previousPos[3]{}, previousLead[3]{}, velocity[3]{}, accumulated[3]{};
inline unsigned trackerEvents=0;
inline double length3(const double* v) noexcept {return std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);}
inline void tracker_open() noexcept {
    trackerReady=velocityReady=false;trackerValid=true;trackerFrame=0;trackerEvents=0;
    for(int i=0;i<3;++i)previousPos[i]=previousLead[i]=velocity[i]=accumulated[i]=0;
    wchar_t path[32768]{};DWORD len=GetModuleFileNameW(nullptr,path,32768);
    if(!len||len>=32768)return;auto slash=std::wcsrchr(path,L'\\');if(!slash)return;
    const wchar_t name[]=L"edpt_live_camera_v51_tracker.csv";
    if(size_t(slash-path)+1+sizeof(name)/sizeof(wchar_t)>32768)return;
    std::memcpy(slash+1,name,sizeof(name));if(((trackerFile=_wfsopen(path,L"a+",_SH_DENYNO))==nullptr))return;
    std::fseek(trackerFile,0,SEEK_END);
    if(std::ftell(trackerFile)==0)std::fputs("session,seq,frame,gap,event,valid,events,raw_x,raw_y,raw_z,lead_x,lead_y,lead_z,raw_step,lead_error,pred_x,pred_y,pred_z,offset_x,offset_y,offset_z,continuous_x,continuous_y,continuous_z,corrected_step\n",trackerFile);
}
inline void tracker_record(const float* b,uint64_t f) noexcept {
    double pos[3]{},lead[3]{},delta[3]{},error[3]{},pred[3]{},corrected[3]{};
    for(int i=0;i<3;++i){pos[i]=b[960+i];lead[i]=b[1096+i];}
    const uint64_t gap=trackerReady?f-trackerFrame:0;
    int event=0;
    for(int i=0;i<3;++i){if(!std::isfinite(pos[i])||!std::isfinite(lead[i]))trackerValid=false;if(trackerReady){delta[i]=pos[i]-previousPos[i];error[i]=pos[i]-previousLead[i];pred[i]=velocity[i];corrected[i]=delta[i];}}
    const double step=length3(delta),leadError=length3(error);
    if(trackerReady){
        if(step>1000){
            // Require adjacent frames, a previously measured velocity and the observed one-frame lead.
            if(trackerValid&&gap==1&&velocityReady&&step>=4900&&step<=5100&&leadError<0.1&&length3(pred)<30){
                event=1;++trackerEvents;for(int i=0;i<3;++i){accumulated[i]+=pred[i]-delta[i];corrected[i]=pred[i];}
            }else{event=2;trackerValid=false;velocityReady=false;}
        }else if(gap==1&&step<30){for(int i=0;i<3;++i)velocity[i]=delta[i];velocityReady=true;}
        else{velocityReady=false;if(gap!=1||step>=30){event=3;trackerValid=false;}}
    }
    if(trackerFile){
        std::fprintf(trackerFile,"%llu,%llu,%llu,%llu,%d,%d,%u",(unsigned long long)censusSession,(unsigned long long)seq,(unsigned long long)f,(unsigned long long)gap,event,int(trackerValid),trackerEvents);
        for(double v:pos)std::fprintf(trackerFile,",%.17g",v);for(double v:lead)std::fprintf(trackerFile,",%.17g",v);
        std::fprintf(trackerFile,",%.17g,%.17g",step,leadError);
        for(double v:pred)std::fprintf(trackerFile,",%.17g",v);for(double v:accumulated)std::fprintf(trackerFile,",%.17g",v);
        for(int i=0;i<3;++i)std::fprintf(trackerFile,",%.17g",pos[i]+accumulated[i]);
        std::fprintf(trackerFile,",%.17g\n",length3(corrected));
    }
    for(int i=0;i<3;++i){previousPos[i]=pos[i];previousLead[i]=lead[i];}trackerFrame=f;trackerReady=true;
}
inline void origin_record(const float* b,uint64_t f,ID3D11Resource* res,UINT bytes,UINT off) noexcept {
    if(!originFile)return;
    constexpr int rows[]={35,36,37,38,64,65,66,232,233,234,235,236,237,238,239,240,241,269,270,271,272,273,274,275,276,277,278,279,331};
    std::fprintf(originFile,"%llu,%llu,%llu,%llu,%llu,%u,%u",(unsigned long long)censusSession,(unsigned long long)(GetTickCount64()-startTick),(unsigned long long)seq,(unsigned long long)f,(unsigned long long)reinterpret_cast<uintptr_t>(res),bytes,off);
    for(int r:rows)for(int c=0;c<4;++c)std::fprintf(originFile,",%.9g",double(b[r*4+c]));
    std::fputc('\n',originFile);
}

inline void log_stats(const char* event) noexcept {
    if(originFile)std::fflush(originFile);if(trackerFile)std::fflush(trackerFile);
    census_flush();
    if(!logFile)return;
    const auto now=GetTickCount64();
    std::fprintf(logFile,"%s,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",event,
    (unsigned long long)(now-startTick),(unsigned long long)frame,(unsigned long long)publishedFrame,(unsigned long long)(lastPublishTick?now-lastPublishTick:now-startTick),(unsigned long long)pending,(unsigned long long)pendingFrame,(unsigned long long)attempts,
(unsigned long long)diag.presents,(unsigned long long)diag.draws,(unsigned long long)diag.otherContext,(unsigned long long)diag.maps,(unsigned long long)diag.still,(unsigned long long)diag.mapError,(unsigned long long)diag.completed,(unsigned long long)diag.limit,(unsigned long long)diag.shaderMiss,(unsigned long long)diag.shaderHit,(unsigned long long)diag.cbMissing,(unsigned long long)diag.cbRange,(unsigned long long)diag.stagingError,(unsigned long long)diag.copies,(unsigned long long)diag.badPosition,(unsigned long long)diag.badRotation,(unsigned long long)diag.badProjection,(unsigned long long)diag.badCenter,(unsigned long long)diag.stale,(unsigned long long)diag.channelError,(unsigned long long)accepted,(unsigned long long)rejected,(unsigned long long)invalid,(unsigned long long)busy,(unsigned long long)slotFull,rejectFovMin,rejectFovMax,rejectAspectMin,rejectAspectMax,rejectNearMin,rejectNearMax,(unsigned long long)cpuMaps,(unsigned long long)cpuUnmaps,(unsigned long long)cpuUpdates,(unsigned long long)cpuWindows,(unsigned long long)cpuSignatures,(unsigned long long)cpuMapPublished,(unsigned long long)cpuUpdatePublished,(unsigned long long)censusDropped);
    std::fflush(logFile);lastLog=now;
}
inline void start_log() noexcept {
    reset_poll();diag={};slotFull=0;rejectFovMin=rejectFovMax=rejectAspectMin=rejectAspectMax=rejectNearMin=rejectNearMax=0;accepted=rejected=invalid=busy=0;startTick=GetTickCount64();lastPublishTick=0;lastLog=startTick;
    wchar_t path[MAX_PATH]{};DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!n||n>=MAX_PATH)return;wchar_t* slash=wcsrchr(path,L'\\');if(!slash)return;
    const wchar_t name[]=L"edpt_live_camera_v51_diagnostics.csv";
    if(size_t(slash-path)+1+sizeof(name)/sizeof(wchar_t)>MAX_PATH)return;
    std::memcpy(slash+1,name,sizeof(name));
    if(((logFile=_wfsopen(path,L"a+",_SH_DENYNO))==nullptr)){OutputDebugStringA("EDPT V5.1 diagnostic log open failed\n");return;}
    std::fseek(logFile,0,SEEK_END);
    if(std::ftell(logFile)==0) std::fputs("event,elapsed_ms,frame,published_frame,age_ms,pending,pending_frame,attempts,presents,draws,other_context,maps,still_drawing,map_error,completed,limit,shader_miss,shader_hit,cb_missing,cb_range,staging_error,copies,bad_position,bad_rotation,bad_projection,bad_center,stale,channel_error,accepted,profile_rejected,invalid,mutex_busy,slot_full,reject_fov_min,reject_fov_max,reject_aspect_min,reject_aspect_max,reject_near_min,reject_near_max,cpu_maps,cpu_unmaps,cpu_updates,cpu_windows,cpu_signatures,cpu_map_published,cpu_update_published,census_dropped\n",logFile);
    census_open();origin_open();tracker_open();log_stats("start");
}

// Ship census: CPU-uploaded structured records, not yet identified draw instances.
inline uint64_t uploadOrder631=0;
struct ShipRecord { uint64_t order631; uintptr_t resource; UINT index; uint32_t skin; float scale; uint16_t q[4]; float pos[3]; };
inline std::vector<ShipRecord> shipRecords;
inline std::unordered_map<uintptr_t,std::vector<size_t>> shipIndex76;
inline uint64_t lookup76=0, hit76=0;
inline double drawUs76=0, scanUs76=0, modelUs76=0;
struct Perf76 { double& total; std::chrono::steady_clock::time_point start=std::chrono::steady_clock::now(); ~Perf76(){total+=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();} };
// V78 inclusive hook timing, including lock acquisition and rejected uploads.
inline std::atomic<uint64_t> hookNs78[4]{},hookCalls78[4]{};
struct Hook78 { unsigned slot; std::chrono::steady_clock::time_point start=std::chrono::steady_clock::now(); ~Hook78(){hookNs78[slot].fetch_add(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count()),std::memory_order_relaxed);hookCalls78[slot].fetch_add(1,std::memory_order_relaxed);} };
inline double vbUs78=0; inline uint64_t vbBytes78=0;
inline FILE* shipFile=nullptr;
inline uint64_t shipUploads=0,shipScanned=0,shipDropped=0,shipValid=0,shipCameraFrame=0;
inline double shipCamera[3]{},shipLead[3]{},shipRotation[9]{};
inline std::atomic<bool> cpuActive{false};
struct IdentityVB { ComPtr<ID3D11Resource> hold; std::vector<unsigned char> bytes; };
inline std::unordered_map<ID3D11Resource*,IdentityVB> identityVB;
inline FILE* identityFile=nullptr;
inline size_t identityBytes=0;
inline unsigned identityDraws=0,identityRows=0,identityMiss=0,identityDropped=0;
inline unsigned diag627Calls=0,diag627NoVS=0,diag627NoHash=0,diag627Target=0,diag627Other=0;
inline std::map<uint64_t,uint64_t> diag627Hashes;
using RigidKey=std::tuple<float,uint16_t,uint16_t,uint16_t,uint16_t,float,float,float>;
using MeshKey=std::tuple<uintptr_t,uintptr_t,UINT,UINT,UINT,UINT,INT>;
inline std::map<RigidKey,std::vector<MeshKey>> rigidGroups;
inline std::vector<MeshKey> rigidPrevious;
// V79: learn instance-stream resources from previously validated cockpit meshes.
inline std::unordered_map<ID3D11Resource*,ComPtr<ID3D11Resource>> vbKnown79,vbSeen79;
inline bool vbFull79=true;
inline uint64_t drawSkipped710=0;
inline uint64_t vbSkipped79=0,vbSkippedBytes79=0;
inline void vbReset79(){vbKnown79.clear();vbSeen79.clear();vbFull79=true;vbSkipped79=vbSkippedBytes79=0;drawSkipped710=0;}

struct SyncCB { uint64_t order631; uint64_t frame; float b[1340]; ComPtr<ID3D11Resource> owner; };
inline std::map<std::pair<uintptr_t,UINT>,SyncCB> syncCB;
inline std::map<RigidKey,SyncCB> syncGroup;
inline std::map<RigidKey,unsigned> syncVotes;
inline std::map<RigidKey,uint64_t> modelOrder631;
inline std::vector<SyncCB> candidates631;
inline bool publish(const float*,uint64_t,ID3D11Resource*,UINT,UINT,bool);
inline unsigned sync629[9]{};
inline const SyncCB* sync_bound(ID3D11DeviceContext* ctx){
    ComPtr<ID3D11DeviceContext1> c1;ctx->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf()));
    ComPtr<ID3D11Buffer> cb;UINT first=0,count=0;
    if(c1)c1->VSGetConstantBuffers1(1,1,cb.GetAddressOf(),&first,&count);else ctx->VSGetConstantBuffers(1,1,cb.GetAddressOf());
    if(!cb){++sync629[0];return nullptr;} if(c1 && count<335){++sync629[1];return nullptr;}
    ComPtr<ID3D11Resource> res;if(FAILED(cb.As(&res))){++sync629[2];return nullptr;}
    auto it=syncCB.find({reinterpret_cast<uintptr_t>(res.Get()),first*16});
    if(it==syncCB.end()){
        auto other=syncCB.lower_bound({reinterpret_cast<uintptr_t>(res.Get()),0});
        ++sync629[(other!=syncCB.end()&&other->first.first==reinterpret_cast<uintptr_t>(res.Get()))?4:3];
        return nullptr;
    }
    if(it->second.frame>frame||frame-it->second.frame>120){++sync629[5];return nullptr;}
    ++sync629[6];return &it->second;
}
// Session-local discovery only. Addresses are not persistent content identities.
inline std::map<MeshKey,uint32_t> discovery;
inline uint64_t discoveryHits=0,discoveryNew=0,discoveryDropped=0;
// One in-flight geometry; only previously selected rigid meshes are eligible.
inline thread_local bool extractionInternal=false;
struct ExtractionScope { ExtractionScope(){extractionInternal=true;} ~ExtractionScope(){extractionInternal=false;} };
struct Extraction { ComPtr<ID3D11DeviceContext> ctx; ComPtr<ID3D11Buffer> vb,ib; UINT nv=0,ni=0,id=0; uint64_t tick=0; };
inline Extraction extraction;
inline std::map<MeshKey, std::pair<ComPtr<ID3D11Buffer>,ComPtr<ID3D11Buffer>>> extracted;
inline uint64_t extractionFrame=0;
inline void extraction_reset(){extraction={};extracted.clear();extractionFrame=0;}
inline bool extraction_copy(ID3D11DeviceContext* ctx,ID3D11Buffer* src,UINT offset,UINT size,ComPtr<ID3D11Buffer>& dst){
    D3D11_BUFFER_DESC d{};d.ByteWidth=size;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Device> dev;ctx->GetDevice(dev.GetAddressOf());if(!dev||FAILED(dev->CreateBuffer(&d,nullptr,dst.GetAddressOf())))return false;
    D3D11_BOX box{offset,0,0,offset+size,1,1};ctx->CopySubresourceRegion(dst.Get(),0,0,0,0,src,0,&box);return true;
}
inline void extraction_queue(ID3D11DeviceContext* ctx,const MeshKey& m,ID3D11Buffer* vb,ID3D11Buffer* ib){
    auto found=discovery.find(m);if(found==discovery.end()||extracted.count(m)||extraction.ctx||extractionFrame==frame||extracted.size()>=256)return;
    if(std::find(rigidPrevious.begin(),rigidPrevious.end(),m)==rigidPrevious.end())return;
    extractionFrame=frame; D3D11_BUFFER_DESC v{},i{};vb->GetDesc(&v);ib->GetDesc(&i);
    int64_t vo=int64_t(std::get<2>(m))+40ll*std::get<6>(m);uint64_t io=uint64_t(std::get<3>(m))+2ull*std::get<5>(m), ni=2ull*std::get<4>(m);
    if(vo<0||uint64_t(vo)>=v.ByteWidth||io+ni>i.ByteWidth||!ni||ni>8u*1024*1024||std::get<4>(m)%3)return;
    UINT nv=UINT(std::min<uint64_t>(v.ByteWidth-uint64_t(vo),2621440));nv-=nv%40;if(!nv)return;
    ExtractionScope scope;Extraction e;e.ctx=ctx;e.nv=nv;e.ni=UINT(ni);e.id=found->second;e.tick=startTick;
    if(!extraction_copy(ctx,vb,UINT(vo),nv,e.vb)||!extraction_copy(ctx,ib,UINT(io),e.ni,e.ib))return;
    extracted.emplace(m,std::make_pair(ComPtr<ID3D11Buffer>(vb),ComPtr<ID3D11Buffer>(ib)));extraction=std::move(e);
}
inline void extraction_poll(){
    if(!extraction.ctx)return;ExtractionScope scope;auto& e=extraction;
    D3D11_MAPPED_SUBRESOURCE v{},i{};auto hr=e.ctx->Map(e.vb.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&v);
    if(hr==DXGI_ERROR_WAS_STILL_DRAWING)return;if(FAILED(hr)){extraction={};return;}
    hr=e.ctx->Map(e.ib.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&i);
    if(FAILED(hr)){e.ctx->Unmap(e.vb.Get(),0);if(hr!=DXGI_ERROR_WAS_STILL_DRAWING)extraction={};return;}
    bool ok=false;try{wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);if(n&&n<32768){
        auto dir=std::filesystem::path(exe).parent_path()/L"edpt-live-meshes";std::filesystem::create_directories(dir);
        auto path=dir/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(e.tick)+L"_"+std::to_wstring(e.id)+L".raw");auto tmp=path;tmp+=L".partial";
        std::ofstream out(tmp,std::ios::binary);out.write(reinterpret_cast<const char*>(&e.nv),4);out.write(reinterpret_cast<const char*>(&e.ni),4);out.write(static_cast<const char*>(v.pData),e.nv);out.write(static_cast<const char*>(i.pData),e.ni);out.close();if(out){std::filesystem::rename(tmp,path);ok=true;}
    }}catch(...){}e.ctx->Unmap(e.ib.Get(),0);e.ctx->Unmap(e.vb.Get(),0);
    if(identityFile)std::fprintf(identityFile,"%llu,%llu,extraction,%u,%u,%u,%u\n",(unsigned long long)startTick,(unsigned long long)frame,e.id,e.nv,e.ni,unsigned(ok));extraction={};
}

// V5.1: bounded readback of static 2D material textures, top visible mip only.
struct TextureJob { ComPtr<ID3D11DeviceContext> context; ComPtr<ID3D11Texture2D> source, staging; UINT mip=0,w=0,h=0,format=0,row=0,rows=0,slice=0,sourceSub=0; bool array=false; uint64_t address=0; };
inline std::vector<TextureJob> textureJobs;
inline size_t textureNext=0;
inline uint64_t textureBytes=0;
inline void texture_reset(){textureJobs.clear();textureNext=0;textureBytes=0;}
inline void texture_observe(ID3D11DeviceContext* ctx,ID3D11Texture2D* tex,const D3D11_TEXTURE2D_DESC& td,const D3D11_SHADER_RESOURCE_VIEW_DESC& vd){
    if(vd.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2D||td.ArraySize!=1||td.SampleDesc.Count!=1||td.BindFlags!=D3D11_BIND_SHADER_RESOURCE||td.Usage==D3D11_USAGE_DYNAMIC)return;
    UINT mip=vd.Texture2D.MostDetailedMip;if(mip>=td.MipLevels||mip>=32)return;
    UINT w=std::max(1u,td.Width>>mip),h=std::max(1u,td.Height>>mip),f=UINT(vd.Format),row=0,rows=h;
    if(f==71||f==72||f==80||f==81){row=((w+3)/4)*8;rows=(h+3)/4;}
    else if(f==74||f==75||f==77||f==78||f==83||f==84||f==95||f==96||f==98||f==99){row=((w+3)/4)*16;rows=(h+3)/4;}
    else if(f==28||f==29||f==87||f==91)row=w*4;else return;
    uint64_t bytes=uint64_t(row)*rows;if(!bytes||bytes>16ull*1024*1024||textureJobs.size()>=256||textureBytes+bytes>256ull*1024*1024)return;
    for(auto& j:textureJobs)if(j.source.Get()==tex&&j.mip==mip&&j.format==f)return;
    TextureJob j;j.context=ctx;j.source=tex;j.mip=mip;j.sourceSub=mip;j.w=w;j.h=h;j.format=f;j.row=row;j.rows=rows;j.address=reinterpret_cast<uintptr_t>(tex);textureJobs.push_back(std::move(j));textureBytes+=bytes;
}
inline void array_observe(ID3D11DeviceContext* ctx,ID3D11Texture2D* tex,const D3D11_TEXTURE2D_DESC& td,const D3D11_SHADER_RESOURCE_VIEW_DESC& vd){
    if(vd.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2DARRAY||td.SampleDesc.Count!=1||td.BindFlags!=D3D11_BIND_SHADER_RESOURCE||td.Usage==D3D11_USAGE_DYNAMIC||UINT(vd.Format)!=72)return;
    UINT mip=vd.Texture2DArray.MostDetailedMip,first=vd.Texture2DArray.FirstArraySlice,count=vd.Texture2DArray.ArraySize;
    if(mip>=td.MipLevels||mip>=32||count!=3||first>=td.ArraySize||count>td.ArraySize-first)return;
    UINT w=std::max(1u,td.Width>>mip),h=std::max(1u,td.Height>>mip),row=((w+3)/4)*8,rows=(h+3)/4;
    uint64_t bytes=uint64_t(row)*rows;if(!bytes||bytes>16ull*1024*1024)return;
    for(UINT slice=first;slice<first+count;++slice){
        bool seen=false;for(auto& j:textureJobs)if(j.array&&j.source.Get()==tex&&j.mip==mip&&j.slice==slice&&j.format==72){seen=true;break;}if(seen)continue;
        if(textureJobs.size()>=256||textureBytes+bytes>256ull*1024*1024)return;
        TextureJob j;j.context=ctx;j.source=tex;j.mip=mip;j.slice=slice;j.array=true;j.sourceSub=D3D11CalcSubresource(mip,slice,td.MipLevels);j.w=w;j.h=h;j.format=72;j.row=row;j.rows=rows;j.address=reinterpret_cast<uintptr_t>(tex);textureJobs.push_back(std::move(j));textureBytes+=bytes;
    }
}
inline void texture_poll(){
    if(textureNext>=textureJobs.size())return;ExtractionScope scope;auto& j=textureJobs[textureNext];auto* ctx=j.context.Get();
    if(!j.staging){D3D11_TEXTURE2D_DESC d{};j.source->GetDesc(&d);d.Width=j.w;d.Height=j.h;d.MipLevels=1;d.ArraySize=1;d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
        ComPtr<ID3D11Device> dev;ctx->GetDevice(dev.GetAddressOf());if(!dev||FAILED(dev->CreateTexture2D(&d,nullptr,j.staging.GetAddressOf()))){++textureNext;return;}
        ctx->CopySubresourceRegion(j.staging.Get(),0,0,0,0,j.source.Get(),j.sourceSub,nullptr);return;}
    D3D11_MAPPED_SUBRESOURCE m{};auto hr=ctx->Map(j.staging.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&m);if(hr==DXGI_ERROR_WAS_STILL_DRAWING)return;
    bool ok=false;if(SUCCEEDED(hr)){try{if(m.RowPitch>=j.row){wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);if(n&&n<32768){auto dir=std::filesystem::path(exe).parent_path()/L"edpt-live-textures";std::filesystem::create_directories(dir);auto path=dir/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(startTick)+L"_"+std::to_wstring(j.address)+L"_"+std::to_wstring(j.mip)+L"_"+std::to_wstring(j.format)+(j.array?L"_slice"+std::to_wstring(j.slice):std::wstring{})+L".raw");auto tmp=path;tmp+=L".partial";std::ofstream out(tmp,std::ios::binary);UINT hdr[]={j.w,j.h,j.format,j.row,j.rows};out.write(reinterpret_cast<const char*>(hdr),sizeof(hdr));for(UINT y=0;y<j.rows;++y)out.write(static_cast<const char*>(m.pData)+size_t(y)*m.RowPitch,j.row);out.close();if(out){std::filesystem::rename(tmp,path);ok=true;}}}}catch(...){}ctx->Unmap(j.staging.Get(),0);}
    if(identityFile)std::fprintf(identityFile,"%llu,%llu,texture_extract,%llu,%u,%u,%u\n",(unsigned long long)startTick,(unsigned long long)frame,(unsigned long long)j.address,j.mip,j.format,unsigned(ok));j.staging.Reset();++textureNext;
}

// Bounded material discovery: one sample per known mesh and PS per 120-frame epoch.
inline std::map<std::pair<uint32_t,uint64_t>,uint64_t> materialSeen;
inline uint64_t matProbe=0,matKnown=0,matNoPS=0,matRepeat=0,matLimit=0,matSamples=0,matTextures=0;
inline void material_stats(){if(identityFile)std::fprintf(identityFile,"%llu,%llu,material_stats,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",(unsigned long long)startTick,(unsigned long long)frame,(unsigned long long)matProbe,(unsigned long long)matKnown,(unsigned long long)matNoPS,(unsigned long long)matRepeat,(unsigned long long)matLimit,(unsigned long long)matSamples,(unsigned long long)matTextures);}


inline constexpr GUID surfaceLayoutGuid={0x1e7a5221,0x94b2,0x4c18,{0x8a,0x22,0x91,0x55,0x37,0x42,0x11,0x09}};
inline void surface_dump(ID3D11DeviceContext* ctx,ID3D11PixelShader* ps,uint32_t rid) noexcept {try{
    wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);if(!n||n>=32768)return;
    auto dir=std::filesystem::path(exe).parent_path()/L"edpt-surface-v527"/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(startTick));std::filesystem::create_directories(dir);
    auto save=[&](ID3D11DeviceChild* obj,const GUID& guid,const wchar_t* stage)->std::wstring{
        if(!obj)return L"missing";uint64_t hash=0;UINT size=sizeof(hash);if(FAILED(obj->GetPrivateData(kEdpeShaderHashGuid,&size,&hash)))hash=0;
        auto name=std::wstring(stage)+L"_"+std::to_wstring(hash)+L"_"+std::to_wstring(reinterpret_cast<uintptr_t>(obj))+L".dxbc";
        auto path=dir/name;if(std::filesystem::exists(path))return name;
        std::vector<char> bytes(65536);size=static_cast<UINT>(bytes.size());if(FAILED(obj->GetPrivateData(guid,&size,bytes.data()))||!size||size>bytes.size())return L"missing";
        std::ofstream f(path,std::ios::binary);f.write(bytes.data(),size);f.close();return f?name:L"missing";
    };
    ComPtr<ID3D11VertexShader> vs;ctx->VSGetShader(vs.GetAddressOf(),nullptr,nullptr);
    auto vn=save(vs.Get(),kEdpeVertexBytecodeGuid,L"vs"),pn=save(ps,kEdpePixelBytecodeGuid,L"ps");
    ComPtr<ID3D11InputLayout> layout;ctx->IAGetInputLayout(layout.GetAddressOf());std::vector<char> desc(16384);UINT sz=static_cast<UINT>(desc.size());
    bool ok=layout&&SUCCEEDED(layout->GetPrivateData(surfaceLayoutGuid,&sz,desc.data()))&&sz<=desc.size();
    auto stem=std::to_wstring(frame)+L"_"+std::to_wstring(rid)+L"_"+std::to_wstring(matSamples);
    std::ofstream f(dir/(stem+L".txt"));f<<"frame="<<frame<<"\nruntime_id="<<rid<<"\nvs="<<std::filesystem::path(vn).string()<<"\nps="<<std::filesystem::path(pn).string()<<"\nlayout_available="<<ok<<"\n";
    ID3D11Buffer* buffers[16]{};UINT strides[16]{},offsets[16]{};ctx->IAGetVertexBuffers(0,16,buffers,strides,offsets);
    for(UINT i=0;i<16;++i){if(buffers[i]){f<<"vb="<<i<<","<<strides[i]<<","<<offsets[i]<<"\n";buffers[i]->Release();}}
    if(ok)f.write(desc.data(),sz);
}catch(...) {}}


inline void material_state_dump(ID3D11DeviceContext* ctx,uint32_t rid) noexcept {try{
    wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);if(!n||n>=32768)return;
    auto dir=std::filesystem::path(exe).parent_path()/L"edpt-surface-v527"/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(startTick));std::filesystem::create_directories(dir);
    auto stem=std::to_wstring(frame)+L"_"+std::to_wstring(rid)+L"_"+std::to_wstring(matSamples);
    std::ofstream f(dir/(stem+L".state.csv"));if(!f)return;
    f<<"sample,"<<startTick<<","<<frame<<","<<rid<<","<<matSamples<<"\n";
    ID3D11ShaderResourceView* raw[32]{};ctx->PSGetShaderResources(0,32,raw);
    ComPtr<ID3D11ShaderResourceView> views[32];for(UINT i=0;i<32;++i)views[i].Attach(raw[i]);
    for(UINT i=0;i<32;++i)if(views[i]){D3D11_SHADER_RESOURCE_VIEW_DESC d{};views[i]->GetDesc(&d);ComPtr<ID3D11Resource> r;views[i]->GetResource(r.GetAddressOf());
        UINT first=0,count=0,mip=0,mips=0;if(d.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2DARRAY){first=d.Texture2DArray.FirstArraySlice;count=d.Texture2DArray.ArraySize;mip=d.Texture2DArray.MostDetailedMip;mips=d.Texture2DArray.MipLevels;}else if(d.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2D){count=1;mip=d.Texture2D.MostDetailedMip;mips=d.Texture2D.MipLevels;}
        f<<"srv,"<<i<<","<<reinterpret_cast<uintptr_t>(r.Get())<<","<<unsigned(d.Format)<<","<<unsigned(d.ViewDimension)<<","<<first<<","<<count<<","<<mip<<","<<mips<<"\n";
    }
    ID3D11SamplerState* sam[16]{};ctx->PSGetSamplers(0,16,sam);ComPtr<ID3D11SamplerState> ss[16];for(UINT i=0;i<16;++i)ss[i].Attach(sam[i]);
    for(UINT i=0;i<16;++i)if(ss[i]){D3D11_SAMPLER_DESC d{};ss[i]->GetDesc(&d);f<<"sampler,"<<i<<","<<unsigned(d.Filter)<<","<<unsigned(d.AddressU)<<","<<unsigned(d.AddressV)<<","<<unsigned(d.AddressW)<<","<<d.MipLODBias<<","<<d.MaxAnisotropy<<","<<unsigned(d.ComparisonFunc)<<","<<d.MinLOD<<","<<d.MaxLOD;for(float c:d.BorderColor)f<<","<<c;f<<"\n";}
    ComPtr<ID3D11BlendState> blend;FLOAT factors[4]{};UINT mask=0;ctx->OMGetBlendState(blend.GetAddressOf(),factors,&mask);f<<"blend,"<<bool(blend)<<","<<mask;for(float c:factors)f<<","<<c;f<<"\n";
    if(blend){D3D11_BLEND_DESC d{};blend->GetDesc(&d);f<<"blend_flags,"<<d.AlphaToCoverageEnable<<","<<d.IndependentBlendEnable<<"\n";for(UINT i=0;i<8;++i){auto& b=d.RenderTarget[i];f<<"blend_rt,"<<i<<","<<b.BlendEnable<<","<<unsigned(b.SrcBlend)<<","<<unsigned(b.DestBlend)<<","<<unsigned(b.BlendOp)<<","<<unsigned(b.SrcBlendAlpha)<<","<<unsigned(b.DestBlendAlpha)<<","<<unsigned(b.BlendOpAlpha)<<","<<unsigned(b.RenderTargetWriteMask)<<"\n";}}
    ComPtr<ID3D11DepthStencilState> depth;UINT ref=0;ctx->OMGetDepthStencilState(depth.GetAddressOf(),&ref);f<<"depth,"<<bool(depth)<<","<<ref;if(depth){D3D11_DEPTH_STENCIL_DESC d{};depth->GetDesc(&d);f<<","<<d.DepthEnable<<","<<unsigned(d.DepthWriteMask)<<","<<unsigned(d.DepthFunc)<<","<<d.StencilEnable<<","<<unsigned(d.StencilReadMask)<<","<<unsigned(d.StencilWriteMask);}f<<"\n";
    ID3D11RenderTargetView* rt[8]{};ComPtr<ID3D11DepthStencilView> ds;ctx->OMGetRenderTargets(8,rt,ds.GetAddressOf());ComPtr<ID3D11RenderTargetView> rr[8];for(UINT i=0;i<8;++i)rr[i].Attach(rt[i]);
    for(UINT i=0;i<8;++i)if(rr[i]){D3D11_RENDER_TARGET_VIEW_DESC d{};rr[i]->GetDesc(&d);ComPtr<ID3D11Resource> r;rr[i]->GetResource(r.GetAddressOf());ComPtr<ID3D11Texture2D> t;f<<"rt,"<<i<<","<<reinterpret_cast<uintptr_t>(r.Get())<<","<<unsigned(d.Format)<<","<<unsigned(d.ViewDimension);if(r&&SUCCEEDED(r.As(&t))){D3D11_TEXTURE2D_DESC td{};t->GetDesc(&td);f<<","<<td.Width<<","<<td.Height<<","<<td.SampleDesc.Count;}f<<"\n";}
    if(ds){D3D11_DEPTH_STENCIL_VIEW_DESC d{};ds->GetDesc(&d);f<<"dsv,"<<unsigned(d.Format)<<","<<unsigned(d.ViewDimension)<<","<<d.Flags<<"\n";}
    ComPtr<ID3D11DeviceContext1> c1;ctx->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf()));
    for(UINT stage=0;stage<2;++stage){ID3D11Buffer* cb[14]{};UINT first[14]{},count[14]{};if(c1){if(stage)c1->PSGetConstantBuffers1(0,14,cb,first,count);else c1->VSGetConstantBuffers1(0,14,cb,first,count);}else{if(stage)ctx->PSGetConstantBuffers(0,14,cb);else ctx->VSGetConstantBuffers(0,14,cb);}
        ComPtr<ID3D11Buffer> bb[14];for(UINT i=0;i<14;++i)bb[i].Attach(cb[i]);for(UINT i=0;i<14;++i)if(bb[i]){D3D11_BUFFER_DESC d{};bb[i]->GetDesc(&d);f<<"cb,"<<stage<<","<<i<<","<<reinterpret_cast<uintptr_t>(bb[i].Get())<<","<<d.ByteWidth<<","<<first[i]<<","<<(c1?count[i]:d.ByteWidth/16)<<","<<unsigned(d.Usage)<<"\n";}}
}catch(...) {}}


struct EmJob { ComPtr<ID3D11DeviceContext> ctx; ComPtr<ID3D11Buffer> staging; std::filesystem::path path; UINT bytes=0; };
inline std::vector<EmJob> emJobs;
inline uint64_t emBytes=0;
inline void em_reset(){emJobs.clear();emBytes=0;}
inline void em_poll() noexcept {try{ExtractionScope scope;for(auto& j:emJobs){if(!j.staging)continue;D3D11_MAPPED_SUBRESOURCE m{};auto hr=j.ctx->Map(j.staging.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&m);if(hr==DXGI_ERROR_WAS_STILL_DRAWING)continue;if(SUCCEEDED(hr)){try{auto tmp=j.path;tmp+=L".partial";std::ofstream f(tmp,std::ios::binary);f.write(static_cast<const char*>(m.pData),j.bytes);f.close();if(f)std::filesystem::rename(tmp,j.path);}catch(...){}j.ctx->Unmap(j.staging.Get(),0);}j.staging.Reset();}emJobs.erase(std::remove_if(emJobs.begin(),emJobs.end(),[](const EmJob& j){return !j.staging;}),emJobs.end());}catch(...) {emJobs.clear();}}
inline void em_capture(ID3D11DeviceContext* ctx,uint32_t rid,uint64_t hash) noexcept {try{
    if(!(hash==11036404340844466862ull||hash==13045064396289882959ull||hash==13361901130423040901ull||hash==14211921090925937250ull||hash==15487611636050841343ull||hash==16437934186629279592ull||hash==17370084557018703352ull||hash==17373821449438738904ull||hash==18427485351034770562ull||hash==4874927421335248054ull||hash==5212192349178327971ull||hash==5507566293949982752ull)||emJobs.size()>58||emBytes>=16ull*1024*1024||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return;
    D3D11_VIEWPORT vp{};UINT vc=1;ctx->RSGetViewports(&vc,&vp);if(!vc||vp.Width!=3840||vp.Height!=2160)return;
    wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);if(!n||n>=32768)return;
    auto dir=std::filesystem::path(exe).parent_path()/L"edpt-emissive-v620"/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(startTick));std::filesystem::create_directories(dir);
    auto stem=std::to_wstring(frame)+L"_"+std::to_wstring(rid)+L"_"+std::to_wstring(hash)+L"_"+std::to_wstring(matSamples);
    std::ofstream log(dir/(stem+L".csv"));if(!log)return;ExtractionScope scope;ComPtr<ID3D11Device> dev;ctx->GetDevice(dev.GetAddressOf());if(!dev)return;
    auto capture=[&](ID3D11Buffer* b,const wchar_t* name,UINT first,UINT count,UINT stride){
        log<<std::filesystem::path(name).string()<<","<<first<<","<<count<<","<<stride<<",";
        if(!b){log<<"0,missing\n";return;}D3D11_BUFFER_DESC d{};b->GetDesc(&d);UINT bytes=d.ByteWidth;log<<bytes<<",";
        if(!bytes||bytes>256u*1024||emBytes+bytes>16ull*1024*1024||emJobs.size()>=64){log<<"limit\n";return;}
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;d.StructureByteStride=0;
        EmJob j;j.ctx=ctx;j.bytes=bytes;j.path=dir/(stem+L"_"+name+L".bin");if(FAILED(dev->CreateBuffer(&d,nullptr,j.staging.GetAddressOf()))){log<<"create_failed\n";return;}emJobs.push_back(std::move(j));ctx->CopyResource(emJobs.back().staging.Get(),b);emBytes+=bytes;log<<"queued\n";
    };
    ComPtr<ID3D11DeviceContext1> c1;ctx->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf()));
    for(UINT i=1;i<=2;++i){ComPtr<ID3D11Buffer> cb;UINT first=0,count=0;if(c1)c1->PSGetConstantBuffers1(i,1,cb.GetAddressOf(),&first,&count);else ctx->PSGetConstantBuffers(i,1,cb.GetAddressOf());capture(cb.Get(),i==1?L"cb1":L"cb2",first,count,16);}
    for(UINT i=0;i<4;++i){ComPtr<ID3D11ShaderResourceView> view;ctx->PSGetShaderResources(i,1,view.GetAddressOf());if(!view)continue;D3D11_SHADER_RESOURCE_VIEW_DESC d{};view->GetDesc(&d);if(d.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER&&d.ViewDimension!=D3D11_SRV_DIMENSION_BUFFEREX)continue;ComPtr<ID3D11Resource> r;view->GetResource(r.GetAddressOf());ComPtr<ID3D11Buffer> b;if(!r||FAILED(r.As(&b)))continue;D3D11_BUFFER_DESC bd{};b->GetDesc(&bd);capture(b.Get(),i==0?L"t0":i==1?L"t1":i==2?L"t2":L"t3",d.ViewDimension==D3D11_SRV_DIMENSION_BUFFER?d.Buffer.FirstElement:d.BufferEx.FirstElement,d.ViewDimension==D3D11_SRV_DIMENSION_BUFFER?d.Buffer.NumElements:d.BufferEx.NumElements,bd.StructureByteStride);}
}catch(...) {}}


// V82: bounded diagnostic, no change to production material or camera interfaces.
inline std::map<std::pair<uint32_t,uint64_t>,std::pair<unsigned,uint64_t>> mat82Seen;
inline uint64_t mat82Frame=~uint64_t(0);
inline unsigned mat82Total=0;
inline uint64_t mat821Stats[8]{};
inline std::filesystem::path mat821Dir;
inline void mat821_start(){try{wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);if(!n||n>=32768)return;mat821Dir=std::filesystem::path(exe).parent_path()/L"edpt-material-v82"/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(startTick));std::filesystem::create_directories(mat821Dir);std::ofstream f(mat821Dir/L"status.txt");f<<"V821 started\n";}catch(...) {}}
inline void mat821_status(){try{if(mat821Dir.empty())return;std::ofstream f(mat821Dir/L"status.txt",std::ios::app);f<<frame;for(auto v:mat821Stats)f<<","<<v;f<<","<<mat82Total<<"\n";}catch(...) {}}
inline void mat82_reset(){mat82Seen.clear();mat82Frame=~uint64_t(0);mat82Total=0;for(auto& v:mat821Stats)v=0;mat821Dir.clear();}
inline void mat82_capture(ID3D11DeviceContext* ctx,const MeshKey& mesh) noexcept {try{
    if(mat82Total>=192||mat82Frame==frame||emJobs.size()>=4||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return;
    ++mat821Stats[0];auto d=discovery.find(mesh);if(d==discovery.end())return;++mat821Stats[1];
    ComPtr<ID3D11PixelShader> ps;ctx->PSGetShader(ps.GetAddressOf(),nullptr,nullptr);uint64_t hash=0;UINT n=sizeof(hash);
    if(!ps||FAILED(ps->GetPrivateData(kEdpeShaderHashGuid,&n,&hash))||n!=sizeof(hash))return;
    ++mat821Stats[2];if(!(hash==36672105848335512ull||hash==3820620440388802471ull||hash==4771412617016934815ull||hash==4850864060802354608ull||hash==4874927421335248054ull||hash==5507566293949982752ull||hash==10685879412183588624ull||hash==13361901130423040901ull||hash==13689014263738923681ull||hash==14242009196436175279ull||hash==15487611636050841343ull||hash==16437934186629279592ull||hash==18427485351034770562ull))return;
    ++mat821Stats[3];auto key=std::make_pair(d->second,hash);auto it=mat82Seen.find(key);
    if(it!=mat82Seen.end()&&(it->second.first>=3||frame-it->second.second<120))return;
    D3D11_VIEWPORT vp{};UINT vc=1;ctx->RSGetViewports(&vc,&vp);if(!vc||vp.Width!=3840||vp.Height!=2160)return;
    ++mat821Stats[4];ComPtr<ID3D11Buffer> cb;ComPtr<ID3D11DeviceContext1> c1;ctx->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf()));UINT first=0,count=0;
    if(c1)c1->PSGetConstantBuffers1(2,1,cb.GetAddressOf(),&first,&count);else ctx->PSGetConstantBuffers(2,1,cb.GetAddressOf());
    if(!cb)return;++mat821Stats[5];D3D11_BUFFER_DESC bd{};cb->GetDesc(&bd);if(!c1)count=bd.ByteWidth/16;
    if(!bd.ByteWidth||bd.ByteWidth>65536||!count||uint64_t(first)*16>=bd.ByteWidth)return;
    ++mat821Stats[6];if(mat821Dir.empty())return;auto dir=mat821Dir;
    auto stem=std::to_wstring(frame)+L"_"+std::to_wstring(d->second)+L"_"+std::to_wstring(hash);
    mat82Frame=frame;ExtractionScope scope;ComPtr<ID3D11Device> dev;ctx->GetDevice(dev.GetAddressOf());if(!dev)return;
    D3D11_BUFFER_DESC sd{};sd.ByteWidth=bd.ByteWidth;sd.Usage=D3D11_USAGE_STAGING;sd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    EmJob j;j.ctx=ctx;j.bytes=bd.ByteWidth;j.path=dir/(stem+L".bin");if(FAILED(dev->CreateBuffer(&sd,nullptr,j.staging.GetAddressOf())))return;
    ++mat821Stats[7];std::ofstream f(dir/(stem+L".csv"));if(!f)return;
    f<<"cb2,"<<first<<","<<count<<","<<bd.ByteWidth<<","<<reinterpret_cast<uintptr_t>(cb.Get())<<"\n";
    ID3D11ShaderResourceView* raw[32]{};ctx->PSGetShaderResources(0,32,raw);ComPtr<ID3D11ShaderResourceView> views[32];for(UINT i=0;i<32;++i)views[i].Attach(raw[i]);
    for(UINT i=0;i<32;++i)if(views[i]){D3D11_SHADER_RESOURCE_VIEW_DESC v{};views[i]->GetDesc(&v);UINT layer=0,layers=0,mip=0,mips=0;if(v.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2DARRAY){layer=v.Texture2DArray.FirstArraySlice;layers=v.Texture2DArray.ArraySize;mip=v.Texture2DArray.MostDetailedMip;mips=v.Texture2DArray.MipLevels;}else if(v.ViewDimension==D3D11_SRV_DIMENSION_TEXTURE2D){layers=1;mip=v.Texture2D.MostDetailedMip;mips=v.Texture2D.MipLevels;}f<<"srv,"<<i<<","<<unsigned(v.Format)<<","<<unsigned(v.ViewDimension)<<","<<layer<<","<<layers<<","<<mip<<","<<mips<<"\n";}
    f.close();if(!f)return;
    emJobs.push_back(std::move(j));ctx->CopyResource(emJobs.back().staging.Get(),cb.Get());++mat82Total;auto& state=mat82Seen[key];++state.first;state.second=frame;
}catch(...) {}}

inline void material_observe(ID3D11DeviceContext* ctx,const MeshKey& m){
    ++matProbe;auto d=discovery.find(m);if(d==discovery.end()||!identityFile)return;
    if(std::find(rigidPrevious.begin(),rigidPrevious.end(),m)==rigidPrevious.end())return;
    ++matKnown;ComPtr<ID3D11PixelShader> ps;ctx->PSGetShader(ps.GetAddressOf(),nullptr,nullptr);if(!ps){++matNoPS;return;}
    uint64_t hash=0;UINT n=sizeof(hash);if(FAILED(ps->GetPrivateData(kEdpeShaderHashGuid,&n,&hash))||n!=sizeof(hash))hash=0;
    auto key=std::make_pair(d->second,hash?hash:static_cast<uint64_t>(reinterpret_cast<uintptr_t>(ps.Get())));
    auto it=materialSeen.find(key);if(it!=materialSeen.end()&&it->second==frame/120){++matRepeat;return;}
    if(it==materialSeen.end()&&materialSeen.size()>=2048){++matLimit;return;}
    materialSeen[key]=frame/120;++matSamples;surface_dump(ctx,ps.Get(),d->second);material_state_dump(ctx,d->second);em_capture(ctx,d->second,hash);
    D3D11_VIEWPORT vp{};UINT vc=1;ctx->RSGetViewports(&vc,&vp);
    ID3D11ShaderResourceView* raw[32]{};ctx->PSGetShaderResources(0,32,raw);
    ComPtr<ID3D11ShaderResourceView> views[32];for(UINT j=0;j<32;++j)views[j].Attach(raw[j]);
    std::fprintf(identityFile,"%llu,%llu,material,%u,%llu,%llu,%.0f,%.0f\n",(unsigned long long)startTick,(unsigned long long)frame,d->second,(unsigned long long)hash,(unsigned long long)reinterpret_cast<uintptr_t>(ps.Get()),vp.Width,vp.Height);
    for(UINT j=0;j<32;++j){if(!views[j])continue;D3D11_SHADER_RESOURCE_VIEW_DESC vd{};views[j]->GetDesc(&vd);
        ComPtr<ID3D11Resource> res;views[j]->GetResource(res.GetAddressOf());ComPtr<ID3D11Texture2D> tex;if(!res||FAILED(res.As(&tex)))continue;
        D3D11_TEXTURE2D_DESC td{};tex->GetDesc(&td);++matTextures; if(hash==18427485351034770562ull&&j==1&&vp.Width==3840&&vp.Height==2160)array_observe(ctx,tex.Get(),td,vd);texture_observe(ctx,tex.Get(),td,vd);
        std::fprintf(identityFile,"%llu,%llu,texture,%u,%llu,%llu,%u,%llu,%llu,%u,%u,%u,%u,%u,%u,%u,%u\n",(unsigned long long)startTick,(unsigned long long)frame,d->second,(unsigned long long)hash,(unsigned long long)reinterpret_cast<uintptr_t>(ps.Get()),j,(unsigned long long)reinterpret_cast<uintptr_t>(views[j].Get()),(unsigned long long)reinterpret_cast<uintptr_t>(res.Get()),unsigned(vd.Format),unsigned(vd.ViewDimension),td.Width,td.Height,td.MipLevels,td.ArraySize,unsigned(td.Format),td.BindFlags);
    }
}
inline void discovery_reset(){mat82_reset();em_reset();texture_reset();materialSeen.clear();matProbe=matKnown=matNoPS=matRepeat=matLimit=matSamples=matTextures=0;discovery.clear();discoveryHits=discoveryNew=discoveryDropped=0;}
inline void discovery_observe(const std::vector<MeshKey>& meshes){
    if(!identityFile)return;
    for(const auto& m:meshes){
        if(discovery.find(m)!=discovery.end()){++discoveryHits;continue;}
        if(discovery.size()>=16384){++discoveryDropped;continue;}
        uint32_t id=static_cast<uint32_t>(discovery.size()+1);
        discovery.emplace(m,id);++discoveryNew;
        std::fprintf(identityFile,"%llu,%llu,discovery_new,%u,%llu,%llu,%u,%u,%u,%u,%d\n",
            (unsigned long long)startTick,(unsigned long long)frame,id,
            (unsigned long long)std::get<0>(m),(unsigned long long)std::get<1>(m),
            std::get<2>(m),std::get<3>(m),std::get<4>(m),std::get<5>(m),std::get<6>(m));
    }
    if(frame%120==0)std::fprintf(identityFile,"%llu,%llu,discovery_stats,%llu,%llu,%llu\n",
        (unsigned long long)startTick,(unsigned long long)frame,(unsigned long long)discoveryNew,
        (unsigned long long)discoveryHits,(unsigned long long)discoveryDropped);
}

struct RigidPacket { char magic[8]; uint32_t version,size; uint64_t frame,session; uint32_t pid,valid,support,reserved; double position[3],quaternion[4],scale; };
static_assert(sizeof(RigidPacket)==112);
struct ScenePacket { RigidPacket ship; Packet camera; };
static_assert(sizeof(ScenePacket)==712);
inline Packet pairedCamera{};
inline HANDLE rigidMap=nullptr,rigidMutex=nullptr;
inline ScenePacket* rigidShared=nullptr;
inline void rigid_close(){if(rigidShared)UnmapViewOfFile(rigidShared);if(rigidMap)CloseHandle(rigidMap);if(rigidMutex)CloseHandle(rigidMutex);rigidShared=nullptr;rigidMap=rigidMutex=nullptr;rigidGroups.clear();rigidPrevious.clear();vbReset79();syncCB.clear();syncGroup.clear();syncVotes.clear();modelOrder631.clear();candidates631.clear();}
inline ScenePacket previous102{};
inline void rigid_send(RigidPacket& p){
    if(p.valid&&p.support==33&&pairedCamera.frame==p.frame)previous102={p,pairedCamera};
    else previous102={};
    if(!rigidShared){rigidMutex=CreateMutexW(nullptr,FALSE,L"Local\\EDPT.Scene.V1.Mutex");rigidMap=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(ScenePacket),L"Local\\EDPT.Scene.V1");if(rigidMap&&rigidMutex)rigidShared=static_cast<ScenePacket*>(MapViewOfFile(rigidMap,FILE_MAP_WRITE,0,0,sizeof(ScenePacket)));if(!rigidShared){rigid_close();return;}}
    DWORD w=WaitForSingleObject(rigidMutex,0);if(w==WAIT_OBJECT_0||w==WAIT_ABANDONED){ScenePacket pair{};pair.ship=p;if(pairedCamera.frame==p.frame)pair.camera=pairedCamera;else pair.ship.valid=0;std::memcpy(rigidShared,&pair,sizeof(pair));ReleaseMutex(rigidMutex);}
}
inline uint64_t lightLiveFrame=0;
inline double emissionClock=0; inline uint64_t emissionClockFrame=~uint64_t(0);
inline double lightLiveDir[3]{},lightLiveRGB[3]{};
inline void light_live_capture(const float* b,uint64_t f){
    if(std::isfinite(b[210*4+1]) && b[210*4+1]>=0){emissionClock=b[210*4+1];emissionClockFrame=f;}
    double n=0;for(int i=0;i<3;++i){double d=b[290*4+i],c=b[292*4+i];if(!std::isfinite(d)||!std::isfinite(c)||c<0)return;n+=d*d;}
    if(std::abs(n-1)>0.02)return;
    for(int i=0;i<3;++i){lightLiveDir[i]=b[290*4+i];lightLiveRGB[i]=b[292*4+i];}lightLiveFrame=f;
}
inline void local_pose(const RigidPacket& p);
inline void rigid_finish(){
    const auto t0=std::chrono::steady_clock::now();
    unsigned noCB=0,rejectFar=0,rejectScale=0,rejectSmall=0,lowOverlap=0,eligible=0,publishFail=0;
    const size_t previous=rigidPrevious.size();
    RigidPacket p{};std::memcpy(p.magic,"EDPTSHIP",8);p.version=1;p.size=sizeof(p);p.frame=frame;p.session=startTick;p.pid=GetCurrentProcessId();
    size_t best=0;bool tie=false;const RigidKey* winner=nullptr;const std::vector<MeshKey>* meshes=nullptr;
    for(auto& item:rigidGroups){auto& k=item.first;auto& v=item.second;auto c=syncGroup.find(k);if(c==syncGroup.end()){++noCB;if(!syncGroup.empty()||shipCameraFrame!=frame||pairedCamera.frame!=frame||rigidPrevious.empty())continue;}const float* b=c==syncGroup.end()?nullptr:c->second.b;double dx=std::get<5>(k)-(b?b[960]:shipCamera[0]),dy=std::get<6>(k)-(b?b[961]:shipCamera[1]),dz=std::get<7>(k)-(b?b[962]:shipCamera[2]);if(dx*dx+dy*dy+dz*dz>25){++rejectFar;continue;}if(std::abs(std::get<0>(k)-1)>0.001){++rejectScale;continue;}if(v.size()<4){++rejectSmall;continue;}
        size_t overlap=0;for(auto& m:v)if(std::find(rigidPrevious.begin(),rigidPrevious.end(),m)!=rigidPrevious.end())++overlap;
        if(!rigidPrevious.empty()&&(overlap<4||(c==syncGroup.end()&&(overlap!=rigidPrevious.size()||v.size()!=rigidPrevious.size())))){++lowOverlap;continue;}++eligible;size_t score=rigidPrevious.empty()?v.size():overlap;
        if(score>best){best=score;winner=&k;meshes=&v;tie=false;}else if(score==best)tie=true;
    }
    // A filtered frame may not replace the validated mesh set with a partial one.
    if(!vbFull79 && winner && !tie && (best!=previous || meshes->size()!=previous))winner=nullptr;
    unsigned fallback630=0;
    if(winner&&!tie){
        const SyncCB* latest=nullptr;
        for(const auto& c:candidates631){if(c.frame!=frame)continue;double d2=0;for(int i=0;i<3;++i){double d=double(c.b[960+i])-(i==0?std::get<5>(*winner):i==1?std::get<6>(*winner):std::get<7>(*winner));d2+=d*d;}if(!std::isfinite(d2)||d2>25)continue;
            if(!latest||c.order631>=latest->order631)latest=&c;
        }
        if(!latest||!publish(latest->b,frame,nullptr,5360,0,true)){++publishFail;winner=nullptr;}
        else {fallback630=3;if(identityFile)std::fprintf(identityFile,"%llu,%llu,choice632,%llu,%llu,%zu\n",(unsigned long long)p.session,(unsigned long long)frame,(unsigned long long)modelOrder631.at(*winner),(unsigned long long)latest->order631,candidates631.size());}
    }
    if(winner&&!tie){auto& k=*winner;p.valid=1;p.support=static_cast<uint32_t>(meshes->size());p.scale=std::get<0>(k);p.position[0]=std::get<5>(k);p.position[1]=std::get<6>(k);p.position[2]=std::get<7>(k);uint16_t q[]={std::get<1>(k),std::get<2>(k),std::get<3>(k),std::get<4>(k)};double norm=0;for(int i=0;i<4;++i){p.quaternion[i]=double(q[i])*0.000030518509447574615-1;norm+=p.quaternion[i]*p.quaternion[i];}for(double& x:p.quaternion)x/=std::sqrt(norm);rigidPrevious=*meshes;discovery_observe(*meshes);}
    if(identityFile)std::fprintf(identityFile,"%llu,%llu,rigid,%u,%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",(unsigned long long)p.session,(unsigned long long)p.frame,p.valid,p.support,p.scale,p.position[0],p.position[1],p.position[2],p.quaternion[0],p.quaternion[1],p.quaternion[2],p.quaternion[3]);
    if(identityFile && p.valid && emissionClockFrame==frame && pairedCamera.frame==frame) std::fprintf(identityFile,"%llu,%llu,emission623,%u,%.9g\n",(unsigned long long)p.session,(unsigned long long)frame,p.pid,emissionClock);
    if(identityFile && p.valid && lightLiveFrame==frame && pairedCamera.frame==frame){
        std::fprintf(identityFile,"%llu,%llu,light63,%u",(unsigned long long)p.session,(unsigned long long)p.frame,p.pid);
        for(double x:lightLiveDir)std::fprintf(identityFile,",%.9g",x);
        for(double x:lightLiveRGB)std::fprintf(identityFile,",%.9g",x);
        for(double x:p.quaternion)std::fprintf(identityFile,",%.17g",x);
        std::fputc('\n',identityFile);
    }
    if(identityFile) {std::fprintf(identityFile,"%llu,%llu,pose630,%u,%u,%u",(unsigned long long)p.session,(unsigned long long)frame,p.valid,p.support,fallback630);for(double x:p.position)std::fprintf(identityFile,",%.17g",x);for(double x:p.quaternion)std::fprintf(identityFile,",%.17g",x);for(double x:pairedCamera.pos)std::fprintf(identityFile,",%.17g",x);for(double x:pairedCamera.origin)std::fprintf(identityFile,",%.17g",x);for(double x:pairedCamera.view)std::fprintf(identityFile,",%.17g",x);std::fputc('\n',identityFile);}
    if(identityFile)std::fprintf(identityFile,"%llu,%llu,vb79,%u,%zu,%zu,%llu,%llu\n",(unsigned long long)p.session,(unsigned long long)frame,unsigned(vbFull79),vbKnown79.size(),vbSeen79.size(),(unsigned long long)vbSkipped79,(unsigned long long)vbSkippedBytes79);
    if(identityFile)std::fprintf(identityFile,"%llu,%llu,draw712,%llu\n",(unsigned long long)p.session,(unsigned long long)frame,(unsigned long long)drawSkipped710);
    drawSkipped710=0;
    // Bootstrap and recover with full capture. Periodically rediscover resources.
    if(p.valid && previous && best==previous && p.support==previous && !vbSeen79.empty()){
        vbKnown79.swap(vbSeen79);vbFull79=false; // V7.11: recover on validation failure, not periodic full capture.
    }else{vbKnown79.clear();vbFull79=true;}
    vbSeen79.clear();vbSkipped79=vbSkippedBytes79=0;
    const auto t1=std::chrono::steady_clock::now();
    local_pose(p);rigid_send(p);
    const auto t2=std::chrono::steady_clock::now();
    if(identityFile)std::fprintf(identityFile,"%llu,%llu,diag626,%u,%u,%zu,%zu,%zu,%u,%u,%u,%u,%u,%u,%zu,%u,%u,%zu,%u,%u,%u,%llu,%llu,%.3f,%.3f\n",
        (unsigned long long)p.session,(unsigned long long)frame,p.valid,p.support,rigidGroups.size(),syncGroup.size(),syncCB.size(),noCB,rejectFar,rejectScale,rejectSmall,lowOverlap,eligible,best,unsigned(tie),publishFail,previous,identityDraws,identityMiss,identityDropped,(unsigned long long)shipRecords.size(),(unsigned long long)identityRows,std::chrono::duration<double,std::micro>(t1-t0).count(),std::chrono::duration<double,std::micro>(t2-t1).count());
    if(identityFile){std::fprintf(identityFile,"%llu,%llu,sync629",(unsigned long long)p.session,(unsigned long long)frame);for(unsigned v:sync629)std::fprintf(identityFile,",%u",v);std::fputc('\n',identityFile);}
    if(identityFile)std::fprintf(identityFile,"%llu,%llu,perf76,%llu,%llu,%.3f,%.3f,%.3f\n",(unsigned long long)p.session,(unsigned long long)frame,(unsigned long long)lookup76,(unsigned long long)hit76,drawUs76,scanUs76,modelUs76);
    lookup76=hit76=0;drawUs76=scanUs76=modelUs76=0;
    for(auto& v:sync629)v=0;
    rigidGroups.clear();syncGroup.clear();syncVotes.clear();modelOrder631.clear();candidates631.clear();
    for(auto it=syncCB.begin();it!=syncCB.end();){if(it->second.frame>frame||frame-it->second.frame>=120)it=syncCB.erase(it);else ++it;}
}
inline bool identity_sample(){return frame!=0;}
inline void identity_open(){
    wchar_t path[32768]{};DWORD n=GetModuleFileNameW(nullptr,path,32768);if(!n||n>=32768)return;
    auto* slash=std::wcsrchr(path,L'\\');if(!slash)return;
    const wchar_t name[]=L"edpt_ship_v51_identity.csv";
    if(size_t(slash-path)+1+sizeof(name)/sizeof(wchar_t)>32768)return;
    std::memcpy(slash+1,name,sizeof(name));if(((identityFile=_wfsopen(path,L"a+",_SH_DENYNO))==nullptr))return;
    std::fseek(identityFile,0,SEEK_END);
    if(std::ftell(identityFile)==0)std::fputs("session,frame,kind,draw,vb0,vb1,ib,stride0,stride1,off0,off1,iboff,count,start,base,first,instances,shader,srv,resource,viewfirst,viewcount,instance,modelindex,status,skin,scale,qx,qy,qz,qw,px,py,pz\n",identityFile);
}
inline void identity_reset(){diag627Calls=diag627NoVS=diag627NoHash=diag627Target=diag627Other=0;diag627Hashes.clear();identityVB.clear();identityBytes=0;identityDraws=identityRows=identityMiss=identityDropped=0;}
inline void identity_finish(){if(identityFile&&identity_sample()){rigid_finish();
    std::fprintf(identityFile,"%llu,%llu,draw627,%u,%u,%u,%u,%u,%llu\n",(unsigned long long)startTick,(unsigned long long)frame,diag627Calls,diag627NoVS,diag627NoHash,diag627Target,diag627Other,(unsigned long long)edpt_geometry::target);
    if(frame%60==0)for(const auto& item:diag627Hashes)std::fprintf(identityFile,"%llu,%llu,hash627,%llu,%llu\n",(unsigned long long)startTick,(unsigned long long)frame,(unsigned long long)item.first,(unsigned long long)item.second);
    std::fprintf(identityFile,"%llu,%llu,summary,%u,%zu,%u,%u\n",(unsigned long long)startTick,(unsigned long long)frame,identityDraws,identityBytes,identityMiss,identityDropped);if(frame%120==0)material_stats();if(frame%12==0)std::fflush(identityFile);}identity_reset();}
// V169: WRITE_DISCARD buffers may be write-combined. Read each aligned
// block once through the streaming load buffer, then work in cached memory.
inline bool streaming169(const void* ptr){
    static const bool supported=IsProcessorFeaturePresent(PF_SSE4_1_INSTRUCTIONS_AVAILABLE)!=0;
    return supported && !(reinterpret_cast<uintptr_t>(ptr)&15);
}
inline __m128i load169(const unsigned char* src){
    return _mm_stream_load_si128(reinterpret_cast<__m128i*>(const_cast<unsigned char*>(src)));
}
inline void snapshot169(unsigned char* dst,const unsigned char* src,size_t size){
    if(streaming169(src)){
        _mm_mfence();
        while(size>=64){
            auto a=load169(src), b=load169(src+16), c=load169(src+32), d=load169(src+48);
            _mm_storeu_si128((__m128i*)dst,a);
            _mm_storeu_si128((__m128i*)(dst+16),b);
            _mm_storeu_si128((__m128i*)(dst+32),c);
            _mm_storeu_si128((__m128i*)(dst+48),d);
            dst+=64;src+=64;size-=64;
        }
        _mm_mfence();
    }
    if(size)std::memcpy(dst,src,size);
}
inline void identity_store(ID3D11Resource* r,const void* data,UINT bytes){
    if(!identity_sample()||!identityFile)return;
    if(!vbFull79 && !vbKnown79.count(r)){++vbSkipped79;vbSkippedBytes79+=bytes;return;}
    Perf76 vbTiming78{vbUs78};vbBytes78+=bytes;
    auto it=identityVB.find(r);size_t old=it==identityVB.end()?0:it->second.bytes.size();
    if(identityBytes-old+bytes>16u*1024*1024){if(it!=identityVB.end()){identityBytes-=old;identityVB.erase(it);}++identityDropped;return;}
    auto& v=identityVB[r];v.hold=r;v.bytes.resize(bytes);snapshot169(v.bytes.data(),static_cast<const unsigned char*>(data),bytes);identityBytes=identityBytes-old+bytes;
}

// V6 discovery: bounded CPU-upload snapshots and PS binding observations.
inline uint64_t lightFrame=0, lightBytes=0;
inline unsigned lightDraws=0, lightUploads=0;
inline std::map<uintptr_t,unsigned> lightLatest;
inline std::map<uint64_t,bool> lightSeen;
inline std::filesystem::path lightDir;

struct LocalJob { ComPtr<ID3D11Buffer> staging; UINT bytes=0,slot=0; };
inline std::vector<LocalJob> localJobs;
inline ComPtr<ID3D11DeviceContext> localCtx;
inline uint64_t localLast=0,localFrame=0,localBytes=0;
inline unsigned localCount=0;
inline std::filesystem::path localDir;
inline void local_pose(const RigidPacket& p){try{if(localDir.empty()||localFrame!=p.frame||!p.valid||pairedCamera.frame!=p.frame)return;auto path=localDir/(std::to_wstring(p.frame)+L"_pose.bin");auto tmp=path;tmp+=L".partial";std::ofstream f(tmp,std::ios::binary);f.write(reinterpret_cast<const char*>(&p),sizeof(p));f.write(reinterpret_cast<const char*>(&pairedCamera),sizeof(pairedCamera));f.close();if(f)std::filesystem::rename(tmp,path);}catch(...) {}}
inline unsigned localRun=0;
inline uint64_t localDiagFrame=~uint64_t(0);
inline std::map<uint64_t,bool> localDiagSeen;
inline void local_event(const char* event,uint64_t f) noexcept {try{if(!localDir.empty()){std::ofstream log(localDir/L"events.csv",std::ios::app);log<<event<<","<<f<<","<<localCount<<","<<localBytes<<"\n";}}catch(...) {}}
inline void local_begin(uint64_t f) noexcept {try{wchar_t exe[32768]{};DWORD len=GetModuleFileNameW(nullptr,exe,32768);if(!len||len>=32768)return;localDir=std::filesystem::path(exe).parent_path()/L"edpt-local-v6113"/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(GetTickCount64())+L"_"+std::to_wstring(++localRun));std::filesystem::create_directories(localDir);localDiagFrame=~uint64_t(0);localDiagSeen.clear();local_event("start",f);}catch(...) {}}
inline void local_reset(){localJobs.clear();localCtx.Reset();localLast=localFrame=localBytes=0;localCount=0;localDir.clear();}
inline void local_poll() noexcept {try{
    if(!localCtx)return;ExtractionScope scope;
    for(auto& j:localJobs){if(!j.staging)continue;D3D11_MAPPED_SUBRESOURCE m{};
        auto hr=localCtx->Map(j.staging.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&m);
        if(hr==DXGI_ERROR_WAS_STILL_DRAWING)continue;
        if(SUCCEEDED(hr)){try{auto path=localDir/(std::to_wstring(localFrame)+L"_"+std::to_wstring(j.slot)+L".bin");auto tmp=path;tmp+=L".partial";std::ofstream f(tmp,std::ios::binary);f.write(static_cast<const char*>(m.pData),j.bytes);f.close();if(f)std::filesystem::rename(tmp,path);}catch(...){}localCtx->Unmap(j.staging.Get(),0);}
        j.staging.Reset();
    }
    for(auto& j:localJobs)if(j.staging)return;localJobs.clear();localCtx.Reset();
}catch(...) {localJobs.clear();localCtx.Reset();}}
inline void local_draw(ID3D11DeviceContext* ctx) noexcept {try{
    if(!ctx||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE||localCtx||localCount>=4096||localBytes>=256ull*1024*1024||(localLast&&frame-localLast<12))return;
    ComPtr<ID3D11PixelShader> ps;ctx->PSGetShader(ps.GetAddressOf(),nullptr,nullptr);uint64_t hash=0;UINT n=sizeof(hash);
    if(!ps||FAILED(ps->GetPrivateData(kEdpeShaderHashGuid,&n,&hash)))hash=0;
    if(!localDir.empty() && frame%120==0){if(localDiagFrame!=frame){localDiagFrame=frame;localDiagSeen.clear();}if(localDiagSeen.size()<512 && !localDiagSeen.count(hash)){localDiagSeen[hash]=true;std::ofstream log(localDir/L"shaders.csv",std::ios::app);log<<frame<<","<<hash<<"\n";}}
    if(hash!=4432741407179786973ull||localDir.empty())return;
    localLast=frame;localFrame=frame;++localCount;

    std::ofstream log(localDir/L"bindings.csv",std::ios::app);ExtractionScope scope;ComPtr<ID3D11Device> dev;ctx->GetDevice(dev.GetAddressOf());if(!dev)return;
    {std::ofstream meta(localDir/L"pass.csv",std::ios::app);
    D3D11_VIEWPORT vp[16]{}; UINT nv=16; ctx->RSGetViewports(&nv,vp);
    ComPtr<ID3D11RenderTargetView> rt; ctx->OMGetRenderTargets(1,rt.GetAddressOf(),nullptr);
    ComPtr<ID3D11Texture2D> tex; if(rt){ComPtr<ID3D11Resource> res;rt->GetResource(res.GetAddressOf());if(res)res.As(&tex);}
    D3D11_TEXTURE2D_DESC td{};if(tex)tex->GetDesc(&td);
    meta<<frame<<","<<nv<<","<<(nv?vp[0].Width:0)<<","<<(nv?vp[0].Height:0)<<","<<td.Width<<","<<td.Height<<","<<UINT(td.Format)<<"\n";}
    localCtx=ctx;
    auto capture=[&](ID3D11Buffer* b,UINT slot,UINT first,UINT count,UINT format,UINT flags){
        if(!b){log<<frame<<","<<slot<<",0,0,0,0,0,missing\n";return;}
        D3D11_BUFFER_DESC d{};b->GetDesc(&d);const UINT bytes=d.ByteWidth;
        log<<frame<<","<<slot<<","<<bytes<<","<<first<<","<<count<<","<<format<<","<<flags<<",";
        if(!bytes||bytes>64u*1024||localBytes+bytes>256ull*1024*1024){log<<"limit\n";return;}
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;d.StructureByteStride=0;
        LocalJob j;j.bytes=bytes;j.slot=slot;if(FAILED(dev->CreateBuffer(&d,nullptr,j.staging.GetAddressOf()))){log<<"create_failed\n";return;}
        localJobs.push_back(std::move(j));ctx->CopyResource(localJobs.back().staging.Get(),b);localBytes+=bytes;log<<"queued\n";
    };
    ID3D11ShaderResourceView* raw[1]{};ctx->PSGetShaderResources(0,1,raw);ComPtr<ID3D11ShaderResourceView> views[1];views[0].Attach(raw[0]);
    for(UINT i=0;i<1;++i){ComPtr<ID3D11Buffer> b;D3D11_SHADER_RESOURCE_VIEW_DESC d{};if(views[i]){views[i]->GetDesc(&d);ComPtr<ID3D11Resource> r;views[i]->GetResource(r.GetAddressOf());if(r)r.As(&b);}if(d.ViewDimension==D3D11_SRV_DIMENSION_BUFFEREX)capture(b.Get(),i,d.BufferEx.FirstElement,d.BufferEx.NumElements,UINT(d.Format),d.BufferEx.Flags);else if(d.ViewDimension==D3D11_SRV_DIMENSION_BUFFER)capture(b.Get(),i,d.Buffer.FirstElement,d.Buffer.NumElements,UINT(d.Format),0);else capture(nullptr,i,0,0,0,0);}
    {ComPtr<ID3D11ShaderResourceView> view;ctx->VSGetShaderResources(0,1,view.GetAddressOf());ComPtr<ID3D11Buffer> b;D3D11_SHADER_RESOURCE_VIEW_DESC d{};if(view){view->GetDesc(&d);ComPtr<ID3D11Resource> r;view->GetResource(r.GetAddressOf());if(r)r.As(&b);}if(d.ViewDimension==D3D11_SRV_DIMENSION_BUFFER)capture(b.Get(),300,d.Buffer.FirstElement,d.Buffer.NumElements,UINT(d.Format),0);else if(d.ViewDimension==D3D11_SRV_DIMENSION_BUFFEREX)capture(b.Get(),300,d.BufferEx.FirstElement,d.BufferEx.NumElements,UINT(d.Format),d.BufferEx.Flags);else capture(nullptr,300,0,0,0,0);}
    ComPtr<ID3D11DeviceContext1> c1;ctx->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf()));
    for(UINT i=0;i<14;++i){ComPtr<ID3D11Buffer> cb;UINT first=0,count=0;if(c1)c1->VSGetConstantBuffers1(i,1,cb.GetAddressOf(),&first,&count);else ctx->VSGetConstantBuffers(i,1,cb.GetAddressOf());if(cb)capture(cb.Get(),200+i,first,count,0,0);}
    {ComPtr<ID3D11Buffer> cb;UINT first=0,count=0;if(c1)c1->PSGetConstantBuffers1(2,1,cb.GetAddressOf(),&first,&count);else ctx->PSGetConstantBuffers(2,1,cb.GetAddressOf());capture(cb.Get(),102,first,count,0,0);}
    ComPtr<ID3D11VertexShader> vs;ctx->VSGetShader(vs.GetAddressOf(),nullptr,nullptr);if(vs){std::vector<char> code(262144);UINT size=static_cast<UINT>(code.size());if(SUCCEEDED(vs->GetPrivateData(kEdpeVertexBytecodeGuid,&size,code.data()))&&size&&size<=code.size()){std::ofstream f(localDir/(std::to_wstring(frame)+L"_vs.dxbc"),std::ios::binary);f.write(code.data(),size);}}

}catch(...) {}}

inline void light_reset(){local_reset();lightFrame=0;lightBytes=0;lightDraws=lightUploads=0;lightLatest.clear();lightSeen.clear();lightDir.clear();}
inline bool light_sample(){return false;}
inline bool light_prepare(){
    if(lightFrame!=frame){lightFrame=frame;lightLatest.clear();lightSeen.clear();}
    if(lightDir.empty()){wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);if(!n||n>=32768)return false;lightDir=std::filesystem::path(exe).parent_path()/L"edpt-light-v60"/(std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(startTick));std::filesystem::create_directories(lightDir);}
    return true;
}
inline void light_upload(ID3D11Resource* r,const void* data,UINT bytes) noexcept {try{
    if(!light_sample()||!data||!bytes||bytes>1048576||lightUploads>=8192||lightBytes+bytes>64ull*1024*1024||!light_prepare())return;
    unsigned id=++lightUploads;lightBytes+=bytes;
    std::ofstream f(lightDir/(std::to_wstring(id)+L".bin"),std::ios::binary);f.write(static_cast<const char*>(data),bytes);f.close();if(!f)return;
    lightLatest[reinterpret_cast<uintptr_t>(r)]=id;
    std::ofstream log(lightDir/L"uploads.csv",std::ios::app);log<<frame<<","<<id<<","<<reinterpret_cast<uintptr_t>(r)<<","<<bytes<<"\n";
}catch(...) {}}
inline void light_draw(ID3D11DeviceContext* ctx) noexcept {try{
    // V76: local-light research capture disabled; live star and emission clock unchanged.
    if(!light_sample()||!light_prepare())return;
    ComPtr<ID3D11PixelShader> ps;ctx->PSGetShader(ps.GetAddressOf(),nullptr,nullptr);if(!ps)return;
    uint64_t hash=0;UINT n=sizeof(hash);if(FAILED(ps->GetPrivateData(kEdpeShaderHashGuid,&n,&hash))||!hash)return;
    if(lightSeen.count(hash))return;lightSeen[hash]=true;++lightDraws;
    auto path=lightDir/(std::to_wstring(hash)+L".dxbc");if(!std::filesystem::exists(path)){std::vector<char> b(65536);n=static_cast<UINT>(b.size());if(SUCCEEDED(ps->GetPrivateData(kEdpePixelBytecodeGuid,&n,b.data()))&&n&&n<=b.size()){std::ofstream f(path,std::ios::binary);f.write(b.data(),n);}}
    std::ofstream log(lightDir/L"bindings.csv",std::ios::app);
    D3D11_VIEWPORT vp{};UINT nv=1;ctx->RSGetViewports(&nv,&vp);
    log<<"draw,"<<frame<<","<<hash<<","<<vp.Width<<","<<vp.Height<<"\n";
    ComPtr<ID3D11DeviceContext1> c1;ctx->QueryInterface(IID_PPV_ARGS(c1.GetAddressOf()));
    ID3D11Buffer* raw[14]{};UINT first[14]{},count[14]{};if(c1)c1->PSGetConstantBuffers1(0,14,raw,first,count);else ctx->PSGetConstantBuffers(0,14,raw);
    ComPtr<ID3D11Buffer> cb[14];for(UINT i=0;i<14;++i)cb[i].Attach(raw[i]);
    for(UINT i=0;i<14;++i)if(cb[i]){D3D11_BUFFER_DESC d{};cb[i]->GetDesc(&d);auto addr=reinterpret_cast<uintptr_t>(cb[i].Get());auto it=lightLatest.find(addr);log<<"cb,"<<frame<<","<<hash<<","<<i<<","<<addr<<","<<first[i]<<","<<(c1?count[i]:d.ByteWidth/16)<<","<<d.ByteWidth<<","<<(it==lightLatest.end()?0:it->second)<<"\n";}
    ID3D11ShaderResourceView* rv[32]{};ctx->PSGetShaderResources(0,32,rv);ComPtr<ID3D11ShaderResourceView> views[32];for(UINT i=0;i<32;++i)views[i].Attach(rv[i]);
    for(UINT i=0;i<32;++i)if(views[i]){D3D11_SHADER_RESOURCE_VIEW_DESC d{};views[i]->GetDesc(&d);ComPtr<ID3D11Resource> r;views[i]->GetResource(r.GetAddressOf());log<<"srv,"<<frame<<","<<hash<<","<<i<<","<<reinterpret_cast<uintptr_t>(r.Get())<<","<<unsigned(d.ViewDimension)<<","<<unsigned(d.Format)<<"\n";}
}catch(...) {}}
inline UINT light_cb_size(ID3D11Resource* r){if(!r)return 0;ComPtr<ID3D11Buffer> b;if(FAILED(r->QueryInterface(IID_PPV_ARGS(b.GetAddressOf()))))return 0;D3D11_BUFFER_DESC d{};b->GetDesc(&d);return (d.BindFlags&D3D11_BIND_CONSTANT_BUFFER)&&d.ByteWidth<=1048576?d.ByteWidth:0;}

// Retain the validated cockpit keys across partial camera samples.
inline std::vector<MeshKey> cockpit194;
inline UINT64 keySession194=0;
inline thread_local bool matched100=false;
inline ShipRecord first102{};
inline UINT64 session102=0,frame102=0;
inline const SyncCB* find102(const ShipRecord& rec){
 const SyncCB* latest=nullptr;
 for(const auto& c:candidates631){
  if(c.frame!=frame)continue;
  double d2=0;for(int j=0;j<3;j++){double x=c.b[960+j]-rec.pos[j];d2+=x*x;}
  if(d2<=25&&(!latest||c.order631>=latest->order631))latest=&c;
 }
 return latest;
}
inline bool validPrevious102(){
 const auto& p=previous102.ship;
 return p.valid&&p.session==startTick&&p.support==33&&p.frame+1==frame&&previous102.camera.frame==p.frame;
}
inline void request100(const ShipRecord& rec){
 auto& st=edpt_compositor74::state;
 if(!st.armed||cockpit194.size()!=33||std::abs(rec.scale-1)>.001)return;
 if(session102!=startTick){session102=startTick;}
 if(!st.identified){
  first102=rec;frame102=frame;
  st.earlyCamera=find102(rec)!=nullptr;
  st.identified=true;
  if(!st.earlyCamera&&!validPrevious102())++st.deferredProof;
 }
}
inline void resolve102(){
 auto& st=edpt_compositor74::state;
 if(!st.armed||!st.identified||st.requested)return;
 std::lock_guard<std::mutex> l(guard);
 if(!enabled||frame!=frame102||session102!=startTick)return;
 auto& rec=first102;
 auto latest=find102(rec);
 double dark[3]={};
 auto fail=[&](){
  if(validPrevious102()){
   ++st.priorPose;
   st.submit(&previous102,lightLiveDir,lightLiveFrame&&frame-lightLiveFrame<=2?lightLiveRGB:dark);
  }else{++st.poseFailed;st.requested=true;st.decide101(false);}
 };
 if(!latest){fail();return;}
 if(!st.earlyCamera)++st.latePose;
 ScenePacket pair{};auto& p=pair.ship;
 std::memcpy(p.magic,"EDPTSHIP",8);p.version=1;p.size=112;p.frame=frame;p.session=startTick;
 p.pid=GetCurrentProcessId();p.valid=1;p.support=33;p.scale=rec.scale;
 double norm=0;
 for(int j=0;j<3;j++)p.position[j]=rec.pos[j];
 for(int j=0;j<4;j++){double q=rec.q[j]*.000030518509447574615-1;p.quaternion[j]=q;norm+=q*q;}
 if(norm<.98||norm>1.02){fail();return;}
 for(auto& q:p.quaternion)q/=std::sqrt(norm);
 auto old=pairedCamera;
 if(!publish(latest->b,frame,nullptr,5360,0,true)){fail();return;}
 pair.camera=pairedCamera;pairedCamera=old;
 double black[3]={};st.submit(&pair,lightLiveDir,lightLiveFrame&&frame-lightLiveFrame<=2?lightLiveRGB:black);
}
inline bool suppress100(ID3D11DeviceContext* dc,UINT count,UINT instances,UINT start,INT base){
 auto& st=edpt_compositor74::state;
 if(!st.armed||instances!=1||st.ctx.Get()!=dc)return false;
 // Match the exact bound buffers independently of camera/instance decoding.
 // This includes depth, material and live panel passes.
 if(matched100){++st.skipped;return true;}
 // The six depth passes and the MRT pass use different vertex shaders.
 if(st.skipped && !st.surface.tracking && !st.surface.queued && !st.requested){
   ComPtr<ID3D11PixelShader> shader;dc->PSGetShader(&shader,nullptr,nullptr);
   UINT64 hash=0;UINT size=sizeof(hash);
   if(shader)shader->GetPrivateData(kEdpeShaderHashGuid,&size,&hash);
   st.surface.material(st.dev.Get(),dc,st.deferred.Get(),hash);
  }
 return false;
}
#include "pass107.h"
inline void identity_draw(ID3D11DeviceContext* ctx,UINT count,UINT instances,UINT start,INT base,UINT first) noexcept {try{
    matched100=false;
    if(!cpuActive.load(std::memory_order_relaxed))return;
    Hook78 hook78{0};
    std::lock_guard<std::mutex> l(guard);if(!enabled||!identity_sample()||!identityFile)return;
    Perf76 timing76{drawUs76};
    ComPtr<ID3D11VertexShader> vs;ctx->VSGetShader(vs.GetAddressOf(),nullptr,nullptr);uint64_t hash=0;UINT n=sizeof(hash);
    ++diag627Calls;
    const bool hashOK=vs&&SUCCEEDED(vs->GetPrivateData(kEdpeShaderHashGuid,&n,&hash))&&n==sizeof(hash);
    if(hashOK)capture107(ctx,count,instances,start,base,first,hash);
    const bool geometryPass=hashOK&&hash==edpt_geometry::target;
    if(!vs)++diag627NoVS;else if(!hashOK)++diag627NoHash;else if(geometryPass)++diag627Target;else ++diag627Other;
    if(frame%60==0&&hashOK&&(diag627Hashes.size()<256||diag627Hashes.count(hash)))++diag627Hashes[hash];
    const bool materialPass=mat82Total<192 && mat82Frame!=frame && !rigidPrevious.empty(); // V821 separate material passes
    auto& dxr194=edpt_compositor74::state;
    bool check194=dxr194.armed && dxr194.ctx.Get()==ctx && instances==1;
    // Only query extra IA bindings for index counts in the cockpit set.
    if(!geometryPass&&!materialPass){
        if(!check194)return;
        auto& candidates=rigidPrevious.size()==33?rigidPrevious:cockpit194;
        if(std::none_of(candidates.begin(),candidates.end(),[count](const MeshKey& m){return std::get<4>(m)==count;}))return;
    }
    if(geometryPass)++identityDraws;
    if(geometryPass&&identityRows>=4096){++identityDropped;return;}
    ID3D11Buffer* raw[2]{};UINT stride[2]{},off[2]{};ctx->IAGetVertexBuffers(0,2,raw,stride,off);
    ComPtr<ID3D11Buffer> v0,v1,ib;v0.Attach(raw[0]);v1.Attach(raw[1]);DXGI_FORMAT fmt{};UINT io=0;ctx->IAGetIndexBuffer(ib.GetAddressOf(),&fmt,&io);
    D3D11_PRIMITIVE_TOPOLOGY topo{};ctx->IAGetPrimitiveTopology(&topo);
    if(check194 && v1 && ib && stride[1]==40 && fmt==DXGI_FORMAT_R16_UINT && topo==D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST){
        if(keySession194!=startTick){keySession194=startTick;cockpit194.clear();}
        MeshKey key{uintptr_t(v1.Get()),uintptr_t(ib.Get()),off[1],io,count,start,base};
        if(rigidPrevious.size()==33 && std::find(rigidPrevious.begin(),rigidPrevious.end(),key)!=rigidPrevious.end() && cockpit194!=rigidPrevious)
            cockpit194=rigidPrevious;
        matched100=std::find(cockpit194.begin(),cockpit194.end(),key)!=cockpit194.end();
    }
    if(materialPass&&v1&&ib&&stride[1]==40&&fmt==DXGI_FORMAT_R16_UINT&&topo==D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST){
        MeshKey m{reinterpret_cast<uintptr_t>(v1.Get()),reinterpret_cast<uintptr_t>(ib.Get()),off[1],io,count,start,base};if(std::find(rigidPrevious.begin(),rigidPrevious.end(),m)!=rigidPrevious.end())mat82_capture(ctx,m);
    }
    if(!geometryPass)return;
    if(identityRows>=4096){++identityDropped;return;}
    if(!v0||!v1||!ib||stride[0]!=8||stride[1]!=40||fmt!=DXGI_FORMAT_R16_UINT||topo!=D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST)return;
    const MeshKey mesh79{reinterpret_cast<uintptr_t>(v1.Get()),reinterpret_cast<uintptr_t>(ib.Get()),off[1],io,count,start,base};
    const bool knownMesh710=matched100||std::find(rigidPrevious.begin(),rigidPrevious.end(),mesh79)!=rigidPrevious.end();
    if(!vbFull79 && !knownMesh710){++drawSkipped710;return;}
    ComPtr<ID3D11ShaderResourceView> view;ctx->VSGetShaderResources(33,1,view.GetAddressOf());if(!view)return;
    D3D11_SHADER_RESOURCE_VIEW_DESC vd{};view->GetDesc(&vd);if(vd.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER)return;
    ComPtr<ID3D11Resource> res,v0res;view->GetResource(res.GetAddressOf());if(!res||FAILED(v0.As(&v0res)))return;
    if(knownMesh710)vbSeen79.emplace(v0res.Get(),v0res);
    auto it=identityVB.find(v0res.Get());
    const SyncCB* bound=sync_bound(ctx);
    const auto ri=shipIndex76.find(reinterpret_cast<uintptr_t>(res.Get()));
    for(UINT i=0;i<instances;++i){if(identityRows>=4096){++identityDropped;break;}++identityRows;
        uint64_t pos=uint64_t(off[0])+8ull*(uint64_t(first)+i);UINT idx=0;const ShipRecord* rec=nullptr;const char* status="vb0_missing";
        if(it!=identityVB.end()&&pos+8<=it->second.bytes.size()){
            std::memcpy(&idx,it->second.bytes.data()+size_t(pos),4);status="index_outside_view";
            if(idx<vd.Buffer.NumElements && uint64_t(idx)+vd.Buffer.FirstElement<=0xffffffffull){status="model_missing";
                UINT absolute=idx+vd.Buffer.FirstElement;
                ++lookup76;
                if(ri!=shipIndex76.end()){if(absolute<ri->second.size()&&ri->second[absolute]){rec=&shipRecords[ri->second[absolute]-1];status="matched";++hit76;}}}
        }
        if(!rec)++identityMiss;
        if(rec&&knownMesh710&&instances==1)request100(*rec);
        if(rec){RigidKey k{rec->scale,rec->q[0],rec->q[1],rec->q[2],rec->q[3],rec->pos[0],rec->pos[1],rec->pos[2]};MeshKey m{reinterpret_cast<uintptr_t>(v1.Get()),reinterpret_cast<uintptr_t>(ib.Get()),off[1],io,count,start,base};modelOrder631.emplace(k,rec->order631);if(bound){if(syncGroup.find(k)==syncGroup.end())syncGroup.emplace(k,*bound);}auto& v=rigidGroups[k];if(std::find(v.begin(),v.end(),m)==v.end())v.push_back(m);extraction_queue(ctx,m,v1.Get(),ib.Get());}
        if(it==identityVB.end())break; // one diagnostic row for unresolved draw
    }
}catch(...) {}}
inline void ship_open(){
    shipRecords.clear();shipIndex76.clear();shipUploads=shipScanned=shipDropped=shipValid=shipCameraFrame=0;
    wchar_t path[32768]{};DWORD n=GetModuleFileNameW(nullptr,path,32768);if(!n||n>=32768)return;
    auto* slash=std::wcsrchr(path,L'\\');if(!slash)return;
    const wchar_t name[]=L"edpt_ship_v51_census.csv";
    if(size_t(slash-path)+1+sizeof(name)/sizeof(wchar_t)>32768)return;
    std::memcpy(slash+1,name,sizeof(name));if(((shipFile=_wfsopen(path,L"a+",_SH_DENYNO))==nullptr))return;
    std::fseek(shipFile,0,SEEK_END);
    if(std::ftell(shipFile)==0)std::fputs("session,frame,kind,uploads,scanned,valid,dropped,resource,index,skin,scale,qx,qy,qz,qw,px,py,pz,cx,cy,cz,lead_x,lead_y,lead_z,dist,lead_dist,r00,r01,r02,r10,r11,r12,r20,r21,r22\n",shipFile);
}
inline void ship_scan(ID3D11Resource* res,const void* data,UINT bytes){
    Perf76 timing76{modelUs76};
    ++shipUploads;const auto order631=++uploadOrder631;const auto* raw=static_cast<const unsigned char*>(data);
    const bool stream=streaming169(raw);if(stream)_mm_mfence();
    for(UINT i=0;i<bytes/336;++i){
        if(shipScanned>=65536){shipDropped+=bytes/336-i;break;}++shipScanned;
        ShipRecord r{};r.order631=order631;r.resource=reinterpret_cast<uintptr_t>(res);r.index=i;
        const auto* b=raw+size_t(i)*336;
        alignas(16) unsigned char cached[32];
        if(stream){
            _mm_store_si128((__m128i*)cached,load169(b));
            _mm_store_si128((__m128i*)(cached+16),load169(b+16));
            b=cached;
        }
        std::memcpy(&r.skin,b,4);std::memcpy(&r.scale,b+4,4);std::memcpy(r.q,b+8,8);std::memcpy(r.pos,b+16,12);
        if(r.skin||!std::isfinite(r.scale)||r.scale<=0||r.scale>10000)continue;
        double norm=0;for(auto q:r.q){double x=double(q)*0.000030518509447574615-1.;norm+=x*x;}
        if(std::abs(norm-1)>0.01)continue;
        bool ok=true;for(float x:r.pos)if(!std::isfinite(x))ok=false;if(!ok)continue;
        ++shipValid;shipRecords.push_back(r);auto& slots=shipIndex76[r.resource];if(slots.size()<=r.index)slots.resize(size_t(r.index)+1,0);slots[r.index]=shipRecords.size();
    }
    if(stream)_mm_mfence();
}
inline double ship_dist(const ShipRecord& r,const double* p){double d=0;for(int i=0;i<3;++i){double x=double(r.pos[i])-p[i];d+=x*x;}return std::sqrt(d);}
inline void ship_finish(){
    if(shipFile){
        std::fprintf(shipFile,"%llu,%llu,summary,%llu,%llu,%llu,%llu\n",(unsigned long long)startTick,(unsigned long long)frame,(unsigned long long)shipUploads,(unsigned long long)shipScanned,(unsigned long long)shipValid,(unsigned long long)shipDropped);
        if(GetEnvironmentVariableW(L"EDPT_LEGACY_SHIP_CENSUS",nullptr,0)>0 && frame%12==0 && shipCameraFrame==frame && shipCameraFrame){
            // Sort by distance to either camera epoch; keep nearest 64 unique record keys.
            auto distance=[](const ShipRecord& r){return (std::min)(ship_dist(r,shipCamera),ship_dist(r,shipLead));};
            std::stable_sort(shipRecords.begin(),shipRecords.end(),[&](const ShipRecord& a,const ShipRecord& b){return distance(a)<distance(b);});
            std::vector<std::pair<uintptr_t,UINT>> seen;
            for(const auto& r:shipRecords){if(seen.size()>=64||distance(r)>150)break;
                auto k=std::make_pair(r.resource,r.index);if(std::find(seen.begin(),seen.end(),k)!=seen.end())continue;seen.push_back(k);
                std::fprintf(shipFile,"%llu,%llu,candidate,%llu,%llu,%llu,%llu,%llu,%u,%u,%.9g,%u,%u,%u,%u",(unsigned long long)startTick,(unsigned long long)frame,(unsigned long long)shipUploads,(unsigned long long)shipScanned,(unsigned long long)shipValid,(unsigned long long)shipDropped,(unsigned long long)r.resource,r.index,r.skin,double(r.scale),unsigned(r.q[0]),unsigned(r.q[1]),unsigned(r.q[2]),unsigned(r.q[3]));
                for(float x:r.pos)std::fprintf(shipFile,",%.9g",double(x));for(double x:shipCamera)std::fprintf(shipFile,",%.9g",x);for(double x:shipLead)std::fprintf(shipFile,",%.9g",x);
                std::fprintf(shipFile,",%.9g,%.9g",ship_dist(r,shipCamera),ship_dist(r,shipLead));for(double x:shipRotation)std::fprintf(shipFile,",%.9g",x);std::fputc('\n',shipFile);
            }
        }
    }
    shipRecords.clear();shipIndex76.clear();shipUploads=shipScanned=shipValid=shipDropped=0;
}

inline bool publish(const float* b,uint64_t f,ID3D11Resource* res,UINT bytes,UINT off,bool pairedOnly=false){
    Packet p{};std::memcpy(p.magic,"EDPTCAM1",8);p.version=1;p.size=sizeof(p);p.frame=f;p.flags=2;p.pid=GetCurrentProcessId();
    // Fixed reference origin: diagnostic only, not a live geometry anchor.
    const double origin[]={-10.248730659484863,5.5752105712890625,-72.46820831298828};
    double R[3][3]{};for(int i=0;i<3;++i){p.origin[i]=origin[i];p.pos[i]=double(b[240*4+i])-origin[i];for(int j=0;j<3;++j)R[i][j]=b[(232+i)*4+j];}
    for(int i=0;i<3;++i){if(!std::isfinite(p.pos[i])){++diag.badPosition;return false;}for(int j=0;j<3;++j){double dot=0;for(int k=0;k<3;++k)dot+=R[k][i]*R[k][j];if(!std::isfinite(dot)||std::abs(dot-(i==j?1.:0.))>0.002){++diag.badRotation;return false;}}}
    double sx=2./b[236*4],sy=-2./b[237*4+1],n=1./b[239*4+2];
    if(!std::isfinite(sx)||!std::isfinite(sy)||!std::isfinite(n)||sx<=0||sy<=0||n<=0||n>1){++diag.badProjection;return false;}
    if(std::abs(b[236*4+3]+b[236*4]/2)>0.001||std::abs(b[237*4+3]+b[237*4+1]/2)>0.001){++diag.badCenter;return false;}
    // Adaptive cockpit FOV; retain aspect and near-plane checks.
    if(!main_profile(sx,sy,n)){const double fov=2*std::atan(1/sy)*180/3.141592653589793, aspect=sy/sx;
        if(!rejected){rejectFovMin=rejectFovMax=fov;rejectAspectMin=rejectAspectMax=aspect;rejectNearMin=rejectNearMax=n;}
        else {if(fov<rejectFovMin)rejectFovMin=fov;if(fov>rejectFovMax)rejectFovMax=fov;if(aspect<rejectAspectMin)rejectAspectMin=aspect;if(aspect>rejectAspectMax)rejectAspectMax=aspect;if(n<rejectNearMin)rejectNearMin=n;if(n>rejectNearMax)rejectNearMax=n;}
        ++rejected;return false;}
    if(!pairedOnly && f<=publishedFrame){++diag.stale;return false;}
    for(int i=0;i<3;++i)for(int j=0;j<3;++j){p.view[i*4+j]=R[i][j];p.view[12+j]-=p.pos[i]*R[i][j];}p.view[15]=1;
    p.projection[0]=sx;p.projection[5]=sy;p.projection[11]=1;p.projection[14]=n;
    for(int i=0;i<4;++i)for(int j=0;j<4;++j)for(int k=0;k<4;++k)p.vp[i*4+j]+=p.view[i*4+k]*p.projection[k*4+j];
    for(int i=0;i<3;++i){p.inverse[i]=R[i][0]/sx;p.inverse[4+i]=R[i][1]/sy;p.inverse[8+i]=p.pos[i]/n;p.inverse[12+i]=R[i][2];}p.inverse[11]=1/n;
    if(pairedOnly){p.seq=++seq;pairedCamera=p;light_live_capture(b,f);return true;}
    if(!channel()){++diag.channelError;return false;}DWORD w=WaitForSingleObject(mutex,0);if(w!=WAIT_OBJECT_0&&w!=WAIT_ABANDONED){++busy;return false;}p.seq=++seq;std::memcpy(shared,&p,sizeof(p));ReleaseMutex(mutex);pairedCamera=p;light_live_capture(b,f);publishedFrame=f;++accepted;lastPublishTick=GetTickCount64();origin_record(b,f,res,bytes,off);tracker_record(b,f);shipCameraFrame=f;for(int i=0;i<3;++i){shipCamera[i]=b[240*4+i];shipLead[i]=b[274*4+i];for(int j=0;j<3;++j)shipRotation[i*3+j]=R[i][j];}return true;
}
// CPU upload observation; no GPU copies, no shader dependency.

struct Upload { ID3D11DeviceContext* ctx; const void* data; UINT bytes; bool model; bool vertex; };
inline std::unordered_map<ID3D11Resource*,Upload> uploads;

inline UINT cb_size(ID3D11Resource* r) noexcept {
    if(!r)return 0; D3D11_RESOURCE_DIMENSION dim{};r->GetType(&dim);if(dim!=D3D11_RESOURCE_DIMENSION_BUFFER)return 0;
    ComPtr<ID3D11Buffer> b;if(FAILED(r->QueryInterface(IID_PPV_ARGS(b.GetAddressOf()))))return 0;
    D3D11_BUFFER_DESC d{};b->GetDesc(&d);return (d.BindFlags&D3D11_BIND_CONSTANT_BUFFER)&&d.ByteWidth>=5360&&d.ByteWidth<=1048576?d.ByteWidth:0;
}
inline UINT model_size(ID3D11Resource* r) noexcept {
    if(!r)return 0;D3D11_RESOURCE_DIMENSION dim{};r->GetType(&dim);if(dim!=D3D11_RESOURCE_DIMENSION_BUFFER)return 0;
    ComPtr<ID3D11Buffer> b;if(FAILED(r->QueryInterface(IID_PPV_ARGS(b.GetAddressOf()))))return 0;
    D3D11_BUFFER_DESC d{};b->GetDesc(&d);return (d.BindFlags&D3D11_BIND_SHADER_RESOURCE)&&(d.MiscFlags&D3D11_RESOURCE_MISC_BUFFER_STRUCTURED)&&d.StructureByteStride==336&&d.ByteWidth<=32u*1024*1024&&d.ByteWidth%336==0?d.ByteWidth:0;
}
inline UINT identity_vb_size(ID3D11Resource* r) noexcept {
    if(!r)return 0;D3D11_RESOURCE_DIMENSION dim{};r->GetType(&dim);if(dim!=D3D11_RESOURCE_DIMENSION_BUFFER)return 0;
    ComPtr<ID3D11Buffer> b;if(FAILED(r->QueryInterface(IID_PPV_ARGS(b.GetAddressOf()))))return 0;
    D3D11_BUFFER_DESC d{};b->GetDesc(&d);return (d.BindFlags&D3D11_BIND_VERTEX_BUFFER)&&d.ByteWidth<=4u*1024*1024?d.ByteWidth:0;
}
inline UINT classify78(ID3D11Resource* r,bool& model,bool& vertex) noexcept {
    model=vertex=false;if(!r)return 0;D3D11_RESOURCE_DIMENSION dim{};r->GetType(&dim);if(dim!=D3D11_RESOURCE_DIMENSION_BUFFER)return 0;
    ComPtr<ID3D11Buffer> b;if(FAILED(r->QueryInterface(IID_PPV_ARGS(b.GetAddressOf()))))return 0;
    D3D11_BUFFER_DESC d{};b->GetDesc(&d);
    if((d.BindFlags&D3D11_BIND_CONSTANT_BUFFER)&&d.ByteWidth<=1048576)return d.ByteWidth;
    if((d.BindFlags&D3D11_BIND_SHADER_RESOURCE)&&(d.MiscFlags&D3D11_RESOURCE_MISC_BUFFER_STRUCTURED)&&d.StructureByteStride==336&&d.ByteWidth<=32u*1024*1024&&d.ByteWidth%336==0){model=true;return d.ByteWidth;}
    if((d.BindFlags&D3D11_BIND_VERTEX_BUFFER)&&d.ByteWidth<=4u*1024*1024){vertex=true;return d.ByteWidth;}return 0;
}
inline bool scan_upload(ID3D11Resource* res,const void* data,UINT bytes) {
    if(!data||bytes<5360||!frame)return false;
    Perf76 timing76{scanUs76};
    for(auto it=syncCB.begin();it!=syncCB.end();){if(it->first.first==reinterpret_cast<uintptr_t>(res))it=syncCB.erase(it);else ++it;}
    ++sync629[7];const auto order631=++uploadOrder631;bool sent=false;
    const auto* raw=static_cast<const unsigned char*>(data);
    // Search float4-aligned windows, including D3D11.1 suballocated CBs.
    for(UINT off=0;off<=bytes-5360;off+=16){
        ++cpuWindows;float uv[16];std::memcpy(uv,raw+off+236*16,sizeof(uv));
        if(!std::isfinite(uv[0])||!std::isfinite(uv[5])||!std::isfinite(uv[14])||uv[0]<=0||uv[5]>=0||uv[14]<=0)continue;
        if(std::abs(uv[10])>0.001f||std::abs(uv[11]-1)>0.001f||std::abs(uv[15])>0.001f||std::abs(uv[3]+uv[0]/2)>0.001f||std::abs(uv[7]+uv[5]/2)>0.001f)continue;
        float b[1340];std::memcpy(b,raw+off,sizeof(b));
        if(std::abs(b[235*4])>0.001f||std::abs(b[235*4+1])>0.001f||std::abs(b[235*4+2])>0.001f||std::abs(b[235*4+3]-1)>0.001f)continue;
        bool consistent=true;for(int i=0;i<3;++i)if(!std::isfinite(b[240*4+i])||!std::isfinite(b[(232+i)*4+3])||std::abs(b[240*4+i]-b[(232+i)*4+3])>0.05f+std::abs(b[240*4+i])*0.000002f)consistent=false;
        if(!consistent)continue;++cpuSignatures;
        census_record(res,bytes,off,b);
        if(main_profile(2./b[944],-2./b[949],1./b[958]) && syncCB.size()<1024){++sync629[8];auto& c=syncCB[{reinterpret_cast<uintptr_t>(res),off}];c.frame=frame;c.order631=order631;c.owner=res;std::memcpy(c.b,b,sizeof(b));if(candidates631.size()<128)candidates631.push_back(c);}
        if(publishedFrame<frame && publish(b,frame,res,bytes,off))sent=true;
    }return sent;
}
// Runs at function exit, after EDPE has selected its effective mapped pointer.
struct MapExit {
    ID3D11DeviceContext* ctx; ID3D11Resource* res; UINT sub; D3D11_MAP type; D3D11_MAPPED_SUBRESOURCE* mapped; HRESULT hr;
    ~MapExit() noexcept {try{
        if(!cpuActive.load(std::memory_order_relaxed)||FAILED(hr)||sub||type!=D3D11_MAP_WRITE_DISCARD||!mapped||!mapped->pData)return;
        Hook78 hook78{1};bool model=false,vertex=false;UINT bytes=classify78(res,model,vertex);if(!bytes)return;std::lock_guard<std::mutex> l(guard);if(!enabled|| (vertex&&!identity_sample()))return;
        if(!model&&!vertex)++cpuMaps;uploads[res]={ctx,mapped->pData,bytes,model,vertex};
    }catch(...) {}}
};
inline void cpu_unmap(ID3D11DeviceContext* ctx,ID3D11Resource* res,UINT sub) noexcept {try{
    if(extractionInternal||!cpuActive.load(std::memory_order_relaxed)||sub)return;Hook78 hook78{2};std::lock_guard<std::mutex> l(guard);
    auto it=uploads.find(res);if(it==uploads.end()||it->second.ctx!=ctx)return;auto u=it->second;uploads.erase(it);if(u.vertex){if(enabled)identity_store(res,u.data,u.bytes);return;}if(u.model){if(enabled)ship_scan(res,u.data,u.bytes);return;}++cpuUnmaps;
    if(enabled)light_upload(res,u.data,u.bytes);
    if(enabled&&scan_upload(res,u.data,u.bytes))++cpuMapPublished;
}catch(...) {}}
inline void cpu_update(ID3D11DeviceContext*,ID3D11Resource* res,UINT sub,const D3D11_BOX* box,const void* data) noexcept {try{
    if(!cpuActive.load(std::memory_order_relaxed)||sub||!data)return;
    Hook78 hook78{3};
    if(box){std::lock_guard<std::mutex> l(guard);for(auto it=syncCB.begin();it!=syncCB.end();){if(it->first.first==reinterpret_cast<uintptr_t>(res))it=syncCB.erase(it);else ++it;}return;}bool model=false,vertex=false;UINT bytes=classify78(res,model,vertex);if(!bytes)return;
    std::lock_guard<std::mutex> l(guard);if(!enabled)return;if(vertex){identity_store(res,data,bytes);return;}if(model){ship_scan(res,data,bytes);return;}++cpuUpdates;light_upload(res,data,bytes);if(scan_upload(res,data,bytes))++cpuUpdatePublished;
}catch(...) {}}
inline void draw(ID3D11DeviceContext*) noexcept {} // research-only hook
inline void present_v632(IDXGISwapChain* chain,uint64_t f,UINT flags) noexcept {try{if(!chain||(flags&DXGI_PRESENT_TEST))return;DXGI_SWAP_CHAIN_DESC d{};if(FAILED(chain->GetDesc(&d))||d.OutputWindow!=GetForegroundWindow())return;std::lock_guard<std::mutex> l(guard);if(enabled && f!=frame){const auto present78=std::chrono::steady_clock::now();em_poll();local_poll();extraction_poll();texture_poll();identity_finish();const auto finish77=std::chrono::steady_clock::now();ship_finish();if(identityFile)std::fprintf(identityFile,"%llu,%llu,finish77,%.3f\n",(unsigned long long)startTick,(unsigned long long)frame,std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-finish77).count());if(identityFile){std::fprintf(identityFile,"%llu,%llu,hook78",(unsigned long long)startTick,(unsigned long long)frame);for(unsigned i=0;i<4;++i){auto ns=hookNs78[i].exchange(0,std::memory_order_relaxed);auto calls=hookCalls78[i].exchange(0,std::memory_order_relaxed);std::fprintf(identityFile,",%.3f,%llu",double(ns)/1000.,(unsigned long long)calls);}std::fprintf(identityFile,",%.3f,%llu,%.3f\n",vbUs78,(unsigned long long)vbBytes78,std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-present78).count());}vbUs78=0;vbBytes78=0;}bool pressed=(GetAsyncKeyState(VK_F10)&0x8000)!=0;if(pressed&&!key){enabled=!enabled;if(enabled){uploads.clear();cpuMaps=cpuUnmaps=cpuUpdates=cpuWindows=cpuSignatures=cpuMapPublished=cpuUpdatePublished=0;lookup76=hit76=0;drawUs76=scanUs76=modelUs76=0;for(unsigned i=0;i<4;++i){hookNs78[i].store(0,std::memory_order_relaxed);hookCalls78[i].store(0,std::memory_order_relaxed);}vbUs78=0;vbBytes78=0;start_log();light_reset();localDir.clear();lightLiveFrame=0;emissionClockFrame=~uint64_t(0);ship_open();rigid_close();for(auto& v:sync629)v=0;pairedCamera={};extraction_reset();discovery_reset();identity_reset();identity_open();mat821_start();cpuActive.store(true,std::memory_order_relaxed);}if(!enabled){mat821_status();cpuActive.store(false,std::memory_order_relaxed);local_event("stop",f);local_reset();uploads.clear();log_stats("stop");if(identityFile){material_stats();std::fprintf(identityFile,"%llu,%llu,discovery_final,%llu,%llu,%llu\n",(unsigned long long)startTick,(unsigned long long)frame,(unsigned long long)discoveryNew,(unsigned long long)discoveryHits,(unsigned long long)discoveryDropped);std::fclose(identityFile);identityFile=nullptr;}extraction_reset();discovery_reset();rigid_close();identity_reset();if(shipFile){std::fclose(shipFile);shipFile=nullptr;}shipRecords.clear();shipIndex76.clear();if(trackerFile){std::fclose(trackerFile);trackerFile=nullptr;}if(originFile){std::fclose(originFile);originFile=nullptr;}if(censusFile){std::fclose(censusFile);censusFile=nullptr;}if(logFile){std::fclose(logFile);logFile=nullptr;}char msg[256];std::snprintf(msg,sizeof(msg),"EDPT V5.1 accepted=%llu profile_rejected=%llu invalid=%llu mutex_busy=%llu\n",(unsigned long long)accepted,(unsigned long long)rejected,(unsigned long long)invalid,(unsigned long long)busy);OutputDebugStringA(msg);reset_slots();owner.Reset();close_channel();}OutputDebugStringA(enabled?"EDPT live camera enabled\n":"EDPT live camera disabled\n");}key=pressed;frame=f;if(enabled){if(frame%120==0)mat821_status();++diag.presents;if(GetTickCount64()-lastLog>=1000){local_event("tick",f);log_stats("tick");}}}catch(...) {}}
inline void present(IDXGISwapChain* chain,uint64_t f,UINT flags) noexcept {present_v632(chain,f,flags);edpt_compositor74::present(chain,flags);}
}
