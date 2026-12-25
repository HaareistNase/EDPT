#pragma once
#include <cstring>
#include "../src/return167.h"
#include "../src/timing190.h"
namespace sync100 {
constexpr unsigned imageBytes=3840*2160*4;
struct Exchange {
 unsigned long long request,response,applied;
 unsigned status,skipped;
 unsigned char packet[712];
 double light[6];
 Return167 frame;
 unsigned world; unsigned char surface[3840*2160*28]; unsigned pid164,handle164; unsigned char volumes[2097152]; unsigned lampSize; unsigned char lighting[8388608]; unsigned hud166[259201]; unsigned mask203;
};
static_assert(offsetof(Exchange,frame)==792 && offsetof(Exchange,mask203)+4==sizeof(Exchange));
template<class Device,class Texture> HRESULT openGrid(Device* dev,Exchange* msg,Texture** ptr){
  HANDLE proc=OpenProcess(PROCESS_DUP_HANDLE,FALSE,msg->pid164);if(!proc)return E_FAIL;
  HANDLE h=nullptr;BOOL ok=DuplicateHandle(proc,ULongToHandle(msg->handle164),GetCurrentProcess(),&h,0,FALSE,DUPLICATE_SAME_ACCESS);
  CloseHandle(proc);if(!ok)return E_FAIL;
  HRESULT hr=dev->OpenSharedResource1(h,IID_PPV_ARGS(ptr));CloseHandle(h);return hr;
}
struct Channel{
 HANDLE map=nullptr,go=nullptr,done=nullptr;
 void* times190=nullptr;
 Exchange* data=nullptr;
 void close(){
  if(times190){UnmapViewOfFile(times190);times190=nullptr;}
  if(data)UnmapViewOfFile(data);
  if(map)CloseHandle(map);
  if(go)CloseHandle(go);
  if(done)CloseHandle(done);
  map=go=done=nullptr;data=nullptr;
 }
 ~Channel(){close();}
 bool open(){
  if(data)return true;
  map=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,L"Local\\Test203.Buffer");
  if(!map)return false;
  go=OpenEventW(EVENT_MODIFY_STATE|SYNCHRONIZE,FALSE,L"Local\\Test203.Request");
  done=OpenEventW(EVENT_MODIFY_STATE|SYNCHRONIZE,FALSE,L"Local\\Test203.Done");
  data=(Exchange*)MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Exchange));
  if(!data||!go||!done){close();return false;}
  if(HANDLE h=OpenFileMappingW(FILE_MAP_WRITE,FALSE,LR"(Local\Test203.Timing190)")){
   times190=MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(timing190::trace.q));CloseHandle(h);
  }
  return true;
 }
 bool submit(const void* packet,const double* d,const double* rgb){
  if(!open())return false;
  LARGE_INTEGER time;QueryPerformanceCounter(&time);
  auto token=static_cast<unsigned long long>(time.QuadPart);
  ResetEvent(done);
  std::memcpy(data->packet,packet,712);
  std::memcpy(data->light,d,24);std::memcpy(data->light+3,rgb,24);
  data->request=token;
  timing190::trace.publish(times190,token);
  SetEvent(go);
  // A late signal from a timed-out request must not reject the next frame.
  ULONGLONG end=GetTickCount64()+5000;
  for(;;){
   auto now=GetTickCount64();
   if(now>=end || WaitForSingleObject(done,DWORD(end-now))!=WAIT_OBJECT_0){close();return false;}
   if(data->response==token){timing190::stamp(timing190::Wake);return data->status==2||data->status==4||data->status==5;}
  }
 }
};
inline Channel channel;
}
