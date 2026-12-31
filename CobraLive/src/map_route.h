#pragma once
namespace feed {
constexpr bool mapFocus(int focus) noexcept {
 return focus==6 || focus==7 || focus==8;
}
struct MapRoute {
 bool manualDX11=true;
 constexpr bool native(bool map,bool toggle) noexcept {
  if(toggle)manualDX11=!manualDX11;
  // Only navigation maps force native presentation. Keep the user's
  // selection independent so closing the map restores the desired route.
  return map || manualDX11;
 }
};
}
