#pragma once
#include <windows.h>
#include <cstring>
// One record from the preceding request to this request. No extra GPU fences.
namespace timing190 {
enum Stamp { Previous, Current, Wake, ReturnQueued, HudStart, Composite, PresentIn,
 PresentOut, Tail, Capture, Packed, TinyIn, TinyOut, MapIn, MapOut, CopyIn, CopyOut,
 LightsIn, LightsOut, HudOut, Sent, WaitIn, WaitOut, Presents, LastSent, Count };
struct Trace {
 unsigned long long q[Count]{};
 void mark(Stamp i){LARGE_INTEGER t;QueryPerformanceCounter(&t);q[i]=t.QuadPart;}
 void publish(void* dst,unsigned long long token){
  q[Current]=token;mark(Sent);
  if(dst)std::memcpy(dst,q,sizeof q);
  auto last=q[Sent];std::memset(q,0,sizeof q);q[Previous]=token;q[LastSent]=last;
 }
};
inline thread_local Trace trace;
inline void stamp(Stamp i){trace.mark(i);}
inline void presentBegin(){
 if(trace.q[Previous] && !trace.q[Presents]++)stamp(PresentIn);
}
inline void presentEnd(){if(trace.q[Presents]==1)stamp(PresentOut);}
}
