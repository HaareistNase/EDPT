#pragma once
#include "gpu_router.h"
#include <memory>
namespace feed {
// One routing scope on the immediate render thread. Other contexts stay untouched.
struct Events {
 inline static thread_local Router* current=nullptr;
 inline static thread_local std::weak_ptr<int> live;
 std::shared_ptr<int> lifetime=std::make_shared<int>(0);
 explicit Events(Router& route){
  if(!live.expired())throw std::logic_error("duplicate render thread");
  live=lifetime;current=&route;
 }
 Events(const Events&)=delete;
 ~Events(){if(live.lock()==lifetime)current=nullptr;}
 static bool owns(ID3D11DeviceContext* c){return !live.expired()&&current&&current->r.c.Get()==c;}
 static void bind(ID3D11DeviceContext* c) noexcept{
  if(!owns(c))return;
  try{current->bindings();}catch(...){current->reject();}
 }
 static void unsupported(ID3D11DeviceContext* c) noexcept{
  if(owns(c))current->reject();
 }
 template<class Draw> static bool submit(ID3D11DeviceContext* c,UINT n,UINT instances,UINT first,Draw original,UINT start=0,INT baseVertex=0){
  if(!owns(c))return false;
  bool sent=false;
  try{current->draw(n,instances,[&]{sent=true;original();},first,start,baseVertex);}
  catch(...){current->reject();if(!sent)original();}
  return true;
 }
};
}
