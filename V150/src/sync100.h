#pragma once
#include <cstring>
namespace sync100 {
constexpr unsigned imageBytes=3840*2160*4;
struct Exchange {
 unsigned long long request,response,applied;
 unsigned status,skipped;
 unsigned char packet[712];
 double light[6];
 unsigned char rgba[imageBytes];
};
static_assert(offsetof(Exchange,rgba)==792);
struct Channel{
 HANDLE map=nullptr,go=nullptr,done=nullptr;
 Exchange* data=nullptr;
 void close(){
  if(data)UnmapViewOfFile(data);
  if(map)CloseHandle(map);
  if(go)CloseHandle(go);
  if(done)CloseHandle(done);
  map=go=done=nullptr;data=nullptr;
 }
 ~Channel(){close();}
 bool open(){
  if(data)return true;
  map=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,L"Local\\EDPT103.Buffer");
  if(!map)return false;
  go=OpenEventW(EVENT_MODIFY_STATE|SYNCHRONIZE,FALSE,L"Local\\EDPT103.Request");
  done=OpenEventW(EVENT_MODIFY_STATE|SYNCHRONIZE,FALSE,L"Local\\EDPT103.Done");
  data=(Exchange*)MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Exchange));
  if(!data||!go||!done){close();return false;}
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
  SetEvent(go);
  // A late signal from a timed-out request must not reject the next frame.
  ULONGLONG end=GetTickCount64()+70;
  for(;;){
   auto now=GetTickCount64();
   if(now>=end || WaitForSingleObject(done,DWORD(end-now))!=WAIT_OBJECT_0){close();return false;}
   if(data->response==token)return data->status==2||data->status==4||data->status==5;
  }
 }
};
inline Channel channel;
}

