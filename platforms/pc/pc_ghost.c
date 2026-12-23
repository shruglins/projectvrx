/* Time trial on the PC. See pc_ghost.h. Windows only. */

#include "pc_ghost.h"

#include <math.h>
#include <stdio.h>

#include "ai/vrx_ghost.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_overlay.h"
#include "graphics/vrx_render.h"
#include "world/vrx_weather.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define RESULT_TICKS 180u /* a lap's result stays 3 s */

static vrx_ghost_run g_run;
static uint8_t g_bytes[VRX_GHOST_SAVE_MAX];
static int g_on, g_course, g_car, g_weather;
static vrx_render_scene g_prev, g_now, g_draw;
static int g_shown; /* g_now holds the ghost of the last tick */

/* One ghost for every course, car and weather: other grip, other lap. */
static uint32_t key(void)
{
    return (uint32_t)g_course << 16 | (uint32_t)g_car << 8 |
           (uint32_t)g_weather;
}

/* "<APPDATA>\\ProjectVRX<tail>"; 0 without APPDATA or when too long. */
static int save_path(const char *tail, char *out, size_t cap)
{
    char base[MAX_PATH];
    DWORD len = GetEnvironmentVariableA("APPDATA", base, sizeof base);
    int n;

    if (len == 0 || len >= sizeof base) {
        return 0;
    }
    n = snprintf(out, cap, "%s\\ProjectVRX%s", base, tail);
    return n > 0 && (size_t)n < cap;
}

static int ghost_path(char *out, size_t cap)
{
    char tail[64];

    snprintf(tail, sizeof tail, "\\ghosts\\course%d-car%d-weather%d.sav",
             g_course, g_car, g_weather);
    return save_path(tail, out, cap);
}

static void load(void)
{
    char path[MAX_PATH + 80];
    size_t got = 0;
    FILE *f = ghost_path(path, sizeof path) ? fopen(path, "rb") : NULL;

    if (f != NULL) {
        got = fread(g_bytes, 1, sizeof g_bytes, f);
        fclose(f);
    }
    (void)vrx_ghost_load(&g_run.best, key(), g_bytes, (uint32_t)got);
}

static int store(void)
{
    char dir[MAX_PATH + 80], path[MAX_PATH + 80], temp[MAX_PATH + 80];
    uint32_t size;
    FILE *f;
    int ok;

    if (!save_path("", dir, sizeof dir) || !ghost_path(path, sizeof path) ||
        !save_path("\\ghosts\\ghost.tmp", temp, sizeof temp)) {
        return 0;
    }
    CreateDirectoryA(dir, NULL); /* fails when it is there: fine */
    (void)save_path("\\ghosts", dir, sizeof dir);
    CreateDirectoryA(dir, NULL);
    size = vrx_ghost_save(&g_run.best, key(), g_bytes);
    f = fopen(temp, "wb");
    if (f == NULL) {
        return 0;
    }
    ok = fwrite(g_bytes, 1, size, f) == size;
    ok = fclose(f) == 0 && ok;
    return ok && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING |
                                             MOVEFILE_WRITE_THROUGH) != 0;
}

void pc_ghost_start(vrx_race *race, int course)
{
    char text[16];

    g_on = 1;
    g_shown = 0;
    g_course = course;
    g_car = race->player.vehicle.car;
    g_weather = vrx_weather_get();
    load();
    vrx_ghost_run_begin(&g_run);
    race->lap[0].best_ticks = g_run.best.ticks; /* the panel's BEST */
    vrx_hud_format_time(g_run.best.ticks, text, (int)sizeof text);
    printf("time trial: best lap %s\n", text);
}

void pc_ghost_off(void)
{
    g_on = g_shown = 0;
    vrx_render_set_ghost(NULL, 0.0f);
}

void pc_ghost_tick(const vrx_race *race)
{
    const vrx_lap_state *lap = &race->lap[0];
    vrx_lap_event event = race->last_event[0];
    vrx_vehicle_state body;
    int shown;

    if (!g_on) {
        return;
    }
    if (vrx_ghost_run_tick(&g_run, lap, event, vrx_race_body(race, 0)) &&
        !store()) {
        fprintf(stderr, "time trial: could not write the ghost\n");
    }
    shown = lap->phase == VRX_LAP_RUNNING &&
            vrx_ghost_pose(&g_run.best, lap->current_ticks, &body);
    if (shown) {
        g_prev = g_now;
        vrx_scene_set_body(&g_now, &body, vrx_race_tick(race));
        g_now.car_model = g_car;
        g_now.flat_shading = 1;
        /* Back at the line it jumps. */
        if (!g_shown || event == VRX_LAP_EVENT_COMPLETED ||
            event == VRX_LAP_EVENT_STARTED) {
            g_prev = g_now;
        }
    }
    g_shown = shown;
}

void pc_ghost_scene(const vrx_render_scene *player, float blend)
{
    float dx, dz, strength;

    if (!g_on || !g_shown) {
        vrx_render_set_ghost(NULL, 0.0f);
        return;
    }
    vrx_render_scene_lerp(&g_prev, &g_now, blend, &g_draw);
    /* It fades out where it is in the player's car. */
    dx = fx32_to_float(g_draw.car_position[0] - player->car_position[0]);
    dz = fx32_to_float(g_draw.car_position[2] - player->car_position[2]);
    strength = (sqrtf(dx * dx + dz * dz) - 1.5f) / 3.5f;
    strength = strength < 0.0f ? 0.0f : strength > 1.0f ? 1.0f : strength;
    vrx_render_set_ghost(&g_draw, 0.6f * strength);
}

static void centred(uint8_t *fb, int y, int scale, vrx_rgb color,
                    const char *text)
{
    static const vrx_rgb dark = { 14, 12, 24 };
    int x = (VRX_RENDER_WIDTH - vrx_overlay_text_width(text, scale)) / 2;

    vrx_overlay_text(fb, x + 2, y + 2, scale, dark, text);
    vrx_overlay_text(fb, x, y, scale, color, text);
}

static void difference(char *out, size_t cap, int32_t ticks)
{
    unsigned hundredths = (unsigned)(ticks < 0 ? -ticks : ticks) * 100u /
                          VRX_SIM_HZ;

    snprintf(out, cap, "%c%u.%02u", ticks < 0 ? '-' : '+', hundredths / 100u,
             hundredths % 100u);
}

void pc_ghost_hud(uint8_t *fb, const vrx_race *race)
{
    static const vrx_rgb faster = { 70, 220, 90 };
    static const vrx_rgb slower = { 248, 80, 70 };
    static const vrx_rgb gold = { 255, 208, 40 };
    int32_t ticks = g_run.delta;
    int show = g_run.has_delta;
    char text[24];

    if (!g_on) {
        return;
    }
    if (g_run.has_result && race->lap[0].current_ticks < RESULT_TICKS) {
        if (g_run.improved) {
            centred(fb, 52, 3, gold, "BEST LAP");
        }
        ticks = g_run.result;
        show = ticks != 0 || !g_run.improved;
    }
    if (show) {
        difference(text, sizeof text, ticks);
        centred(fb, 82, 3, ticks < 0 ? faster : slower, text);
    }
}
