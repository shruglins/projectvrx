/* Pre-race menus on the PC (D-MENU-3). See vrx_menu_render.h. */

#include "graphics/vrx_menu_render.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "graphics/vrx_overlay.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_scene.h"

/* A car view is rendered alone into this picture, then its middle is
 * copied into the square. */
static uint8_t g_car_fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                        VRX_RENDER_BYTES_PER_PIXEL];

static vrx_rgb rgb_of(int color)
{
    vrx_rgb c = { vrx_palette[color][0], vrx_palette[color][1],
                  vrx_palette[color][2] };
    return c;
}

static void line(uint8_t *fb, int x0, int y0, int x1, int y1, int thick,
                 vrx_rgb c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    for (;;) {
        int e2 = 2 * err;

        vrx_overlay_rect(fb, x0 - thick / 2, y0 - thick / 2, thick, thick, c);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void car_view(uint8_t *fb, const vrx_menu_draw *d)
{
    vrx_render_scene scene;
    int x, y;
    int sx0 = VRX_RENDER_WIDTH / 2 - d->w / 2;
    int sy0 = VRX_RENDER_HEIGHT / 2 - d->h / 2;

    vrx_menu_car_scene(&scene, d->id, d->yaw, VRX_RENDER_WIDTH / 2, d->w);
    vrx_render_frame(&scene, g_car_fb, NULL);
    for (y = 0; y < d->h; y++) {
        for (x = 0; x < d->w; x++) {
            int fx = d->x + x, fy = d->y + y;
            const uint8_t *src =
                &g_car_fb[((size_t)(sy0 + y) * VRX_RENDER_WIDTH +
                           (size_t)(sx0 + x)) *
                          VRX_RENDER_BYTES_PER_PIXEL];
            uint8_t *dst;

            /* Pure black is where nothing was drawn: keep the square. */
            if ((src[0] | src[1] | src[2]) == 0 || fx < 0 || fy < 0 ||
                fx >= VRX_RENDER_WIDTH || fy >= VRX_RENDER_HEIGHT) {
                continue;
            }
            dst = &fb[((size_t)fy * VRX_RENDER_WIDTH + (size_t)fx) *
                      VRX_RENDER_BYTES_PER_PIXEL];
            memcpy(dst, src, VRX_RENDER_BYTES_PER_PIXEL);
        }
    }
}

static void track(uint8_t *fb, const vrx_menu_draw *d)
{
    static int16_t pts[VRX_MENU_MAX_TRACK_POINTS][2];
    int n = vrx_menu_track_line(d->id, d->x, d->y, d->w, d->h, pts,
                                VRX_MENU_MAX_TRACK_POINTS);
    vrx_rgb c = rgb_of(d->color);
    int i;

    for (i = 0; i + 1 < n; i++) {
        line(fb, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1],
             d->thick, c);
    }
}

void vrx_menu_render(vrx_menu *menu, uint8_t *fb)
{
    vrx_menu_draw items[VRX_MENU_MAX_DRAW];

    vrx_menu_render_items(items,
                          vrx_menu_layout(menu, VRX_RENDER_WIDTH,
                                          VRX_RENDER_HEIGHT, items),
                          fb);
}

void vrx_menu_render_items(const vrx_menu_draw *items, int n, uint8_t *fb)
{
    int i;

    vrx_render_set_opponents(NULL, 0);
    vrx_render_set_shadows(NULL, 0);
    for (i = 0; i < n; i++) {
        const vrx_menu_draw *d = &items[i];
        vrx_rgb c = rgb_of(d->color);

        switch (d->kind) {
        case VRX_MENU_FILL:
            vrx_overlay_rect(fb, d->x, d->y, d->w, d->h, c);
            break;
        case VRX_MENU_FRAME:
            vrx_overlay_rect(fb, d->x, d->y, d->w, d->thick, c);
            vrx_overlay_rect(fb, d->x, d->y + d->h - d->thick, d->w,
                             d->thick, c);
            vrx_overlay_rect(fb, d->x, d->y, d->thick, d->h, c);
            vrx_overlay_rect(fb, d->x + d->w - d->thick, d->y, d->thick,
                             d->h, c);
            break;
        case VRX_MENU_TEXT:
            vrx_overlay_text(fb, d->x, d->y, d->scale, c, d->text);
            break;
        case VRX_MENU_CAR_VIEW:
            car_view(fb, d);
            break;
        case VRX_MENU_TRACK:
            track(fb, d);
            break;
        default:
            break;
        }
    }
}
