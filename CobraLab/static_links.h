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
   // Sorted, disjoint runs. Only trim previous constant words of the
   // same type at the edges. Always overwrite gaps and unknown interiors.
   while(i<previous.size()&&previous[i].first+previous[i].count<=r.first)++i;
   UINT lo=r.first,hi=r.first+r.count;
   if(i<previous.size()&&previous[i].first<=lo&&previous[i].type==r.type){
    UINT end=previous[i].first+previous[i].count;
    if(end>=hi){reused+=r.count;continue;}
    lo=end;
   }
   while(i+1<previous.size()&&previous[i+1].first<hi)++i;
   if(i<previous.size()&&previous[i].first>lo&&previous[i].first<hi&&
      previous[i].type==r.type&&previous[i].first+previous[i].count>=hi)
    hi=previous[i].first;
   reused+=r.count-(hi-lo);
   emit(Run{lo,hi-lo,r.type});++dispatches;
  }
  committed=true;
 }
};
}
