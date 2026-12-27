#pragma once
#include <dxgi.h>
namespace feed {
bool scenePresent(IDXGISwapChain* source,UINT interval,UINT flags,HRESULT& result) noexcept;
void sceneStop(const void* source) noexcept;
struct Router;
Router* sceneFixture() noexcept;
}
