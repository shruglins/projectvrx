/* Intro, title screen, demo and podium (D-SHOW-1..3). See pc_show.h. */

#ifdef _WIN32

#include "pc_show.h"

#include <stdio.h>
#include <string.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_menu_render.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_overlay.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_shadow.h"
#include "graphics/vrx_show.h"
#include "graphics/vrx_tv_camera.h"
#include "pc_render.h"
#include "pc_sound.h"
#include "world/vrx_circuits.h"
#include "world/vrx_weather.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define FRAME_US     16667
#define MAX_TICKS    8
#define WARM_TICKS   (VRX_RACE_COUNTDOWN_TICKS + 300u) /* not from the grid */
#define SCENE_US     4000000  /* of the intro */
#define DEMO_US      60000000
#define TITLE_IN_US  1500000
#define PODIUM_LOCK  20u      /* pictures: not the key that ended the race */

static const vrx_rgb g_white = { 240, 240, 240 };
static const vrx_rgb g_yellow = { 255, 220, 60 };
static const vrx_rgb g_black = { 0, 0, 0 };

/* The race being shown: its own, not the game's. */
static vrx_race g_race;
static vrx_tv_cameras g_tv;
static vrx_chase_camera g_chase; /* where no camera could be placed */
static vrx_render_scene g_prev[VRX_RACE_MAX_CARS], g_now[VRX_RACE_MAX_CARS];
static int64_t g_start_us;       /* tick g_first_tick */
static uint32_t g_first_tick;
static int g_loaded;             /* g_race is on the loaded circuit */
static int g_turn;               /* races shown */

int pc_show_any_key(void)
{
    static uint8_t before[256];
    int k, pressed = 0;

    for (k = 0x08; k < 0xFF; k++) { /* from Backspace on: no mouse */
        uint8_t down = (GetAsyncKeyState(k) & 0x8000) != 0;

        pressed |= down && !before[k];
        before[k] = down;
    }
    return pressed;
}

/* The scenes of the tick now: the car filmed first, then the others. */
static void snapshot(int first)
{
    static vrx_sim_state filmed; /* what the cameras read */
    uint32_t tick = vrx_race_tick(&g_race);
    int k, cut = 0;

    memcpy(g_prev, g_now, sizeof g_prev);
    for (k = 0; k < VRX_RACE_MAX_CARS; k++) {
        int car = (VRX_SHOW_CAR + k) % VRX_RACE_MAX_CARS;
        vrx_render_scene *s = &g_now[k];

        vrx_scene_set_body(s, vrx_race_body(&g_race, car), tick);
        s->car_model = vrx_race_body(&g_race, car)->car;
        s->car_braking = vrx_race_braking(&g_race, car);
        s->flat_shading = 1;
    }
    g_now[0].draw_ground = g_now[0].draw_track = g_now[0].draw_scenery = 1;
    filmed = g_race.player;
    filmed.vehicle = *vrx_race_body(&g_race, VRX_SHOW_CAR);
    filmed.track_hint = (int16_t)vrx_race_segment(&g_race, VRX_SHOW_CAR);
    vrx_chase_camera_update(&g_chase, &filmed, &g_now[0]);
    if (g_tv.count > 0) {
        cut = vrx_tv_cameras_update(&g_tv, &filmed, &g_now[0]);
    }
    if (first) {
        memcpy(g_prev, g_now, sizeof g_prev);
    } else if (cut) {
        /* Not a swing from one camera to the next. */
        vrx_render_scene s = g_now[0];

        memcpy(s.car_position, g_prev[0].car_position, sizeof s.car_position);
        g_prev[0] = s;
    }
}

static void step(void)
{
    vrx_sim_input input;

    vrx_show_drive(&g_race, &input);
    vrx_race_step(&g_race, &input);
}

