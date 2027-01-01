#pragma once
#define EDPT_MAX_ROWS 8192
// 3 vertices per triangle, 64 triangles per bit, 128 bits per uint4.
#define EDPT_MASK_VECTORS ((4096 * EDPT_MAX_ROWS + 24575) / 24576)
