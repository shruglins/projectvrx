#ifndef VRX_GRAPHICS_VRX_PALETTE_H
#define VRX_GRAPHICS_VRX_PALETTE_H

/* Flat colours of everything drawn in the world (S4-4). One table for every
 * backend: the PC writes them to its framebuffer, the Saturn converts them
 * to RGB555 once. */

#include <stdint.h>

typedef enum vrx_color {
    VRX_COLOR_ROAD = 0, /* + vrx_surface: dry, wet, grass, gravel, kerbs
                         * (dirt: VRX_COLOR_DIRT, vrx_surface_color) */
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
    /* S5-8: added at the end so every older colour keeps its number. */
    VRX_COLOR_DIRT = VRX_COLOR_OPPONENT + 5, /* dirt road */
    VRX_COLOR_EARTH,                         /* embankment sides */
    VRX_COLOR_CONCRETE,                      /* tunnel walls */
    VRX_COLOR_COUNT
} vrx_color;

/* Road colour of a vrx_surface (S5-8): VRX_COLOR_ROAD + surface for the
 * first five, VRX_COLOR_DIRT for dirt. */
vrx_color vrx_surface_color(unsigned surface);

extern const uint8_t vrx_palette[VRX_COLOR_COUNT][3]; /* R, G, B */

#endif /* VRX_GRAPHICS_VRX_PALETTE_H */
