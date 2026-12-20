/* Debug telemetry view (S3d, D-S3-44). See vrx_debug_view.h. */

#include "graphics/vrx_debug_view.h"

#include <stdio.h>

#include "graphics/vrx_overlay.h"
#include "math/fx_vec3.h"

#define LINE_H 10
#define TURN_TO_DEG (360.0f / 65536.0f)

static const vrx_rgb COL_PANEL = { 16, 18, 24 };
static const vrx_rgb COL_TEXT = { 230, 230, 230 };
static const vrx_rgb COL_HEAD = { 120, 200, 255 };

static int g_line; /* next text row, reset by every draw */

static void put(uint8_t *fb, vrx_rgb color, const char *text)
{
    vrx_overlay_text(fb, VRX_DEBUG_VIEW_X + 4,
                     VRX_DEBUG_VIEW_Y + 5 + g_line * LINE_H, 1, color, text);
    g_line++;
}

/* One row of four per-wheel values. */
static void put_wheels(uint8_t *fb, const char *label, const float v[4],
                       int decimals)
{
    char s[96];
    snprintf(s, sizeof s, "%-15s%+9.*f%+9.*f%+9.*f%+9.*f", label,
             decimals, v[0], decimals, v[1], decimals, v[2], decimals, v[3]);
    put(fb, COL_TEXT, s);
}

void vrx_debug_view_draw(uint8_t *framebuffer_rgb, const vrx_sim_state *sim,
                         const vrx_sim_telemetry *telemetry,
                         const vrx_debug_perf *perf,
                         const vrx_render_memory *memory)
{
    static const char *const surface[] = {
        "DRY", "WET", "GRASS", "GRAVEL", "KERB", "DIRT"
    };
    const vrx_vehicle_state *car = &sim->vehicle;
    fx_vec3 vel = { car->velocity[0], car->velocity[1], car->velocity[2] };
    const vrx_wheel_telemetry *w = telemetry->wheel;
    float row[6][4];
    char s[96];
    int i;

    g_line = 0;
    vrx_overlay_rect(framebuffer_rgb, VRX_DEBUG_VIEW_X, VRX_DEBUG_VIEW_Y,
                     VRX_DEBUG_VIEW_W, VRX_DEBUG_VIEW_H, COL_PANEL);

    snprintf(s, sizeof s, "SPEED %.1f KM/H  RPM %.0f  GEAR %.0f",
             fx32_to_float(fx_vec3_len(vel)) * 3.6f,
             fx32_to_float(car->engine_rpm), fx32_to_float(car->gear));
    put(framebuffer_rgb, COL_TEXT, s);
    snprintf(s, sizeof s, "STEER %+.1f DEG  SURFACE %s  GRIP %.2f",
             (float)car->steering_angle * TURN_TO_DEG,
             sim->surface < 6 ? surface[sim->surface] : "?",
             fx32_to_float(telemetry->mu));
    put(framebuffer_rgb, COL_TEXT, s);

    for (i = 0; i < 4; i++) {
        row[0][i] = (float)w[i].slip_angle * TURN_TO_DEG;
        row[1][i] = fx32_to_float(w[i].slip_velocity);
        row[2][i] = fx32_to_float(w[i].load);
        row[3][i] = fx32_to_float(w[i].fx);
        row[4][i] = fx32_to_float(w[i].fy);
        row[5][i] = fx32_to_float(w[i].suspension_travel) * 1000.0f;
    }
    g_line++;
    snprintf(s, sizeof s, "%-15s%9s%9s%9s%9s", "WHEEL", "FL", "FR", "RL", "RR");
    put(framebuffer_rgb, COL_HEAD, s);
    put_wheels(framebuffer_rgb, "SLIP ANGLE DEG", row[0], 2);
    put_wheels(framebuffer_rgb, "LONG SLIP M/S", row[1], 2);
    put_wheels(framebuffer_rgb, "LOAD N", row[2], 0);
    put_wheels(framebuffer_rgb, "LONG FORCE N", row[3], 0);
    put_wheels(framebuffer_rgb, "SIDE FORCE N", row[4], 0);
    put_wheels(framebuffer_rgb, "SUSP TRAVEL MM", row[5], 0);
    snprintf(s, sizeof s, "%-15s%9s%9s%9s%9s", "ON GROUND",
             w[0].in_contact ? "YES" : "NO", w[1].in_contact ? "YES" : "NO",
             w[2].in_contact ? "YES" : "NO", w[3].in_contact ? "YES" : "NO");
    put(framebuffer_rgb, COL_TEXT, s);

    g_line++;
    snprintf(s, sizeof s, "PHYSICS %.3f MS/TICK  RENDER %.2f  FRAME %.2f MS",
             (float)perf->physics_us / 1000.0f,
             (float)perf->render_us / 1000.0f,
             (float)perf->frame_us / 1000.0f);
    put(framebuffer_rgb, COL_TEXT, s);
    snprintf(s, sizeof s, "MEM KB: FB %u  Z %u  MESH %u  WORLD %u  TOTAL %u",
             memory->framebuffer / 1024u, memory->z_buffer / 1024u,
             memory->meshes / 1024u, memory->world / 1024u,
             memory->total / 1024u);
    put(framebuffer_rgb, COL_TEXT, s);
}
