#ifndef VRX_GRAPHICS_VRX_PALETTE_H
#define VRX_GRAPHICS_VRX_PALETTE_H

/* Flat colours of everything drawn in the world (S4-4). One table for every
 * backend: the PC writes them to its framebuffer, the Saturn converts them
 * to RGB555 once. */

#include <stdint.h>

typedef enum vrx_color {
    VRX_COLOR_ROAD = 0, /* + vrx_surface: dry, wet, grass, gravel, kerbs */
    VRX_COLOR_START_LINE = 5,
    VRX_COLOR_CAR,
    VRX_COLOR_TYRE,
    VRX_COLOR_BARRIER_RED,
    VRX_COLOR_BARRIER_WHITE,
    VRX_COLOR_TRUNK,
    VRX_COLOR_LEAF,
    VRX_COLOR_LEAF_DARK,
    VRX_COLOR_GANTRY,
    VRX_COLOR_GANTRY_BEAM,
    VRX_COLOR_SKY,
    VRX_COLOR_GROUND,
    VRX_COLOR_OPPONENT, /* + 0..4: body and nose of opponent 1..5 (S5-1) */
    VRX_COLOR_COUNT = VRX_COLOR_OPPONENT + 5
} vrx_color;

extern const uint8_t vrx_palette[VRX_COLOR_COUNT][3]; /* R, G, B */

#endif /* VRX_GRAPHICS_VRX_PALETTE_H */
