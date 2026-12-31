#pragma once
namespace feed {
constexpr bool mapFocus(int focus) noexcept {
 return focus==6 || focus==7 || focus==8;
}
struct MapRoute {
 bool manualDX11=true;
 constexpr bool native(bool map,bool toggle) noexcept {
  if(toggle)manualDX11=!manualDX11;
  (void)map;return manualDX11;
 }
};
}
