#pragma once
#include <cstdint>
// Exactly 64 bytes at exchange offset 792. No frame pixels cross the CPU channel.
struct Return167 {
 uint32_t pid,texture,fence,version;
 uint64_t ready,consumed,token;
 uint64_t reserved[3];
};
static_assert(sizeof(Return167)==64);
