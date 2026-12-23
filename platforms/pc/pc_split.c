/* Two players on a split screen (D-TWO-3). See pc_split.h. */

#include "pc_split.h"

#include <stdio.h>
#include <string.h>

#include "ai/vrx_two.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_overlay.h"
#include "graphics/vrx_pause.h"
#include "graphics/vrx_quads.h"
#include "graphics/vrx_rain.h"
#include "graphics/vrx_shadow.h"
#include "graphics/vrx_camera_fx.h"
#include "math/fx_trig.h"
#include "pc_render.h"
#include "pc_sound.h"
#include "world/vrx_weather.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define HALF_H    (VRX_RENDER_HEIGHT / 2)
#define ROW_BYTES (VRX_RENDER_WIDTH * VRX_RENDER_BYTES_PER_PIXEL)
/* Each half shows these rows of a whole picture: the same width of view as
 * alone, less sky and less road at the bottom. */
#define CROP_TOP  155
/* A half is low, and the car would not fit in it: the camera is this much
 * further from what it looks at. */
#define CAMERA_BACK ((fx32)(65536 * 5 / 4))
#define MAX_TICKS 8
#define STEER     ((fx32)2048) /* STEER_LOCK of main.c */

static vrx_two g_two;
static vrx_race g_swapped; /* the race as player 2 sees it */
static vrx_chase_camera g_camera[2];
static vrx_rain g_rain[2];
static vrx_sound g_sound_2;
static uint8_t g_whole[ROW_BYTES * VRX_RENDER_HEIGHT];

/* The last two ticks: each player's car with their camera, and the
 * opponents (cars 2..). */
typedef struct snapshot {
    vrx_render_scene person[2];
    vrx_render_scene other[VRX_RACE_MAX_CARS - 2];
} snapshot;

typedef struct keys {
    vrx_sim_input drive[2];
    int back[2];         /* looking back */
    int shift[2];        /* edges: +1 up, -1 down */
    int pause, close;    /* edges */
    vrx_menu_input menu; /* edges, of both players */
} keys;

