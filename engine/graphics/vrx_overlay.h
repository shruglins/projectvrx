#ifndef VRX_GRAPHICS_VRX_OVERLAY_H
#define VRX_GRAPHICS_VRX_OVERLAY_H

/* 2D overlay primitives (D-S3-33): text and filled rectangles written
 * straight into the RGB888 internal framebuffer AFTER vrx_render_frame.
 * Shared by the HUD (S3c) and the debug telemetry view (S3d).
 *
 * Portable: no SDL, no heap, no I/O, integer-only. Everything is clipped
 * to the VRX_RENDER_WIDTH x VRX_RENDER_HEIGHT grid, so off-screen
 * coordinates are safe. */

#include <stdint.h>

#include "graphics/vrx_font.h"
#include "graphics/vrx_render.h"

typedef struct vrx_rgb {
    uint8_t r, g, b;
} vrx_rgb;

/* Fixed-width cell: 5x7 glyph plus one blank column and row. */
#define VRX_OVERLAY_CELL_W VRX_FONT_CELL_W
#define VRX_OVERLAY_CELL_H VRX_FONT_CELL_H

/* Pixel width of `text` at an integer scale (one line, no wrapping). */
int vrx_overlay_text_width(const char *text, int scale);

/* Draw one line of text with its top-left corner at (x, y). Lowercase is
 * drawn as uppercase; characters outside 0x20..0x5F are drawn as '?'.
 * scale < 1 is treated as 1. Only glyph pixels are written. */
void vrx_overlay_text(uint8_t *framebuffer_rgb, int x, int y, int scale,
                      vrx_rgb color, const char *text);

/* Fill a w x h rectangle with its top-left corner at (x, y). */
void vrx_overlay_rect(uint8_t *framebuffer_rgb, int x, int y, int w, int h,
                      vrx_rgb color);

#endif /* VRX_GRAPHICS_VRX_OVERLAY_H */
