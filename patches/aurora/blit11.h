#ifndef EASYRPG_AURORA_BLIT11_H
#define EASYRPG_AURORA_BLIT11_H

#include <stdint.h>

#define BLIT11_CODE      0x25100000u
#define BLIT11_CODE_MAX  0x00080000u
#define BLIT11_PARAMS    0x25180000u

/* Shared ARM9/ARM11 parameter block. Keep every field 32-bit and in this
 * exact order: the worker is built by a separate ARM11 compiler invocation. */
typedef struct AuroraBlitParams {
    uint32_t src_top;
    uint32_t src_bottom;
    uint32_t dst_top;
    uint32_t dst_bottom;
    uint32_t top_x_map;
    uint32_t top_y_map;
    uint32_t src_pitch;
    uint32_t bottom_pitch;
    uint32_t draw_w;
    uint32_t draw_h;
    uint32_t left;
    uint32_t top;
} AuroraBlitParams;

#endif
