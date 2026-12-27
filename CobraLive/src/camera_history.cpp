#include "temporal_math.h"
// Keep the copy in a separate non-LTCG unit. Address both objects via
// arguments, including the second 16-byte chunk at the old crash site.
void saveCameraHistory(edpe::CameraProjection& dst,const edpe::CameraProjection& src) noexcept {
    dst=src;
}
