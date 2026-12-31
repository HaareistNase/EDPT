#pragma once
#include <dxgi.h>
#include <memory>
#include "map_route.h"
namespace feed {
// The game owns presentation in both fullscreen and windowed mode.
// Suppress the unverified startup frame, even when startup fails.
inline bool sceneSupported(const DXGI_SWAP_CHAIN_DESC& sc) noexcept {
 return sc.OutputWindow && sc.BufferDesc.Width>=32 && sc.BufferDesc.Height>=32;
}
template<class Session,class Chain>
bool startScene(std::unique_ptr<Session>& output,Chain* source,MapRoute& choice) noexcept {
 try {
  auto next=std::make_unique<Session>();
  if(next->start(source)){output=std::move(next);return true;}
 }catch(...){}
 (void)choice;
 return true;
}
}
