#include "src/map_route.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main(){
 for(int focus=-1;focus<=16;++focus){
  const bool map=feed::mapFocus(focus);
  assert(map==(focus==6||focus==7||focus==8||focus==9));
  for(bool manual:{false,true})for(bool toggle:{false,true}){
   feed::MapRoute route{manual};
   const bool chosen=manual!=toggle;
   assert(route.native(map,toggle)==(chosen||map));
   assert(route.manualDX11==chosen);
   assert(route.native(map,false)==(chosen||map));
   assert(route.native(false,false)==chosen);
  }
 }
 for(int prev:{0,5,11,12})for(int view:{6,7,8,9}){
  feed::MapRoute r{false};
  for(int f:{prev,view,7,8,6,prev,9,9,prev})
   assert(r.native(feed::mapFocus(f),false)==(f>=6&&f<=9));
 }
 puts("PASS manual selection, services, nested navigation maps, FSS");
}
