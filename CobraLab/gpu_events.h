#pragma once
#include "gpu_router.h"
#include <memory>
namespace feed {
#ifdef COBRA_FEED_EMBED
struct PortalSample {
 UINT spot=0,point=0,control=0,draws=0,unknown=0;
 void observe(ID3D11DeviceContext* c,UINT n,UINT instances) noexcept {
  if((n!=14 && n!=84)||!instances||c->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return;
  ++draws;
  ComPtr<ID3D11PixelShader> ps;
  c->PSGetShader(&ps,nullptr,nullptr);
  Digest p{};UINT bytes=16;
  if(!ps||FAILED(ps->GetPrivateData(kEdpeDxbcDigestGuid,&bytes,p.data()))||bytes!=16){++unknown;return;}
  if(p==digest("81152878c53d1bd6687a5ce8cb5a5db5"))spot+=instances;
  else if(p==digest("b7ba1b05748956cfa8842a3852455a4e"))point+=instances;
  else if(p==digest("0ea9865fc29fb66176a97189ebe940ff"))control+=instances;
 }
};
inline thread_local PortalSample portal;
#endif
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
#ifdef COBRA_FEED_EMBED
  portal.observe(c,n,instances);
#endif
  if(!owns(c))return false;
  bool sent=false;
  try{current->draw(n,instances,[&]{sent=true;original();},first,start,baseVertex);}
  catch(...){current->reject();if(!sent)original();}
  return true;
 }
};
}