static int down(int vk)
{
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

static void poll_keys(keys *k)
{
    static const int drive[2][4] = {
        { 'W', 'S', 'A', 'D' }, { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT }
    };
    enum { EDGES = 12 };
    static int prev[EDGES];
    int now[EDGES], edge[EDGES], held[2][4], i, j;

    for (i = 0; i < 2; i++) {
        for (j = 0; j < 4; j++) {
            held[i][j] = down(drive[i][j]);
        }
        k->drive[i].throttle = held[i][0] ? VRX_ONE : VRX_ZERO;
        k->drive[i].brake = held[i][1] ? VRX_ONE : VRX_ZERO;
        k->drive[i].steering = held[i][2] == held[i][3] ? VRX_ZERO
                               : held[i][2]             ? -STEER
                                                        : STEER;
    }
    k->back[0] = down('B');
    k->back[1] = down(VK_RSHIFT);
    for (j = 0; j < 4; j++) {
        now[j] = held[0][j] || held[1][j];
    }
    now[4] = down(VK_RETURN) || down(VK_SPACE);
    now[5] = down(VK_BACK);
    now[6] = down(VK_RETURN);
    now[7] = down(VK_ESCAPE) || down('Q');
    now[8] = down('E');
    now[9] = down('F');
    now[10] = down('O');
    now[11] = down('L');
    for (j = 0; j < EDGES; j++) {
        edge[j] = now[j] && !prev[j];
        prev[j] = now[j];
    }
    k->menu.up = (uint8_t)edge[0];
    k->menu.down = (uint8_t)edge[1];
    k->menu.left = (uint8_t)edge[2];
    k->menu.right = (uint8_t)edge[3];
    k->menu.confirm = (uint8_t)edge[4];
    k->menu.back = (uint8_t)edge[5];
    k->pause = edge[6];
    k->close = edge[7];
    k->shift[0] = edge[8] - edge[9];
    k->shift[1] = edge[10] - edge[11];
}

static void take(snapshot *s, const int back[2])
{
    const vrx_race *race = &g_two.race;
    int i, k;

    memset(s, 0, sizeof *s);
    for (i = 0; i < 2; i++) {
        const vrx_sim_state *sim = vrx_two_sim(&g_two, i);
        vrx_render_scene *scene = &s->person[i];

        vrx_scene_set_car(scene, sim);
        scene->draw_ground = scene->draw_track = scene->draw_scenery = 1;
        scene->car_model = sim->vehicle.car;
        scene->flat_shading = 1;
        vrx_chase_camera_update(&g_camera[i], sim, scene);
        if (back[i]) {
            vrx_camera_look_back(scene);
        }
        for (k = 0; k < 3; k++) {
            scene->camera_position[k] = fx32_add(
                scene->camera_target[k],
                fx32_mul(CAMERA_BACK, fx32_sub(scene->camera_position[k],
                                               scene->camera_target[k])));
        }
    }
    for (i = 2; i < race->car_count; i++) {
        vrx_render_scene *scene = &s->other[i - 2];

        vrx_scene_set_body(scene, vrx_race_body(race, i),
                           vrx_race_tick(race));
        scene->car_model = vrx_race_body(race, i)->car;
        scene->flat_shading = 1;
        scene->car_braking = vrx_race_braking(race, i);
    }
}

static void blend(const snapshot *a, const snapshot *b, float t,
                  snapshot *out)
{
    int i;

    for (i = 0; i < 2; i++) {
        vrx_render_scene_lerp(&a->person[i], &b->person[i], t,
                              &out->person[i]);
    }
    for (i = 0; i < VRX_RACE_MAX_CARS - 2; i++) {
        vrx_render_scene_lerp(&a->other[i], &b->other[i], t, &out->other[i]);
    }
}

/* The camera of `from` in `to`. */
static void copy_camera(vrx_render_scene *to, const vrx_render_scene *from)
{
    to->camera_follow = from->camera_follow;
    memcpy(to->camera_position, from->camera_position,
           sizeof to->camera_position);
    to->camera_yaw = from->camera_yaw;
    to->camera_pitch = from->camera_pitch;
    to->camera_look_at = from->camera_look_at;
    memcpy(to->camera_target, from->camera_target, sizeof to->camera_target);
    to->camera_zoom = from->camera_zoom;
}

/* Player i's picture into their half. */
static void draw_view(uint8_t *fb, const snapshot *s, int i, int ticks)
{
    static vrx_render_scene others[VRX_RACE_MAX_CARS - 1];
    static vrx_shadow shadow[VRX_RACE_MAX_CARS];
    vrx_render_scene scene = s->person[0];
    int k;

    /* The renderer keeps colours and turning wheels per car number, so car
     * 0 stays car 0 in both halves and only the camera is the player's. The
     * headlights are chosen around the player's own car. */
    memcpy(&others[1], s->other, sizeof s->other);
    others[0] = s->person[1 - i];
    vrx_night_cars(&s->person[i], others, g_two.race.car_count - 1, 0);
    others[0] = s->person[1];
    copy_camera(&scene, &s->person[i]);
    for (k = 0; k < g_two.race.car_count; k++) {
        vrx_shadow_car(&shadow[k], k == 0 ? &scene : &others[k - 1],
                       vrx_race_segment(&g_two.race, k));
    }
    vrx_render_set_shadows(shadow, g_two.race.car_count);
    vrx_render_set_opponents(others, g_two.race.car_count - 1);
    vrx_render_frame(&scene, g_whole, NULL);
    if (vrx_weather_get() != VRX_WEATHER_DRY) {
        vrx_view view;

        vrx_view_set(&view, &scene);
        vrx_rain_update(&g_rain[i], (uint32_t)ticks,
                        fx_atan2(view.sin_yaw, view.cos_yaw),
                        vrx_rain_speed(
                            vrx_two_sim(&g_two, i)->vehicle.velocity));
        vrx_rain_draw(g_whole, VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT,
                      &g_rain[i], vrx_weather_get());
    }
    memcpy(fb + (size_t)i * HALF_H * ROW_BYTES,
           g_whole + (size_t)CROP_TOP * ROW_BYTES,
           (size_t)HALF_H * ROW_BYTES);
}

static const vrx_rgb g_white = { 240, 240, 240 };
static const vrx_rgb g_yellow = { 255, 220, 60 };
static const vrx_rgb g_dark = { 16, 18, 24 };

enum { LEFT, CENTRE, RIGHT };

/* Text with a shadow; x is its left end, middle or right end. */
static void text(uint8_t *fb, int align, int x, int y, int scale,
                 vrx_rgb color, const char *s)
{
    int w = vrx_overlay_text_width(s, scale);

    x -= align == RIGHT ? w : align == CENTRE ? w / 2 : 0;
    vrx_overlay_text(fb, x + scale / 2 + 1, y + scale / 2 + 1, scale, g_dark,
                     s);
    vrx_overlay_text(fb, x, y, scale, color, s);
}

static void draw_hud(uint8_t *fb, int i)
{
    const vrx_race *race = i == 0 ? &g_two.race : &g_swapped;
    const int top = i * HALF_H, right = VRX_RENDER_WIDTH - 12;
    vrx_hud_values v;
    vrx_hud_race r;
    char s[40], t[16];

    vrx_hud_values_get(&v, &race->player, &race->lap[0]);
    vrx_hud_race_get(&r, race);
    snprintf(s, sizeof s, "P%d", i + 1);
    text(fb, LEFT, 12, top + 10, 2, g_yellow, s);
    snprintf(s, sizeof s, "POS %d/%d", r.place, r.cars);
    text(fb, LEFT, 48, top + 10, 3, g_white, s);
    snprintf(s, sizeof s, "LAP %d/%d", r.lap, r.laps);
    text(fb, LEFT, 48, top + 38, 2, g_white, s);
    if (v.lap_running) {
        vrx_hud_format_current(&v, t, sizeof t);
    } else {
        snprintf(t, sizeof t, "0:00.00");
    }
    text(fb, RIGHT, right, top + 10, 3, g_white, t);
    vrx_hud_format_time(v.last_ticks, t, sizeof t);
    snprintf(s, sizeof s, "LAST %s", t);
    text(fb, RIGHT, right, top + 38, 2, g_white, s);
    vrx_hud_format_time(v.best_ticks, t, sizeof t);
    snprintf(s, sizeof s, "BEST %s", t);
    text(fb, RIGHT, right, top + 56, 2, g_yellow, s);
    snprintf(s, sizeof s, "%d KM/H", v.kmh);
    text(fb, RIGHT, right, top + HALF_H - 34, 3, g_white, s);
    snprintf(s, sizeof s, "GEAR %s", vrx_hud_gear_text(v.gear));
    text(fb, RIGHT, right, top + HALF_H - 56, 2,
         v.upshift ? g_yellow : g_white, s);
    if (r.banner != VRX_HUD_BANNER_NONE) {
        text(fb, CENTRE, VRX_RENDER_WIDTH / 2, top + 62,
             r.banner == VRX_HUD_BANNER_FINISHED ? 4 : 8, g_yellow,
             r.banner_text);
    }
}

static void draw_pause(uint8_t *fb, const vrx_pause *pause)
{
    enum { W = 260, H = 136, SCALE = 4, LINE = 40 };
    int y = (VRX_RENDER_HEIGHT - H) / 2, i;

    vrx_overlay_rect(fb, (VRX_RENDER_WIDTH - W) / 2, y, W, H, g_dark);
    for (i = 0; i < VRX_PAUSE_ITEMS; i++) {
        text(fb, CENTRE, VRX_RENDER_WIDTH / 2, y + 14 + i * LINE, SCALE,
             i == pause->cursor ? g_yellow : g_white, vrx_pause_name(i));
    }
}

static void silence(vrx_sound *sound)
{
    vrx_sound_silence(sound);
    pc_sound_update(sound);
    vrx_sound_silence(&g_sound_2);
    pc_sound_update_second(&g_sound_2);
}

/* Both cars are heard. What is the same for both plays once. */
static void hear(vrx_sound *sound)
{
    static vrx_sound second;

    vrx_sound_race(sound, &g_two.race);
    pc_sound_update(sound);
    vrx_sound_race(&g_sound_2, &g_swapped);
    second = g_sound_2;
    second.voice[VRX_VOICE_RAIN].atten = VRX_SOUND_SILENT;
    if (g_swapped.phase == VRX_RACE_COUNTDOWN ||
        vrx_race_tick(&g_swapped) - g_swapped.go_tick < VRX_SIM_HZ) {
        second.voice[VRX_VOICE_RACE].atten = VRX_SOUND_SILENT;
    }
    pc_sound_update_second(&second);
}

int pc_split_race(pc_split *s)
{
    static snapshot before, now, shown;
    vrx_pause pause = { 0, 0 };
    keys k;
    int64_t start = 0, last = s->now_us();
    int result = -1, restart = 1, i;

    vrx_sound_init(&g_sound_2);
    while (result < 0) {
        int64_t time = s->now_us(), want;

        poll_keys(&k);
        if (k.close || pc_render_poll_quit()) {
            result = PC_SPLIT_CLOSE;
            break;
        }
        if (pause.open) {
            int cursor = pause.cursor;
            int picked = vrx_pause_update(&pause, &k.menu);

            start += time - last; /* the race's clock stands still */
            vrx_sound_pause(s->sound, &pause, cursor, picked);
            pc_sound_update(s->sound);
            restart = picked == VRX_PAUSE_RESTART;
            if (picked == VRX_PAUSE_QUIT) {
                result = PC_SPLIT_MENU;
                break;
            }
        } else if (!restart && (vrx_two_over(&g_two) ||
                                (k.pause && vrx_two_finished(&g_two)))) {
            result = PC_SPLIT_DONE;
            break;
        } else if (!restart && k.pause) {
            vrx_pause_open(&pause);
            silence(s->sound);
        }
        last = time;
        if (restart) {
            restart = 0;
            vrx_two_start(&g_two, s->circuit, s->car[0], s->car[1]);
            vrx_two_set_manual(&g_two, s->manual);
            vrx_two_swapped(&g_two, &g_swapped);
            for (i = 0; i < 2; i++) {
                vrx_chase_camera_reset(&g_camera[i]);
                vrx_rain_reset(&g_rain[i]);
            }
            take(&now, k.back);
            before = now;
            start = time;
        }
        want = (time - start) * 3 / 50000 - (int64_t)vrx_race_tick(&g_two.race);
        want = pause.open || want < 0 ? 0 : want > MAX_TICKS ? MAX_TICKS : want;
        for (i = 0; i < 2 && !pause.open; i++) {
            if (k.shift[i] != 0) {
                vrx_two_shift(&g_two, i, k.shift[i]);
            }
        }
        for (i = 0; i < want; i++) {
            vrx_two_step(&g_two, k.drive);
            before = now;
            take(&now, k.back);
        }
        if (want > 0) {
            vrx_two_swapped(&g_two, &g_swapped);
        }
        if (!pause.open) {
            hear(s->sound);
        }
        blend(&before, &now,
              (float)((time - start) * 3 % 50000) / 50000.0f, &shown);
        for (i = 0; i < 2; i++) {
            draw_view(s->fb, &shown, i, (int)want);
        }
        for (i = 0; i < 2; i++) {
            draw_hud(s->fb, i);
        }
        vrx_overlay_rect(s->fb, 0, HALF_H - 2, VRX_RENDER_WIDTH, 4, g_dark);
        if (pause.open) {
            draw_pause(s->fb, &pause);
        } else if (vrx_two_finished(&g_two)) {
            text(s->fb, CENTRE, VRX_RENDER_WIDTH / 2, HALF_H - 7, 2, g_yellow,
                 "ENTER: CONTINUE");
        }
        pc_render_present(s->fb);
        if (want == 0) {
            Sleep(1);
        }
    }
    s->place[0] = g_two.race.position[0];
    s->place[1] = g_two.race.position[1];
    s->cars = g_two.race.car_count;
    silence(s->sound);
    pc_sound_update_second(NULL);
    vrx_render_set_opponents(NULL, 0);
    vrx_render_set_shadows(NULL, 0);
    return result;
}
