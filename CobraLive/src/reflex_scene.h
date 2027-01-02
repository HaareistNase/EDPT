#pragma once
#include <cstdio>

namespace feed {
// Published only by scenePresent for the matching verified HDR -> backbuffer chain.
// The observer consumes it synchronously, before returning to Elite.
inline thread_local bool startupSceneReady = false;
inline thread_local bool reflexSceneDepth = false;

struct ReflexPacingSnapshot {
    bool valid, requested, censusDepth, rendererDepth, effectiveDepth;
    bool elite, loadingGuard, paused, loading, occluded, watchdog, proxy;
    bool standDown, vendorSleep;
    int mode, owner;
};
inline thread_local ReflexPacingSnapshot reflexPacing{};

// Ctrl+F11 runs before the current Present, so log the last completed decision.
inline void reportReflexScene(std::FILE* file) noexcept {
    const auto& d = reflexPacing;
    std::fprintf(file,
        "Reflex previousFrame=%d requested=%d effectiveMode=%d censusDepth=%d rendererDepth=%d effectiveDepth=%d "
        "elite=%d loadingGuard=%d paused=%d loading=%d occluded=%d watchdog=%d proxy=%d standDown=%d owner=%d vendorSleep=%d\n",
        d.valid, d.requested, d.mode, d.censusDepth, d.rendererDepth, d.effectiveDepth,
        d.elite, d.loadingGuard, d.paused, d.loading, d.occluded, d.watchdog, d.proxy,
        d.standDown, d.owner, d.vendorSleep);
}
}