/* A race under way on this circuit, on a dry day. */
static void open_race(const pc_show_host *host, int circuit)
{
    const vrx_circuit *c = vrx_circuit_get(circuit);
    uint32_t i;

    vrx_weather_set(VRX_WEATHER_DRY);
    vrx_circuit_load(circuit);
    vrx_road_marks_init_circuit(c->road_marks, c->features, c->feature_count);
    vrx_night_init(circuit);
    vrx_night_set(0);
    vrx_show_race_start(&g_race, circuit, g_turn++);
    for (i = 0; i < WARM_TICKS; i++) {
        step();
    }
    vrx_tv_cameras_place(&g_tv);
    vrx_chase_camera_reset(&g_chase);
    memset(g_now, 0, sizeof g_now);
    snapshot(1);
    g_first_tick = vrx_race_tick(&g_race);
    g_start_us = host->now_us();
    g_loaded = 1;
    printf("demo: %s\n", c->name);
}

static void draw_race(const pc_show_host *host)
{
    static vrx_render_scene drawn[VRX_RACE_MAX_CARS];
    static vrx_shadow shadow[VRX_RACE_MAX_CARS];
    int64_t time = (host->now_us() - g_start_us) * 3;
    int64_t want = time / 50000 -
                   (int64_t)(vrx_race_tick(&g_race) - g_first_tick);
    float blend = (float)(time % 50000) / 50000.0f;
    int k;

    if (want > MAX_TICKS) { /* the window stood still: go on from here */
        g_start_us += (want - MAX_TICKS) * 50000 / 3;
        want = MAX_TICKS;
    }
    for (; want > 0; want--) {
        step();
        snapshot(0);
    }
    for (k = 0; k < VRX_RACE_MAX_CARS; k++) {
        vrx_render_scene_lerp(&g_prev[k], &g_now[k], blend, &drawn[k]);
        vrx_shadow_car(&shadow[k], &drawn[k],
                       vrx_race_segment(&g_race, (VRX_SHOW_CAR + k) %
                                                     VRX_RACE_MAX_CARS));
    }
    vrx_render_set_shadows(shadow, VRX_RACE_MAX_CARS);
    vrx_render_set_opponents(&drawn[1], VRX_RACE_MAX_CARS - 1);
    vrx_render_frame(&drawn[0], host->framebuffer, NULL);
}

static void text(const pc_show_host *host, int cx, int y, int scale,
                 vrx_rgb color, const char *s)
{
    int x = cx - vrx_overlay_text_width(s, scale) / 2;
    int shadow = scale > 3 ? scale / 2 : 1;

    vrx_overlay_text(host->framebuffer, x + shadow, y + shadow, scale,
                     g_black, s);
    vrx_overlay_text(host->framebuffer, x, y, scale, color, s);
}

/* The picture on the screen, then until the next one is due. */
static void present(const pc_show_host *host, int64_t *next)
{
    int64_t wait;

    pc_render_present(host->framebuffer);
    *next += FRAME_US;
    wait = *next - host->now_us();
    if (wait > 0) {
        Sleep((DWORD)(wait / 1000));
    } else {
        *next = host->now_us();
    }
}

static int leaving(const pc_show_host *host, vrx_menu_input *in)
{
    return host->poll(in) | pc_render_poll_quit();
}

/* PROJECT VRX, `in` of TITLE_IN_US into its place: the words come from both
 * sides. */
static void title(const pc_show_host *host, int64_t in)
{
    enum { SCALE = 8, Y = 130 };
    int64_t left = in < TITLE_IN_US ? TITLE_IN_US - in : 0;
    int off = (int)(left * left / TITLE_IN_US * VRX_RENDER_WIDTH /
                    TITLE_IN_US);
    int w = vrx_overlay_text_width("PROJECT VRX", SCALE);
    int first = vrx_overlay_text_width("PROJECT", SCALE);
    int last = vrx_overlay_text_width("VRX", SCALE);
    int x = (VRX_RENDER_WIDTH - w) / 2;

    text(host, x + first / 2 - off, Y, SCALE, g_white, "PROJECT");
    text(host, x + w - last / 2 + off, Y, SCALE, g_yellow, "VRX");
    if (left == 0) {
        vrx_overlay_rect(host->framebuffer, x, Y + 7 * SCALE + 10, w, 4,
                         g_yellow);
    }
}

/* Cinema bars. */
static void bars(const pc_show_host *host)
{
    enum { H = 50 };

    vrx_overlay_rect(host->framebuffer, 0, 0, VRX_RENDER_WIDTH, H, g_black);
    vrx_overlay_rect(host->framebuffer, 0, VRX_RENDER_HEIGHT - H,
                     VRX_RENDER_WIDTH, H, g_black);
}

