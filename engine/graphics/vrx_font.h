#ifndef VRX_GRAPHICS_VRX_FONT_H
#define VRX_GRAPHICS_VRX_FONT_H

/* The 5x7 font of every HUD and overlay (D-S3-33). */

#include <stdint.h>

/* Fixed-width cell: 5x7 glyph plus one blank column and row. */
#define VRX_FONT_CELL_W 6
#define VRX_FONT_CELL_H 8

/* Five columns, left to right, bit 0 = top. Lowercase gives uppercase;
 * characters outside 0x20..0x5F give '?'. */
const uint8_t *vrx_font_glyph(char c);

#endif /* VRX_GRAPHICS_VRX_FONT_H */
