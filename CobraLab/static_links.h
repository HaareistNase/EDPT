#pragma once
#include <vector>
namespace feed {
// Each captured triangle owns one link. Only constant words may survive a frame.
// An interrupted capture invalidates the entire previous partition.
struct StaticLinks {
 struct Run { UINT first,count,type; bool operator==(const Run&)const=default; };
 std::vector<Run> previous,current;
 bool committed=false;
 UINT reused=0,dispatches=0;
 void begin(){
  if(committed)previous.swap(current);else previous.clear();
  current.clear();committed=false;reused=dispatches=0;
 }
 void add(UINT first,UINT count,UINT type){
  if(!count)return;
  if(!current.empty()){
   auto& r=current.back();
   if(r.first+r.count==first&&r.type==type){r.count+=count;return;}
  }
  current.push_back({first,count,type});
 }
 template<class Emit> void publish(Emit emit){
  size_t i=0;
  for(const auto& r:current){
   while(i<previous.size()&&previous[i].first<r.first)++i;
   if(i<previous.size()&&previous[i]==r){reused+=r.count;continue;}
   emit(r);++dispatches;
  }
  committed=true;
 }
};
}
