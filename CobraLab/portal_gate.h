#pragma once
namespace feed {
struct PortalGate {
 unsigned hits=0,misses=0;
 bool active=false;
 bool update(unsigned spots,unsigned points){
  if(spots && points){
   misses=0;
   if(hits<3)++hits;
   // A full light batch qualifies immediately. Debounce sparse portal lights.
   if(points>=5 || hits==3)active=true;
  }else{
   hits=0;
   // The point batch often disappears while the spot batch stays visible.
   // Require both to vanish before declaring an exit.
   if(spots||points)misses=0;
   else if(misses<3)++misses;
   if(misses==3)active=false;
  }
  return active;
 }
};
}
