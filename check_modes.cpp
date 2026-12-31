#include "CobraLive/src/scene_switch.h"
#include "CobraLab/light_modes.h"
#include <cassert>
int main(){
 struct Fake {
  bool start(DXGI_SWAP_CHAIN_DESC* d){
   if(d->Flags)throw 1;
   return feed::sceneSupported(*d);
  }
 };
 for(BOOL windowed:{FALSE,TRUE}){
  feed::MapRoute route;
  DXGI_SWAP_CHAIN_DESC sc{};sc.Windowed=windowed;sc.OutputWindow=reinterpret_cast<HWND>(1);
  sc.BufferDesc.Width=1920;sc.BufferDesc.Height=1080;
  std::unique_ptr<Fake> out;
  assert(!route.native(false,true));
  assert(feed::startScene(out,&sc,route)&&out&&!route.manualDX11);
  assert(route.native(false,true));out.reset();
  for(UINT flags:{0u,1u}){
   sc.Flags=flags;sc.BufferDesc.Width=0;
   assert(!route.native(false,true));
   assert(feed::startScene(out,&sc,route)&&!out&&!route.manualDX11);
   assert(route.native(false,true));
  }
 }

 feed::LightModes m;
 assert(m.bits()==48);
 auto press=[&](bool a,bool b,unsigned expected){
  m.update(true,false,false,true);
  for(int i=0;i<30;i++){
   m.update(true,a,b,true);
   assert(m.bits()==expected);
  }
 };
 press(true,false,32);press(false,true,0);press(true,false,16);press(false,true,48);
 press(true,true,0);press(true,true,48);
 m.update(false,false,false,true);m.update(false,true,true,true);
 assert(m.bits()==48);
 m.update(true,false,false,false);m.update(true,true,true,false);
 m.update(true,true,true,true);assert(m.bits()==48);
}
