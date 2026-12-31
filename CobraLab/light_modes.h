#pragma once
namespace feed {
struct LightModes {
 bool reduced=true, ambient=true;
 bool f8=false,f10=false;
 void update(bool ctrl,bool down8,bool down10,bool focused){
  if(ctrl&&focused){
   if(down8&&!f8)reduced=!reduced;
   if(down10&&!f10)ambient=!ambient;
  }
  f8=down8;f10=down10;
 }
 unsigned bits() const {return (reduced?16u:0u)|(ambient?32u:0u);}
};
}
