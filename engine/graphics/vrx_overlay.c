/* 2D overlay primitives (D-S3-33). See vrx_overlay.h. */

#include "graphics/vrx_overlay.h"

#include <stddef.h>

#include "graphics/vrx_font.h"

void vrx_overlay_rect(uint8_t *framebuffer_rgb, int x, int y, int w, int h,
                      vrx_rgb color)
{
    int64_t x1 = (int64_t)x + w;
    int64_t y1 = (int64_t)y + h;
    int px, py;

    if (framebuffer_rgb == NULL) {
        return;
    }
    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    if (x1 > VRX_RENDER_WIDTH) {
        x1 = VRX_RENDER_WIDTH;
    }
    if (y1 > VRX_RENDER_HEIGHT) {
        y1 = VRX_RENDER_HEIGHT;
    }
    for (py = y; py < y1; py++) {
        for (px = x; px < x1; px++) {
            uint8_t *p = &framebuffer_rgb[((size_t)py * VRX_RENDER_WIDTH +
                                           (size_t)px) *
                                          VRX_RENDER_BYTES_PER_PIXEL];
            p[0] = color.r;
            p[1] = color.g;
            p[2] = color.b;
        }
    }
}

int vrx_overlay_text_width(const char *text, int scale)
{
    int n = 0;

    if (text == NULL) {
        return 0;
    }
    if (scale < 1) {
        scale = 1;
    }
    while (text[n] != '\0') {
        n++;
    }
    /* The last cell's blank column is not part of the visible width. */
    return n > 0 ? (n * VRX_OVERLAY_CELL_W - 1) * scale : 0;
}

void vrx_overlay_text(uint8_t *framebuffer_rgb, int x, int y, int scale,
                      vrx_rgb color, const char *text)
{
    int col, row;

    if (framebuffer_rgb == NULL || text == NULL) {
        return;
    }
    if (scale < 1) {
        scale = 1;
    }
    for (; *text != '\0'; text++) {
        const uint8_t *glyph = vrx_font_glyph(*text);

        for (col = 0; col < 5; col++) {
            uint8_t bits = glyph[col];
            for (row = 0; row < 7; row++) {
                if (bits & (1u << row)) {
                    vrx_overlay_rect(framebuffer_rgb, x + col * scale,
                                     y + row * scale, scale, scale, color);
                }
            }
        }
        x += VRX_OVERLAY_CELL_W * scale;
    }
}
