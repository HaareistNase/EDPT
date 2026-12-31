#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "src/d3d12_presenter.h"
#include "../CobraLab/gpu_router.h"

// Optional offline entry. The caller owns the runtime through queue drain.
HRESULT edpe::D3D12ProxyPresenter::presentFeed(feed::Runtime& run,UINT interval,UINT flags){
 return DXGI_ERROR_UNSUPPORTED; // Path45 hands off before native Bloom.
}
