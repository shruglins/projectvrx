/* The race HUD of the PC. See vrx_hud.h. */

#include "graphics/vrx_hud.h"

#include <stddef.h>

#include "ai/vrx_race.h"

#include "graphics/vrx_hud_panel.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_overlay.h"

#define SCALE 2

static vrx_rgb color(int c)
{
    vrx_rgb rgb = { vrx_hud_colors[c][0], vrx_hud_colors[c][1],
                    vrx_hud_colors[c][2] };

    return rgb;
}

static void ready(void)
{
    static int made;

    if (!made) {
        vrx_hud_panel_init(NULL);
        made = 1;
    }
}

/* Columns x0..x1-1 of a band, its first row at row y of the frame. */
static void show(uint8_t *fb, int band, int x0, int x1, int y)
{
    int row, x;

    for (row = 0; row < VRX_HUD_BAND_ROWS; row++) {
        const uint16_t *words = vrx_hud_bands[band][row];

        for (x = x0; x < x1; x++) {
            int c = words[x >> 2] >> (12 - 4 * (x & 3)) & 15;

            if (c != VRX_HUD_CLEAR) {
                vrx_overlay_rect(fb, x * SCALE, y + row * SCALE, SCALE, SCALE,
                                 color(c));
            }
        }
    }
}

void vrx_hud_draw_race(uint8_t *fb, const struct vrx_race *race)
{
    vrx_hud_race hr;

    ready();
    vrx_hud_race_get(&hr, race);
    vrx_hud_panel_race(&hr);
    if (!hr.shown) {
        return;
    }
    show(fb, VRX_HUD_BAND_TOP, 0, VRX_HUD_SPLIT, VRX_HUD_TOP_Y * SCALE);

    if (hr.banner != VRX_HUD_BANNER_NONE) {
        int finished = hr.banner == VRX_HUD_BANNER_FINISHED;
        int scale = finished ? 5 : 10;
        int w = vrx_overlay_text_width(hr.banner_text, scale);
        int x = (VRX_RENDER_WIDTH - w) / 2;

        vrx_overlay_text(fb, x + scale / 2, 160 + scale / 2, scale,
                         color(VRX_HUD_INK), hr.banner_text);
        vrx_overlay_text(fb, x, 160, scale,
                         color(finished ? VRX_HUD_CYAN : VRX_HUD_GOLD_2),
                         hr.banner_text);
    }
}

void vrx_hud_draw(uint8_t *framebuffer_rgb, const vrx_sim_state *sim,
                  const vrx_lap_state *lap)
{
    vrx_hud_values hud;

    ready();
    vrx_hud_values_get(&hud, sim, lap);
    vrx_hud_panel_times(&hud);
    vrx_hud_panel_drive(&hud);
    show(framebuffer_rgb, VRX_HUD_BAND_TOP, VRX_HUD_SPLIT, VRX_HUD_BAND_W,
         VRX_HUD_TOP_Y * SCALE);
    show(framebuffer_rgb, VRX_HUD_BAND_BOTTOM, 0, VRX_HUD_BAND_W,
         VRX_RENDER_HEIGHT - VRX_HUD_BOTTOM_UP * SCALE);
}
