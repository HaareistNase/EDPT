#include "src/map_route.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main(){
 for(int f=-1;f<=12;++f){
  feed::MapRoute r;
  const bool map=feed::mapFocus(f);
  assert(r.native(map,false));
  assert(r.native(map,true)==(f>=6&&f<=8));
  assert(!r.native(false,false));
  assert(r.native(map,true));
  assert(r.native(false,false));
 }
 feed::MapRoute r;
 assert(!r.native(false,true));
 for(int f:{6,7,8,7,6})assert(r.native(feed::mapFocus(f),false));
 assert(!r.native(false,false));
 puts("PASS map routing, manual DX11 and DX12, FSS and map transitions");
}
