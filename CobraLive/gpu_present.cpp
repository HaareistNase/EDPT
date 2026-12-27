#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "src/d3d12_presenter.h"
#include "../CobraLab/gpu_router.h"

// Optional offline entry. The caller owns the runtime through queue drain.
HRESULT edpe::D3D12ProxyPresenter::presentFeed(feed::Runtime& run,UINT interval,UINT flags){
 std::unique_lock<std::mutex> lock(presentResizeMutex_);
 if(!initialized_||!swapChain_)return DXGI_ERROR_INVALID_CALL;
 if(flags&DXGI_PRESENT_TEST)return swapChain_->Present(interval,flags);
 if(flags&DXGI_PRESENT_DO_NOT_WAIT)return DXGI_ERROR_UNSUPPORTED;
 if(!run.full||!run.queue||run.queue.Get()!=bridge().commandQueue())return E_INVALIDARG;
 try{return run.present(swapChain_.Get(),[]{},interval,flags);}
 catch(const std::invalid_argument&){return E_INVALIDARG;}
 catch(const std::logic_error&){return DXGI_ERROR_INVALID_CALL;}
 catch(...){return E_FAIL;}
}