int pc_show_intro(const pc_show_host *host)
{
    static const uint8_t circuit[] = { VRX_CIRCUIT_SIDEWINDER,
                                       VRX_CIRCUIT_TRIAL_MOUNTAIN,
                                       VRX_CIRCUIT_MAPLE_VALLEY };
    enum { SCENES = (int)(sizeof circuit) };
    int64_t next = host->now_us();
    vrx_menu_input in;
    int i;

    pc_music_play(0);
    (void)pc_show_any_key();
    for (i = 0; i < SCENES; i++) {
        int64_t from;

        open_race(host, circuit[i]);
        from = host->now_us();
        for (;;) {
            int64_t t = host->now_us() - from;

            if (leaving(host, &in)) {
                return 0;
            }
            if (pc_show_any_key()) {
                return pc_show_title(host);
            }
            if (t >= SCENE_US) {
                break;
            }
            draw_race(host);
            bars(host);
            if (i == SCENES - 1) {
                title(host, t);
            }
            present(host, &next);
        }
    }
    return pc_show_title(host);
}

int pc_show_title(const pc_show_host *host)
{
    int64_t next = host->now_us();
    uint32_t idle = 0, frames = 0;
    vrx_menu_input in;

    if (!g_loaded) {
        open_race(host, VRX_CIRCUIT_MAPLE_VALLEY);
    }
    (void)pc_show_any_key();
    for (;; frames++) {
        if (leaving(host, &in)) {
            return 0;
        }
        if (in.confirm) {
            pc_music_stop();
            g_loaded = 0; /* the game loads its own */
            return 1;
        }
        if (vrx_show_idle(&idle, pc_show_any_key())) {
            if (!pc_show_demo(host)) {
                return 0;
            }
            next = host->now_us();
        }
        draw_race(host);
        title(host, TITLE_IN_US);
        if (frames % 60 < 40) {
            text(host, VRX_RENDER_WIDTH / 2, 330, 3, g_white, "PRESS ENTER");
        }
        present(host, &next);
    }
}

int pc_show_demo(const pc_show_host *host)
{
    static int circuit = VRX_CIRCUIT_COUNT - 1;
    int64_t next, from;
    uint32_t frames = 0;
    vrx_menu_input in;

    circuit = (circuit + 1) % VRX_CIRCUIT_COUNT;
    pc_music_play(g_turn % PC_SONGS);
    open_race(host, circuit);
    next = from = host->now_us();
    (void)pc_show_any_key();
    for (; host->now_us() - from < DEMO_US; frames++) {
        int quit = host->poll(&in);

        /* Any key, Esc too, only ends the demo. */
        if (pc_render_poll_quit()) {
            return 0;
        }
        if (pc_show_any_key() || quit) {
            break;
        }
        draw_race(host);
        if (frames % 60 < 40) {
            text(host, VRX_RENDER_WIDTH / 2, 40, 5, g_yellow, "DEMO");
        }
        text(host, VRX_RENDER_WIDTH / 2, VRX_RENDER_HEIGHT - 40, 2, g_white,
             "PRESS ANY KEY");
        present(host, &next);
    }
    return 1;
}

int pc_show_podium(const pc_show_host *host, const vrx_race *race)
{
    static vrx_show_podium podium;
    vrx_menu_draw items[VRX_MENU_MAX_DRAW];
    int64_t next = host->now_us();
    vrx_menu_input in;

    vrx_night_set(0); /* the menus' colours */
    vrx_show_podium_init(&podium, race);
    for (; podium.frames < VRX_SHOW_PODIUM_FRAMES; podium.frames++) {
        if (leaving(host, &in)) {
            return 0;
        }
        if ((in.confirm || in.back) && podium.frames >= PODIUM_LOCK) {
            break;
        }
        vrx_menu_render_items(items,
                              vrx_show_podium_layout(&podium,
                                                     VRX_RENDER_WIDTH,
                                                     VRX_RENDER_HEIGHT,
                                                     items),
                              host->framebuffer);
        present(host, &next);
    }
    return 1;
}

#endif /* _WIN32 */
