/* Driver HUD (S3c, D-S3-41). See vrx_hud.h. */

#include "graphics/vrx_hud.h"

#include <math.h>
#include <stdio.h>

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

int vrx_hud_format_time(uint32_t ticks, char *buf, int cap)
{
    uint32_t hundredths;

    if (ticks == 0) {
        return snprintf(buf, (size_t)cap, "-:--.--");
    }
    hundredths = (uint32_t)((uint64_t)ticks * 100u / VRX_SIM_HZ);
    return snprintf(buf, (size_t)cap, "%u:%02u.%02u",
                    (unsigned)(hundredths / 6000u),
                    (unsigned)(hundredths / 100u % 60u),
                    (unsigned)(hundredths % 100u));
}

static void draw_lap_panel(uint8_t *fb, const vrx_lap_state *lap)
{
    const int x = LAP_X + 8;
    const int y = VRX_HUD_TOP + 8;
    char text[32];

    vrx_overlay_rect(fb, LAP_X, VRX_HUD_TOP, LAP_W, HUD_H, g_panel);

    snprintf(text, sizeof text, "LAP %u", (unsigned)lap->laps_completed + 1u);
    vrx_overlay_text(fb, x, y, 2, g_label, text);
    if (lap->phase == VRX_LAP_RUNNING && lap->current_ticks == 0) {
        snprintf(text, sizeof text, "0:00.00"); /* the crossing tick */
    } else {
        vrx_hud_format_time(lap->current_ticks, text, (int)sizeof text);
    }
    vrx_overlay_text(fb, x, y + 22, 3, g_value, text);

    vrx_overlay_text(fb, x + 136, y + 4, 1, g_label, "LAST");
    vrx_hud_format_time(lap->last_ticks, text, (int)sizeof text);
    vrx_overlay_text(fb, x + 164, y, 2, g_value, text);
    vrx_overlay_text(fb, x + 136, y + 30, 1, g_label, "BEST");
    vrx_hud_format_time(lap->best_ticks, text, (int)sizeof text);
    vrx_overlay_text(fb, x + 164, y + 26, 2, g_best, text);
}

static void draw_drive_panel(uint8_t *fb, const vrx_vehicle_state *v)
{
    const int x = DRIVE_X + 8;
    const int y = VRX_HUD_TOP + 8;
    const int bar_w = DRIVE_W - 16;
    float vx = fx32_to_float(v->velocity[0]);
    float vz = fx32_to_float(v->velocity[2]);
    int kmh = (int)(sqrtf(vx * vx + vz * vz) * 3.6f + 0.5f);
    int gear = (int)(fx32_to_float(v->gear) + 0.5f);
    int rpm = (int)(fx32_to_float(v->engine_rpm) + 0.5f);
    int redline = VRX_DRIVETRAIN_REDLINE_RPM >> 16;
    int fill = rpm <= 0 ? 0 : rpm * bar_w / redline;
    char text[32];

    if (fill > bar_w) {
        fill = bar_w;
    }
    vrx_overlay_rect(fb, DRIVE_X, VRX_HUD_TOP, DRIVE_W, HUD_H, g_panel);

    /* Right-aligned so the units digit does not move. */
    snprintf(text, sizeof text, "%d", kmh);
    vrx_overlay_text(fb, x + 70 - vrx_overlay_text_width(text, 4), y, 4,
                     g_value, text);
    vrx_overlay_text(fb, x + 78, y + 20, 1, g_label, "KM/H");

    vrx_overlay_text(fb, x + 120, y + 20, 1, g_label, "GEAR");
    snprintf(text, sizeof text, "%d", gear);
    vrx_overlay_text(fb, x + 148, y, 4, g_value, text);

    snprintf(text, sizeof text, "%d", rpm);
    vrx_overlay_text(fb, x + bar_w - vrx_overlay_text_width(text, 2), y, 2,
                     g_value, text);
    vrx_overlay_text(fb, x + bar_w - vrx_overlay_text_width("RPM", 1),
                     y + 20, 1, g_label, "RPM");

    vrx_overlay_rect(fb, x, y + 36, bar_w, 10, g_bar_empty);
    vrx_overlay_rect(fb, x, y + 36, fill, 10,
                     v->engine_rpm >= VRX_DRIVETRAIN_UPSHIFT_RPM ? g_bar_red
                                                                : g_bar);
}

void vrx_hud_draw(uint8_t *framebuffer_rgb, const vrx_sim_state *sim,
                  const vrx_lap_state *lap)
{
    draw_lap_panel(framebuffer_rgb, lap);
    draw_drive_panel(framebuffer_rgb, &sim->vehicle);
}
