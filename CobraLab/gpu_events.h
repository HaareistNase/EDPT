#pragma once
#include "gpu_router.h"
#include <memory>
namespace feed {
bool batchWritesTracked(ID3D11DeviceContext*) noexcept;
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
 static void beforeWrite(ID3D11DeviceContext* c,ID3D11Resource* dst) noexcept{
  if(!owns(c)){TextureWrites::external(dst);return;}
  auto& r=current->r;auto& m=r.tri;
  // Content can change between draws, after geometry, or between frames.
  m.writes.write(dst);
  if(current->state!=Router::geometry)return;
  if(m.flushing||m.jobs.empty()||(dst&&!m.reads.contains(dst)))return;
  try{m.flushBatch(r.c.Get(),r.stream.idSource.Get());}
  catch(...){current->reject();}
 }
 static void bind(ID3D11DeviceContext* c) noexcept{
  if(!owns(c))return;
  auto& m=current->r.tri;
  if(m.batching&&!m.jobs.empty()&&!batchWritesTracked(c)){current->reject();return;}
  if(current->state==Router::waiting)
   m.writes.enable(batchWritesTracked(c)&&current->r.optimizeMaterials());
  try{current->bindings();}catch(...){current->reject();}
 }
 static void unsupported(ID3D11DeviceContext* c) noexcept{
  if(owns(c))current->reject();
 }
 template<class Draw> static bool submit(ID3D11DeviceContext* c,UINT n,UINT instances,UINT first,Draw original,UINT start=0,INT baseVertex=0){
  if(!owns(c))return false;
  if(current->state==Router::geometry){
   auto& m=current->r.tri;
   const bool tracked=batchWritesTracked(c);
   if(m.batching&&!tracked&&!m.jobs.empty())current->reject();
   m.batching=tracked;
   m.writes.enable(tracked&&current->r.optimizeMaterials());
  }
  if(current->effects.recording)current->effects.observe(c,n,instances,UINT(current->state));
  bool sent=false;
  try{current->draw(n,instances,[&]{sent=true;original();},first,start,baseVertex);}
  catch(...){current->reject();if(!sent)original();}
  return true;
 }
};
}
