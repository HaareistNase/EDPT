#pragma once
#include "gpu_feed.h"
namespace feed {
// Keep the queue fence for each allocator. No timing queries or readback.
struct FrameTimes {
 static constexpr UINT slots=2;
 struct Slot { UINT64 ready=0; } slot[slots];
 UINT current=0;
};
}
