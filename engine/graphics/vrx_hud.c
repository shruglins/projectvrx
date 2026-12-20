/* Driver HUD (S3c, D-S3-41). See vrx_hud.h. */

#include "graphics/vrx_hud.h"

#include <stddef.h>
#include <stdio.h>

#include "ai/vrx_race.h"

#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_overlay.h"
#include "physics/vrx_drivetrain.h"

#define HUD_MARGIN 8
#define HUD_H      (VRX_RENDER_HEIGHT - HUD_MARGIN - VRX_HUD_TOP)
#define LAP_X      HUD_MARGIN
#define LAP_W      264
#define DRIVE_W    264
#define DRIVE_X    (VRX_RENDER_WIDTH - HUD_MARGIN - DRIVE_W)

static const vrx_rgb g_panel = { 16, 18, 24 };
static const vrx_rgb g_label = { 150, 160, 175 };
static const vrx_rgb g_value = { 240, 240, 240 };
static const vrx_rgb g_best = { 120, 220, 255 };
static const vrx_rgb g_bar = { 235, 190, 60 };
static const vrx_rgb g_bar_empty = { 50, 54, 64 };
static const vrx_rgb g_bar_red = { 235, 80, 60 };

static void draw_lap_panel(uint8_t *fb, const vrx_hud_values *hud)
{
    const int x = LAP_X + 8;
    const int y = VRX_HUD_TOP + 8;
    char text[32];

    vrx_overlay_rect(fb, LAP_X, VRX_HUD_TOP, LAP_W, HUD_H, g_panel);

    snprintf(text, sizeof text, "LAP %u", hud->lap);
    vrx_overlay_text(fb, x, y, 2, g_label, text);
    vrx_hud_format_current(hud, text, (int)sizeof text);
    vrx_overlay_text(fb, x, y + 22, 3, g_value, text);

    vrx_overlay_text(fb, x + 136, y + 4, 1, g_label, "LAST");
    vrx_hud_format_time(hud->last_ticks, text, (int)sizeof text);
    vrx_overlay_text(fb, x + 164, y, 2, g_value, text);
    vrx_overlay_text(fb, x + 136, y + 30, 1, g_label, "BEST");
    vrx_hud_format_time(hud->best_ticks, text, (int)sizeof text);
    vrx_overlay_text(fb, x + 164, y + 26, 2, g_best, text);
}

static void draw_drive_panel(uint8_t *fb, const vrx_hud_values *hud)
{
    const int x = DRIVE_X + 8;
    const int y = VRX_HUD_TOP + 8;
    const int bar_w = DRIVE_W - 16;
    int redline = VRX_DRIVETRAIN_REDLINE_RPM >> 16;
    int fill = hud->rpm <= 0 ? 0 : hud->rpm * bar_w / redline;
    char text[32];

    if (fill > bar_w) {
        fill = bar_w;
    }
    vrx_overlay_rect(fb, DRIVE_X, VRX_HUD_TOP, DRIVE_W, HUD_H, g_panel);

    /* Right-aligned so the units digit does not move. */
    snprintf(text, sizeof text, "%d", hud->kmh);
    vrx_overlay_text(fb, x + 70 - vrx_overlay_text_width(text, 4), y, 4,
                     g_value, text);
    vrx_overlay_text(fb, x + 78, y + 20, 1, g_label, "KM/H");

    vrx_overlay_text(fb, x + 120, y + 20, 1, g_label, "GEAR");
    snprintf(text, sizeof text, "%d", hud->gear);
    vrx_overlay_text(fb, x + 148, y, 4, g_value, text);

    snprintf(text, sizeof text, "%d", hud->rpm);
    vrx_overlay_text(fb, x + bar_w - vrx_overlay_text_width(text, 2), y, 2,
                     g_value, text);
    vrx_overlay_text(fb, x + bar_w - vrx_overlay_text_width("RPM", 1),
                     y + 20, 1, g_label, "RPM");

    vrx_overlay_rect(fb, x, y + 36, bar_w, 10, g_bar_empty);
    vrx_overlay_rect(fb, x, y + 36, fill, 10,
                     hud->upshift ? g_bar_red : g_bar);
}

void vrx_hud_draw_race(uint8_t *fb, const struct vrx_race *race)
{
    char text[24];
    int place, lap, cd, w;

    if (race == NULL || race->phase == VRX_RACE_FREE) {
        return;
    }
    place = race->position[0];
    lap = race->crossings[0] < 1 ? 1
          : race->crossings[0] > race->laps ? race->laps
                                            : race->crossings[0];
    vrx_overlay_rect(fb, HUD_MARGIN, HUD_MARGIN, 232,
                     VRX_HUD_RACE_BOTTOM - HUD_MARGIN, g_panel);
    vrx_overlay_text(fb, HUD_MARGIN + 8, HUD_MARGIN + 6, 1, g_label, "POS");
    snprintf(text, sizeof text, "%d/%d", place, race->car_count);
    vrx_overlay_text(fb, HUD_MARGIN + 8, HUD_MARGIN + 18, 4, g_value, text);
    vrx_overlay_text(fb, HUD_MARGIN + 136, HUD_MARGIN + 6, 1, g_label,
                     "LAP");
    snprintf(text, sizeof text, "%d/%d", lap, race->laps);
    vrx_overlay_text(fb, HUD_MARGIN + 136, HUD_MARGIN + 18, 4, g_value, text);

    cd = vrx_race_countdown(race);
    text[0] = '\0';
    if (cd > 0) {
        snprintf(text, sizeof text, "%d", cd);
    } else if (race->phase == VRX_RACE_RUNNING &&
               vrx_race_tick(race) - race->go_tick < VRX_SIM_HZ) {
        snprintf(text, sizeof text, "GO");
    } else if (race->phase == VRX_RACE_FINISHED) {
        snprintf(text, sizeof text, "FINISHED P%d", race->finish_place[0]);
    }
    if (text[0] != '\0') {
        int scale = race->phase == VRX_RACE_FINISHED ? 5 : 10;

        w = vrx_overlay_text_width(text, scale);
        vrx_overlay_text(fb, (VRX_RENDER_WIDTH - w) / 2, 160, scale,
                         race->phase == VRX_RACE_FINISHED ? g_best : g_bar,
                         text);
    }
}

void vrx_hud_draw(uint8_t *framebuffer_rgb, const vrx_sim_state *sim,
                  const vrx_lap_state *lap)
{
    vrx_hud_values hud;

    vrx_hud_values_get(&hud, sim, lap);
    draw_lap_panel(framebuffer_rgb, &hud);
    draw_drive_panel(framebuffer_rgb, &hud);
}
