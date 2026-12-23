/* PC development driver (S2e lean (a), D-S2d-10): keyboard-driven
 * real-time loop - the PC iteration harness for the S2d car.
 *
 * Replaces the S1c scripted demo: the car is driven from the keyboard
 * (W/Up throttle, S/Down brake, A/D or Left/Right steer, R reset, C next
 * circuit (S5-8; or start with the argument "offroad", "sidewinder",
 * "maple", "trial" or "bigdukes"),
 * M next car model
 * (2026-12-20; or start with "bmw", "focus" or "mx5"), V next camera
 * (chase, top-down north up, top-down turning, whole circuit, whole circuit
 * map; or --camera=chase, top, top-rotate, circuit or map, D-CAMSW-1),
 * B held looks back, Esc/Q quit) while the simulation runs in real time against the wall
 * clock. With a window the pre-race menus come first (D-MENU-1..3): arrows
 * or WASD move, Enter or Space select, Backspace back; they pick the car and
 * the circuit, then day or night on asphalt (D-NGT-5),
 * and "--no-menu" skips them ("--night" then races in the dark). CAREER in the menus is the career
 * mode (D-CRR-1..5): there R, C and M are off. Enter in a race opens the
 * pause menu: continue, restart, quit (D-PAU-1); quitting a career race
 * counts as last place. After the finish Enter, or 5 seconds, goes on to the result
 * (D-CRR-10); without the menus the race just goes on. The brake held at a
 * standstill selects reverse (D-CRR-8). WATCH REPLAY on the result shows the
 * race again from cameras round the circuit; Enter or Backspace ends it
 * (D-CRR-13). The menus also pick the weather; the arguments "rain" and
 * "heavy" start in it (D-RAIN-6). R on the circuit screen, or the argument
 * "--reverse", races a circuit the other way round (D-REV-4); in the career
 * the second round of every year is reversed. TIME TRIAL (or "--no-menu
 * --time-trial") is the car alone against the ghost of its best lap, until
 * QUIT (D-GHO-1). 2 PLAYERS in the menus, or "--two-players" with
 * "--no-menu", is a race on a split screen: player 1 W A S D, player 2 the
 * arrows (pc_split.h, D-TWO-1..3). An intro and a title screen come before the
 * menus, a demo race after 25 s without a key ("--demo" starts with it), and
 * a podium after a finished race (D-SHOW-1..3). The accumulator-based
 * fixed-timestep loop is unchanged (spec section 7):
 * ticks_due = floor(elapsed_us * 3 / 50000), catch-up
 * capped at MAX_TICKS_PER_FRAME per iteration so one slow frame cannot
 * freeze the driver.
 *
 * With TRANSMISSION on manual in the options, E shifts up and F down
 * (D-TRN-1).
 *
 * Telemetry: the engine formatter line (tick, sim time, position,
 * speed - pure, no I/O in the library) plus the S2d gear/rpm
 * extension, dumped at 10 Hz (spec 18 item 7). The full spec 14 debug
 * view (forces, slip, normal loads) stays a later S2e item.
 *
 * Keyboard backends: Windows polls the physical key state
 * (GetAsyncKeyState - exact held semantics, no event loop needed).
 * POSIX puts stdin in raw mode and maps key events; a terminal
 * reports presses (with auto-repeat) but never releases, so a key
 * counts as held while its last event is younger than KEY_HOLD_MS
 * (long enough to span the typical auto-repeat delay).
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "ai/vrx_replay.h"
#include "core/vrx_core.h"
#include "core/vrx_sim.h"
#include "graphics/vrx_camera_mode.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_menu.h"
#include "graphics/vrx_night.h"
#include "math/fx_trig.h"
#include "world/vrx_circuits.h"
#include "world/vrx_lap.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"
#include "world/vrx_weather.h"

#ifdef _WIN32
#include "graphics/vrx_camera.h"
#include "graphics/vrx_camera_fx.h"
#include "graphics/vrx_camera_top.h"
#include "graphics/vrx_debug_view.h"
#include "graphics/vrx_overview_camera.h"
#include "graphics/vrx_hud.h"
#include "graphics/vrx_menu_render.h"
#include "graphics/vrx_quads.h" /* vrx_view: the camera's heading */
#include "graphics/vrx_rain.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_tv_camera.h"
#include "audio/vrx_sound.h"
#include "career/vrx_career.h"
#include "graphics/vrx_overlay.h"
#include "graphics/vrx_pause.h"
#include "graphics/vrx_show.h"
#include "pc_career.h"
#include "pc_records.h"
#include "pc_options.h"
#include "pc_ghost.h"
#include "pc_show.h"
#include "pc_sound.h"
#include "pc_split.h"
#include "pc_render.h" /* S3a: SDL2 present glue (D-S3-7: _WIN32 only) */
#endif

/* ---- Driver constants (feel knobs; not engine physics) -------------- */

#define MAX_TICKS_PER_FRAME 8    /* catch-up cap per driver iteration */
#define TELEMETRY_EVERY     6    /* ticks -> 10 Hz telemetry dump */

/* Keyboard steer command: +/- 2048 turn units = +/- 11.25 deg front
 * wheel. Instant steering (the rate-limited rack is deferred backlog,
 * D-S2d-10/D-S2d-7); this magnitude is a driver feel constant to tune
 * during PC iteration, not an engine limit. */
#define STEER_LOCK          ((fx32)2048)

/* ---- Platform-neutral driver input ---------------------------------- */

typedef struct pc_keys {
    fx32 throttle;   /* VRX_ZERO / VRX_ONE */
    fx32 brake;      /* VRX_ZERO / VRX_ONE */
    fx32 steering;   /* turn units, + = right (D-S2c-2) */
    int reset;       /* edge since last poll */
    int quit;        /* edge since last poll */
    int debug;       /* edge since last poll: toggle the debug view (F1;
                      * Windows only - the terminal driver draws nothing) */
    int circuit;     /* edge since last poll: next circuit (C, S5-8) */
    int car;         /* edge since last poll: next car model (M) */
    int view;        /* edge since last poll: next camera view (V) */
    int shift;       /* edges since last poll: gear up +1 (E), down -1 (F) */
    int look_back;   /* held (B; Windows only) */
    int pause;       /* edge since last poll: pause menu (Enter; Windows only) */
    vrx_menu_input menu; /* edges for the pre-race menus (D-MENU-3) */
} pc_keys;

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* Microsecond clock for the main loop (D-S3-50) and the timings (D-S3-45).
 * GetTickCount64 is no use here: it only advances every ~16 ms. */
static int64_t pc_now_us(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    QueryPerformanceCounter(&now);
    /* Split to keep the multiply inside int64 at any uptime. */
    return now.QuadPart / freq.QuadPart * 1000000 +
           now.QuadPart % freq.QuadPart * 1000000 / freq.QuadPart;
}

static void pc_sleep_ms(int64_t ms)
{
    if (ms > 0) {
        Sleep((DWORD)ms);
    }
}

static int pc_key_down(int vk)
{
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

static void pc_kb_init(void) { }
static void pc_kb_done(void) { }

static void pc_keys_poll(pc_keys *keys)
{
    static int prev_reset, prev_quit, prev_debug, prev_circuit, prev_car;
    static int prev_view, prev_pause, prev_up, prev_down;
    int shift_up = pc_key_down('E'), shift_down = pc_key_down('F');
    int pause_key = pc_key_down(VK_RETURN);
    int view_key = pc_key_down('V');
    int up = pc_key_down(VK_UP) || pc_key_down('W');
    int down = pc_key_down(VK_DOWN) || pc_key_down('S');
    int left = pc_key_down(VK_LEFT) || pc_key_down('A');
    int right = pc_key_down(VK_RIGHT) || pc_key_down('D');
    int reset_key = pc_key_down('R');
    int quit_key = pc_key_down(VK_ESCAPE) || pc_key_down('Q');
    int debug_key = pc_key_down(VK_F1);
    int circuit_key = pc_key_down('C');
    int car_key = pc_key_down('M');

    keys->throttle = up ? VRX_ONE : VRX_ZERO;
    keys->brake = down ? VRX_ONE : VRX_ZERO;
    if (left && !right) {
        keys->steering = -STEER_LOCK;
    } else if (right && !left) {
        keys->steering = STEER_LOCK;
    } else {
        keys->steering = VRX_ZERO;
    }
    keys->reset = reset_key && !prev_reset;
    keys->quit = quit_key && !prev_quit;
    prev_reset = reset_key;
    prev_quit = quit_key;
    keys->debug = debug_key && !prev_debug;
    prev_debug = debug_key;
    keys->circuit = circuit_key && !prev_circuit;
    prev_circuit = circuit_key;
    keys->car = car_key && !prev_car;
    prev_car = car_key;
    keys->view = view_key && !prev_view;
    prev_view = view_key;
    keys->shift = (shift_up && !prev_up) - (shift_down && !prev_down);
    prev_up = shift_up;
    prev_down = shift_down;
    keys->look_back = pc_key_down('B');
    keys->pause = pause_key && !prev_pause;
    prev_pause = pause_key;
    {
        /* Menu edges: arrows or WASD move, Enter or Space confirm,
         * Backspace back. */
        static int prev[6];
        int now[6];
        int k;

        now[0] = up;
        now[1] = down;
        now[2] = left;
        now[3] = right;
        now[4] = pc_key_down(VK_RETURN) || pc_key_down(VK_SPACE);
        now[5] = pc_key_down(VK_BACK);
        keys->menu.up = (uint8_t)(now[0] && !prev[0]);
        keys->menu.down = (uint8_t)(now[1] && !prev[1]);
        keys->menu.left = (uint8_t)(now[2] && !prev[2]);
        keys->menu.right = (uint8_t)(now[3] && !prev[3]);
        keys->menu.confirm = (uint8_t)(now[4] && !prev[4]);
        keys->menu.back = (uint8_t)(now[5] && !prev[5]);
        keys->menu.reverse = (uint8_t)keys->reset;
        for (k = 0; k < 6; k++) {
            prev[k] = now[k];
        }
    }
}
#else
#include <time.h>
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#include <ctype.h>

static int64_t pc_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + (int64_t)ts.tv_nsec / 1000000;
}

static int64_t pc_now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000 + (int64_t)ts.tv_nsec / 1000;
}

static void pc_sleep_ms(int64_t ms)
{
    struct timespec req;
    if (ms <= 0) {
        return;
    }
    req.tv_sec = (time_t)(ms / 1000);
    req.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&req, NULL);
}

/* A terminal reports key presses (with auto-repeat) but never releases,
 * so a control key counts as held while its last event is younger than
 * KEY_HOLD_MS - long enough to span the typical auto-repeat delay, so
 * a held key stays held and a released key expires. */
#define KEY_HOLD_MS 700

enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_N };
static int64_t g_last_event_ms[K_N];
static int g_esc;               /* 1 = ESC seen, 2 = ESC '[' seen */
static int g_pending_reset, g_pending_quit, g_pending_circuit, g_pending_car;
static int g_pending_view;
static struct termios g_tio_saved;
static int g_raw;

static void pc_kb_init(void)
{
    int i;
    int fl;
    struct termios raw;

    for (i = 0; i < K_N; i++) {
        g_last_event_ms[i] = -(int64_t)KEY_HOLD_MS - 1;
    }
    if (tcgetattr(STDIN_FILENO, &g_tio_saved) == 0) {
        raw = g_tio_saved;
        raw.c_lflag &= ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        g_raw = (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0);
    }
    /* Belt and braces: never block on stdin even if raw setup failed. */
    fl = fcntl(STDIN_FILENO, F_GETFL, 0);
    if (fl != -1) {
        fcntl(STDIN_FILENO, F_SETFL, fl | O_NONBLOCK);
    }
}

static void pc_kb_done(void)
{
    if (g_raw) {
        tcsetattr(STDIN_FILENO, TCSANOW, &g_tio_saved);
    }
}

static void pc_key_event(int key)
{
    g_last_event_ms[key] = pc_now_ms();
}

static int pc_key_held(int key)
{
    int64_t age = pc_now_ms() - g_last_event_ms[key];
    return age >= 0 && age < KEY_HOLD_MS;
}

static void pc_keys_poll(pc_keys *keys)
{
    char buf[64];
    ssize_t n;
    int j;

    while ((n = read(STDIN_FILENO, buf, sizeof buf)) > 0) {
        for (j = 0; j < (int)n; j++) {
            unsigned char c = (unsigned char)buf[j];
            if (g_esc == 1) {
                g_esc = (c == (unsigned char)'[') ? 2 : 0;
                continue;
            }
            if (g_esc == 2) {
                g_esc = 0;
                if (c == 'A') { pc_key_event(K_UP); }
                else if (c == 'B') { pc_key_event(K_DOWN); }
                else if (c == 'C') { pc_key_event(K_RIGHT); }
                else if (c == 'D') { pc_key_event(K_LEFT); }
                continue;
            }
            if (c == 27) {
                g_esc = 1;
                continue;
            }
            switch (tolower(c)) {
            case 'w': pc_key_event(K_UP); break;
            case 's': pc_key_event(K_DOWN); break;
            case 'a': pc_key_event(K_LEFT); break;
            case 'd': pc_key_event(K_RIGHT); break;
            case 'r': g_pending_reset = 1; break;
            case 'c': g_pending_circuit = 1; break;
            case 'm': g_pending_car = 1; break;
            case 'v': g_pending_view = 1; break;
            case 'q': g_pending_quit = 1; break;
            default: break;
            }
        }
    }

    keys->throttle = pc_key_held(K_UP) ? VRX_ONE : VRX_ZERO;
    keys->brake = pc_key_held(K_DOWN) ? VRX_ONE : VRX_ZERO;
    if (pc_key_held(K_LEFT) && !pc_key_held(K_RIGHT)) {
        keys->steering = -STEER_LOCK;
    } else if (pc_key_held(K_RIGHT) && !pc_key_held(K_LEFT)) {
        keys->steering = STEER_LOCK;
    } else {
        keys->steering = VRX_ZERO;
    }
    keys->reset = g_pending_reset;
    keys->quit = g_pending_quit;
    keys->debug = 0;
    keys->circuit = g_pending_circuit;
    keys->car = g_pending_car;
    keys->view = g_pending_view;
    keys->shift = 0; /* automatic only */
    keys->look_back = 0;
    keys->pause = 0;
    g_pending_view = 0;
    memset(&keys->menu, 0, sizeof keys->menu); /* no menu here */
    g_pending_reset = 0;
    g_pending_quit = 0;
    g_pending_circuit = 0;
    g_pending_car = 0;
}
#endif

/* The player's car model (looks only); opponents take the others in turn. */
static int g_car_model = VRX_CAR_BMW_323CI;

/* Physics numbers of each car of the race (buggy-1, D-BUG-2): the
 * player's car, then the opponents' (the saloons in turn; buggies on the
 * Sidewinder, buggy-6). Each car is drawn as its physics number. */
static void race_cars(int circuit, uint8_t cars[VRX_RACE_MAX_CARS])
{
    g_car_model = vrx_circuit_race_cars(circuit, g_car_model,
                                        VRX_RACE_MAX_CARS, cars);
}

/* Camera (D-CAMSW-1): V cycles the list of vrx_camera_mode.h, the same as
 * the Saturn's L button. Start in one with --camera=<name>. */
static int g_view = VRX_CAMERA_CHASE;

#ifdef _WIN32
/* ---- S3a render hook (Windows only, D-S3-7) --------------------------
 * The portable core (engine/graphics/vrx_render.c) reads the sim state
 * (READ-only; the renderer never writes it) and draws the fixed 640x480
 * internal framebuffer; pc_render blits it scaled to the window. The
 * Linux cross-build keeps the S2e-a terminal driver and does not render.
 */

static vrx_chase_camera g_camera;
static vrx_overview_camera g_overview; /* D-TOP-2 */
static vrx_top_camera g_top_camera;    /* D-TOP-1 (close top-down) */

static int view_is_overview(void)
{
    return g_view == VRX_CAMERA_CIRCUIT || g_view == VRX_CAMERA_MAP;
}

/* Fit the whole-circuit camera to the loaded track for the current view. */
static void overview_refit(void)
{
    if (view_is_overview()) {
        vrx_overview_camera_fit(&g_overview, g_view == VRX_CAMERA_MAP
                                                 ? VRX_OVERVIEW_STRAIGHT
                                                 : VRX_OVERVIEW_TILTED);
    }
}

static int g_look_back; /* B held: the chase camera looks back (D-CRR-11) */

static vrx_tv_cameras g_tv; /* the replay's (D-CRR-13) */
static int g_replaying;
static int g_tv_cut;        /* the last scene is from another camera */

static vrx_sound g_sound; /* D-SND-6 */

static void sound_from_race(const vrx_race *race)
{
    vrx_sound_race(&g_sound, race);
    pc_sound_update(&g_sound);
}

/* A race begins: the other song. A replay has the one of its race. */
static void music_start(void)
{
    static int song = PC_SONGS - 1;

    if (!g_replaying) {
        song = (song + 1) % PC_SONGS;
    }
    pc_music_play(song);
}

/* Opponents of the last two ticks and the blend drawn (S5-5). */
static vrx_render_scene g_opp_prev[VRX_RACE_MAX_OPPONENTS];
static vrx_render_scene g_opp_now[VRX_RACE_MAX_OPPONENTS];
static vrx_render_scene g_opp_draw[VRX_RACE_MAX_OPPONENTS];

static vrx_shadow g_shadow[VRX_RACE_MAX_CARS]; /* D-SHD-1 */

/* The shadows of the cars as drawn: *player and g_opp_draw. */
static void shadows_from_race(const vrx_race *race,
                              const vrx_render_scene *player)
{
    int i;

    for (i = 0; i < race->car_count; i++) {
        vrx_shadow_car(&g_shadow[i], i == 0 ? player : &g_opp_draw[i - 1],
                       vrx_race_segment(race, i));
    }
    vrx_render_set_shadows(g_shadow, race->car_count);
}

static void opponents_from_race(const vrx_race *race, int keep_previous)
{
    int i;

    for (i = 1; i < race->car_count; i++) {
        if (keep_previous) {
            g_opp_prev[i - 1] = g_opp_now[i - 1];
        }
        vrx_scene_set_body(&g_opp_now[i - 1], vrx_race_body(race, i),
                           vrx_race_tick(race));
        g_opp_now[i - 1].car_model = vrx_race_body(race, i)->car;
        g_opp_now[i - 1].flat_shading = 1;
        g_opp_now[i - 1].car_braking = vrx_race_braking(race, i);
        if (!keep_previous) {
            g_opp_prev[i - 1] = g_opp_now[i - 1];
        }
    }
}

static void scene_from_sim(vrx_render_scene *scene, const vrx_sim_state *sim)
{
    vrx_scene_set_car(scene, sim);
    scene->draw_ground = 1;
    scene->draw_track = 1; /* S3b-3: road mesh from the v1 track */
    scene->draw_scenery = 1; /* S3d: barrier, trees, gantry, sky */
    scene->car_model = g_car_model;
    scene->flat_shading = 1;
    /* The chase camera fills the position and target (D-S3-37). */
    scene->camera_yaw = 0;
    scene->camera_pitch = 0;
    vrx_chase_camera_update(&g_camera, sim, scene);
    g_tv_cut = 0;
    if (g_replaying) {
        g_tv_cut = vrx_tv_cameras_update(&g_tv, sim, scene);
    } else if (view_is_overview() && g_overview.valid) {
        /* V: the fixed whole-circuit view instead (D-TOP-2). The chase
         * camera above keeps its history for switching back. */
        vrx_overview_camera_apply(&g_overview, scene);
    } else if (g_view == VRX_CAMERA_TOP_NORTH ||
               g_view == VRX_CAMERA_TOP_TURN) {
        /* The close top-down camera (D-TOP-1); it snaps onto the car
         * when switched to, its history being old by then. */
        vrx_top_camera_update(&g_top_camera, sim,
                              g_view == VRX_CAMERA_TOP_TURN ? VRX_TOP_ROTATE
                                                            : VRX_TOP_FIXED,
                              scene);
    } else if (g_look_back) {
        vrx_camera_look_back(scene);
    }
}

static uint8_t g_render_fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                           VRX_RENDER_BYTES_PER_PIXEL];
static vrx_render_timings g_render_timings;
static unsigned g_render_frames;

/* D-S3-6: per-stage CPU timing, dumped at ~1 Hz with the render. */
static void render_dump_timings(void)
{
    if (++g_render_frames % 60 == 0) {
        printf("render: collect=%uus cull=%uus rasterize=%uus present=%uus\n",
               g_render_timings.collect_us, g_render_timings.cull_us,
               g_render_timings.rasterize_us, g_render_timings.present_us);
    }
}

/* Debug view timings (D-S3-45): sums over PERF_WINDOW frames, published
 * as averages so the numbers stay readable. */
#define PERF_WINDOW 30
static vrx_debug_perf g_perf;       /* published averages */
static int64_t g_physics_us;        /* window sum */
static unsigned g_physics_ticks, g_perf_frames;
static int64_t g_render_us, g_perf_start_us;

static void perf_frame_done(void)
{
    int64_t now;

    g_render_us += (int64_t)g_render_timings.collect_us +
                   g_render_timings.cull_us + g_render_timings.rasterize_us +
                   g_render_timings.present_us;
    if (++g_perf_frames < PERF_WINDOW) {
        return;
    }
    now = pc_now_us();
    if (g_physics_ticks > 0) {
        g_perf.physics_us = (uint32_t)(g_physics_us / g_physics_ticks);
    }
    g_perf.render_us = (uint32_t)(g_render_us / PERF_WINDOW);
    g_perf.frame_us = (uint32_t)((now - g_perf_start_us) / PERF_WINDOW);
    g_perf_start_us = now;
    g_physics_us = g_render_us = 0;
    g_physics_ticks = g_perf_frames = 0;
}
#endif

/* ---- Telemetry: engine line + S2d gear/rpm extension ---------------- */

static void telemetry(const vrx_sim_state *sim)
{
    char line[256];
    int n = vrx_sim_telemetry_format(sim, line, (int)sizeof line);
    int gear, rpm;

    if (n > 0 && n < (int)sizeof line) {
        gear = (int)(fx32_to_float(sim->vehicle.gear) + 0.5f);
        rpm = (int)(fx32_to_float(sim->vehicle.engine_rpm) + 0.5f);
        snprintf(line + n, sizeof line - (size_t)n,
                 " gear=%d rpm=%d", gear, rpm);
    }
    printf("%s\n", line);
}

/* S5-5 (D-S5-18): a race of six from the grid, the player at the back. */
#define RACE_CARS 6
#define RACE_PLAYER_SLOT (RACE_CARS - 1)

static vrx_race g_race;
static vrx_replay g_replay; /* of the last race (D-CRR-13) */

/* Circuit from the command line (S5-8): "offroad" or "1" picks the
 * off-road figure 8, "sidewinder" or "2" the arena track (D-SW-1),
 * "maple" or "3" Maple Valley, "trial" or "4" Trial Mountain (D-ASP-1),
 * "bigdukes" or "5" the arena track with the level crossing (D-BD-1),
 * anything else the test circuit. */
static int circuit_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "offroad") == 0 || strcmp(argv[i], "1") == 0 ||
            strcmp(argv[i], "--circuit=1") == 0) {
            return VRX_CIRCUIT_OFFROAD_8;
        }
        if (strcmp(argv[i], "sidewinder") == 0 || strcmp(argv[i], "2") == 0 ||
            strcmp(argv[i], "--circuit=2") == 0) {
            return VRX_CIRCUIT_SIDEWINDER;
        }
        if (strcmp(argv[i], "maple") == 0 || strcmp(argv[i], "3") == 0 ||
            strcmp(argv[i], "--circuit=3") == 0) {
            return VRX_CIRCUIT_MAPLE_VALLEY;
        }
        if (strcmp(argv[i], "trial") == 0 || strcmp(argv[i], "4") == 0 ||
            strcmp(argv[i], "--circuit=4") == 0) {
            return VRX_CIRCUIT_TRIAL_MOUNTAIN;
        }
        if (strcmp(argv[i], "bigdukes") == 0 || strcmp(argv[i], "5") == 0 ||
            strcmp(argv[i], "--circuit=5") == 0) {
            return VRX_CIRCUIT_BIG_DUKES;
        }
    }
    return VRX_CIRCUIT_TEST;
}

/* Weather of the next race without the career: from the command line,
 * "rain" or "heavy", then from the menus (D-RAIN-6). */
static int g_weather;

static int weather_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "rain") == 0) {
            return VRX_WEATHER_RAIN;
        }
        if (strcmp(argv[i], "heavy") == 0) {
            return VRX_WEATHER_HEAVY;
        }
    }
    return VRX_WEATHER_DRY;
}

/* Car model from the command line: "bmw", "focus", "mx5" or --car=0..2;
 * "buggy" or --car=3 shows the dune buggy (buggy-4: looks only, on the
 * saloon physics until the buggy physics lands, so it rides low). */
static int car_from_args(int argc, char **argv)
{
    static const char *const names[VRX_CAR_MODEL_COUNT] = { "bmw", "focus",
                                                            "mx5", "buggy" };
    int i, k;

    for (i = 1; i < argc; i++) {
        for (k = 0; k < VRX_CAR_MODEL_COUNT; k++) {
            if (strcmp(argv[i], names[k]) == 0 ||
                (strncmp(argv[i], "--car=", 6) == 0 &&
                 argv[i][6] == (char)('0' + k) && argv[i][7] == 0)) {
                return k;
            }
        }
    }
    return VRX_CAR_BMW_323CI;
}

/* Camera from the command line (D-CAMSW-1): --camera=chase, top,
 * top-rotate, circuit or map. */
static int view_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strncmp(argv[i], "--camera=", 9) == 0) {
            int mode = vrx_camera_mode_from_name(argv[i] + 9);

            if (mode >= 0) {
                return mode;
            }
        }
    }
    return VRX_CAMERA_CHASE;
}

/* "--no-menu" goes straight to the race (the circuit and car arguments
 * still apply). */
static int menu_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--no-menu") == 0) {
            return 0;
        }
    }
    return 1;
}

/* "--night" (D-NGT-5): a night race where the circuit has them. */
static int night_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--night") == 0) {
            return 1;
        }
    }
    return 0;
}

/* "--time-trial", with "--no-menu": alone against the ghost (D-GHO-1). */
#ifdef _WIN32
static int time_trial_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--time-trial") == 0) {
            return 1;
        }
    }
    return 0;
}
#endif

static int g_night; /* picked last; load_circuit applies it */

/* "--reverse" (D-REV-4): the circuit the other way round. */
static int reversed_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--reverse") == 0) {
            return 1;
        }
    }
    return 0;
}

static int g_reversed; /* of arcade races, as g_night */

#ifdef _WIN32
/* "--two-players" (D-TWO-3), with "--no-menu". */
static int two_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--two-players") == 0) {
            return 1;
        }
    }
    return 0;
}
#endif

#ifdef _WIN32
/* Career mode (D-CRR-4): the saved career, and whether the race being
 * driven is its next one. */
static vrx_career g_career;
static int g_career_race;
static vrx_options g_options; /* saved (D-TRN-1) */
static int g_last_place, g_last_cars; /* of the last race, for the menu */
static int g_time_trial; /* alone against the ghost (D-GHO-1) */

static void career_store(void)
{
    if (!pc_career_store(&g_career)) {
        fprintf(stderr, "career: could not write the save\n");
    }
}

/* The records (D-REC-1), and what the last race brought: the next menu asks
 * for its name first. */
static vrx_records g_records;
static vrx_records_new g_records_new;

static void records_store(void)
{
    if (!pc_records_store(&g_records)) {
        fprintf(stderr, "records: could not write the save\n");
    }
}

/* The race is over, given up or started again: its times count, under the
 * last name used until another is entered. */
static uint32_t g_trial_best; /* best lap of this time trial, 0 = none */

static void records_from_race(const vrx_race *race, int circuit)
{
    int course = VRX_COURSE(circuit, vrx_track_reversed());

    if (g_time_trial) {
        /* race->lap has the stored ghost's time as its best: only laps
         * driven now count (D-ALL-2). */
        int place = vrx_records_submit_lap(&g_records, VRX_RECORD_ARCADE,
                                           course, race->player.vehicle.car,
                                           g_trial_best);

        g_trial_best = 0;
        if (place > 0) {
            memset(&g_records_new, 0, sizeof g_records_new);
            g_records_new.mode = VRX_RECORD_ARCADE;
            g_records_new.course = (uint8_t)course;
            g_records_new.place[VRX_RECORD_LAP] = (uint8_t)place;
            records_store();
        }
        return;
    }
    if (vrx_records_submit_race(&g_records,
                                g_career_race ? VRX_RECORD_CAREER
                                              : VRX_RECORD_ARCADE,
                                course, race, &g_records_new)) {
        records_store();
    }
}

/* Letters go on changing while up or down is held on the name screen. */
static void name_repeat(const vrx_menu *menu, pc_keys *keys)
{
    static int held;

    if (menu->screen != VRX_MENU_NAME ||
        (keys->throttle != 0) == (keys->brake != 0)) {
        held = 0;
    } else if (keys->menu.up || keys->menu.down) {
        held = 1;
    } else if (held > 0) { /* not the throttle still down from the race */
        held++;
    }
    if (held > 24 && held % 5 == 0) {
        keys->menu.up = keys->throttle != 0;
        keys->menu.down = keys->brake != 0;
    }
}

static int show_poll(vrx_menu_input *menu)
{
    pc_keys keys;

    pc_keys_poll(&keys);
    *menu = keys.menu;
    return keys.quit;
}

static const pc_show_host g_show = { show_poll, pc_now_us, g_render_fb };

/* "--demo": the demo race first (D-SHOW-2). */
static int demo_from_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--demo") == 0) {
            return 1;
        }
    }
    return 0;
}

/* What the menus open on. */
enum { MENU_MAIN, MENU_RESULT, MENU_RACE_OVER, MENU_TWO_RESULT };

/* Two players (D-TWO-3): the race last picked and its places. */
static pc_split g_split = { .car = { VRX_CAR_BMW_323CI, VRX_CAR_FORD_FOCUS } };

static void load_circuit(int id);

/* Their race on g_split's circuit; PC_SPLIT_*. */
static int run_split(void)
{
    g_replaying = 0;
    g_career_race = 0;
    load_circuit(g_split.circuit);
    g_split.fb = g_render_fb;
    g_split.sound = &g_sound;
    g_split.now_us = pc_now_us;
    g_split.manual = g_options.manual;
    music_start();
    return pc_split_race(&g_split);
}

/* The pre-race menus (D-MENU-1..3), 60 pictures a second, until a race is
 * picked: then *car, *circuit and g_career_race hold it and it returns 1; or
 * the replay of the last race: then g_replaying is 1 and those stay.
 * `open`: MENU_RESULT for the result of the career race just counted,
 * MENU_RACE_OVER after an arcade race. Esc, Q or closing the window returns
 * 0. A race of two players is driven in here: the menus come back after it. */
static int run_menu(int *car, int *circuit, int open)
{
    vrx_menu menu;
    uint32_t saved, named, saved_options, idle = 0;
    pc_keys keys;
    int64_t next = pc_now_us();

menus:
    pc_ghost_off(); /* nothing of the last race in the pictures to come */
    vrx_render_set_shadows(NULL, 0);
    pc_music_stop();
    vrx_night_set(0);
    vrx_menu_init(&menu, *car, *circuit);
    menu.night = g_night;
    vrx_menu_set_weather(&menu, g_weather);
    vrx_menu_set_reversed(&menu, g_reversed);
    vrx_menu_set_career(&menu, &g_career);
    vrx_menu_set_records(&menu, &g_records);
    vrx_menu_set_options(&menu, &g_options, 0); /* high-res: Saturn only */
    vrx_menu_set_transmission(&menu, 1);
    vrx_menu_set_time_trial(&menu, 1);
    vrx_menu_set_two_players(&menu, g_split.car[1]);
    if (open == MENU_RESULT) {
        vrx_menu_career_result(&menu);
    } else if (open == MENU_RACE_OVER) {
        vrx_menu_race_over(&menu, g_last_place, g_last_cars);
    } else if (open == MENU_TWO_RESULT) {
        menu.car = g_split.car[0];
        menu.circuit = g_split.circuit;
        vrx_menu_two_result(&menu, g_split.place[0], g_split.place[1],
                            g_split.cars);
    }
    vrx_menu_enter_name(&menu, &g_records_new);
    memset(&g_records_new, 0, sizeof g_records_new);
    vrx_menu_set_replay(&menu, open == MENU_RESULT || open == MENU_RACE_OVER);
    saved = menu.career_changes;
    named = menu.record_changes;
    saved_options = menu.option_changes;
    for (;;) {
        int64_t wait;

        pc_keys_poll(&keys);
        if (keys.quit || pc_render_poll_quit()) {
            return 0;
        }
        name_repeat(&menu, &keys);
        {
            int screen = menu.screen, cursor = menu.cursor;
            int picked = vrx_menu_update(&menu, &keys.menu);

            vrx_sound_menu(&g_sound, &menu, screen, cursor, &keys.menu);
            pc_sound_update(&g_sound);
            if (menu.career_changes != saved) {
                saved = menu.career_changes;
                career_store();
            }
            if (menu.record_changes != named) {
                named = menu.record_changes;
                records_store();
            }
            if (menu.option_changes != saved_options) {
                saved_options = menu.option_changes;
                if (!pc_options_store(&g_options)) {
                    fprintf(stderr, "options: could not write the save\n");
                }
            }
            if (picked) {
                break;
            }
        }
        if (vrx_show_idle(&idle, pc_show_any_key() ||
                                     menu.screen != VRX_MENU_MAIN)) {
            /* The demo, then the title screen (D-SHOW-2). */
            if (!pc_show_demo(&g_show) || !pc_show_title(&g_show)) {
                return 0;
            }
            next = pc_now_us();
        }
        vrx_menu_render(&menu, g_render_fb);
        pc_render_present(g_render_fb);
        next += 16667;
        wait = next - pc_now_us();
        if (wait > 0) {
            pc_sleep_ms(wait / 1000);
        } else {
            next = pc_now_us();
        }
    }
    if (menu.two_players) {
        int end;

        g_split.car[0] = menu.car;
        g_split.car[1] = menu.car2;
        g_split.circuit = menu.circuit;
        g_night = menu.night;
        g_weather = menu.weather;
        g_reversed = menu.reversed;
        end = run_split();
        if (end == PC_SPLIT_CLOSE) {
            return 0;
        }
        open = end == PC_SPLIT_DONE ? MENU_TWO_RESULT : MENU_MAIN;
        goto menus;
    }
    g_replaying = menu.replay;
    if (!g_replaying) {
        *car = menu.car;
        *circuit = menu.circuit;
        g_career_race = menu.career_race;
        g_time_trial = menu.time_trial && !menu.career_race;
        g_night = menu.night;
        g_weather = menu.weather;
        g_reversed = menu.reversed;
    }
    music_start();
    return 1;
}

/* The rain in front of the picture and the grey light on it, `ticks` later
 * than the picture before (D-RAIN-5). */
static void rain_draw(const vrx_render_scene *scene, const vrx_race *race,
                      int ticks)
{
    static vrx_rain rain;
    const fx32 *v = race->player.vehicle.velocity;
    vrx_view view;

    if (vrx_weather_get() == VRX_WEATHER_DRY) {
        return;
    }
    vrx_view_set(&view, scene);
    vrx_rain_update(&rain, (uint32_t)ticks,
                    fx_atan2(view.sin_yaw, view.cos_yaw),
                    vrx_rain_speed(v));
    vrx_rain_draw(g_render_fb, VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT, &rain,
                  vrx_weather_get());
}

static void replay_prompt_draw(void)
{
    static const vrx_rgb white = { 255, 255, 255 };
    static const vrx_rgb yellow = { 255, 220, 60 };

    vrx_overlay_text(g_render_fb, 24, 20, 3, yellow, "REPLAY");
    vrx_overlay_text(g_render_fb, 24, VRX_RENDER_HEIGHT - 28, 2, white,
                     "ENTER: SKIP");
}

/* What the race waits for, over the picture. */
static void race_prompt_draw(const vrx_race *race)
{
    static const vrx_rgb yellow = { 255, 220, 60 };
    const char *text = "ENTER: CONTINUE";

    if (race->phase == VRX_RACE_FINISHED) {
        vrx_overlay_text(g_render_fb, (VRX_RENDER_WIDTH -
                                       vrx_overlay_text_width(text, 2)) / 2,
                         215, 2, yellow, text);
    }
}

/* On the grid of a reversed circuit, which way it goes (D-REV-4). */
static void reversed_draw(const vrx_race *race)
{
    static const vrx_rgb yellow = { 255, 220, 60 };
    const char *text = "REVERSED";

    if (race->phase == VRX_RACE_COUNTDOWN && vrx_track_reversed()) {
        vrx_overlay_text(g_render_fb, (VRX_RENDER_WIDTH -
                                       vrx_overlay_text_width(text, 3)) / 2,
                         215, 3, yellow, text);
    }
}

static vrx_pause g_pause; /* D-PAU-1 */

/* The pause menu in a box in the middle, over everything else. */
static void pause_draw(void)
{
    static const vrx_rgb panel = { 16, 18, 24 };
    static const vrx_rgb white = { 240, 240, 240 };
    static const vrx_rgb yellow = { 255, 220, 60 };
    enum { W = 260, H = 136, SCALE = 4, LINE = 40 };
    int y = (VRX_RENDER_HEIGHT - H) / 2;
    int i;

    vrx_overlay_rect(g_render_fb, (VRX_RENDER_WIDTH - W) / 2, y, W, H, panel);
    for (i = 0; i < VRX_PAUSE_ITEMS; i++) {
        const char *name = vrx_pause_name(i);

        vrx_overlay_text(g_render_fb,
                         (VRX_RENDER_WIDTH -
                          vrx_overlay_text_width(name, SCALE)) / 2,
                         y + 14 + i * LINE, SCALE,
                         i == g_pause.cursor ? yellow : white, name);
    }
}
#endif

/* The circuit in the weather of its next race: the replay's, the career's, or
 * the one picked. */
static void load_circuit(int id)
{
    int night = g_night && vrx_night_circuit(id);
    int weather = night ? VRX_WEATHER_DRY : g_weather; /* D-NGT-7 */
    int reversed = g_reversed;
    uint16_t segs;

#ifdef _WIN32
    if (g_replaying) {
        weather = g_replay.weather;
        reversed = g_replay.reversed;
    } else if (g_career_race) {
        weather = vrx_career_weather(&g_career, g_career.races);
        reversed = vrx_career_reversed(g_career.races);
    }
#endif
    vrx_weather_set(weather);
    segs = vrx_circuit_load_direction(id, reversed);
    vrx_road_marks_init_circuit(vrx_circuit_get(id)->road_marks,
                                vrx_circuit_get(id)->features,
                                vrx_circuit_get(id)->feature_count);
    vrx_night_init(id);
    vrx_night_set(night);
#ifdef _WIN32
    overview_refit(); /* the whole-circuit view fits each circuit */
#endif

    printf("track: %s%s%s -> %u segments (C = next circuit), weather: %s\n",
           vrx_circuit_get(id)->name, reversed ? " reversed" : "",
           vrx_night_on ? " at night" : "",
           (unsigned)segs, vrx_weather_name(weather));
}

/* A new race on the loaded circuit: the career's next one, or six cars
 * with the player's model at the back. */
static void start_race(vrx_race *race, int circuit)
{
    uint8_t cars[VRX_RACE_MAX_CARS];

#ifdef _WIN32
    pc_ghost_off();
    if (g_career_race) {
        vrx_career_race_start(&g_career, race);
        vrx_race_set_reverse(race, 1);
        vrx_race_set_manual(race, g_options.manual);
        g_car_model = race->player.vehicle.car;
        vrx_replay_begin(&g_replay, race, circuit);
        return;
    }
#endif
    race_cars(circuit, cars);
#ifdef _WIN32
    if (g_time_trial) {
        vrx_race_start_cars(race, 1, 0, 1, cars);
        vrx_race_set_endless(race);
        vrx_race_set_reverse(race, 1);
        vrx_race_set_manual(race, g_options.manual);
        vrx_replay_begin(&g_replay, race, circuit);
        g_trial_best = 0;
        pc_ghost_start(race, VRX_COURSE(circuit, vrx_track_reversed()));
        return;
    }
#endif
    vrx_race_start_cars(race, RACE_CARS, RACE_PLAYER_SLOT,
                        VRX_RACE_LAPS_DEFAULT, cars);
    vrx_race_set_reverse(race, 1);
#ifdef _WIN32
    vrx_race_set_manual(race, g_options.manual);
#endif
    vrx_replay_begin(&g_replay, race, circuit);
}

int main(int argc, char **argv)
{
    vrx_race *race = &g_race;
    vrx_sim_state *const sim_p = &g_race.player; /* car 0 */
    vrx_lap_state *const lap_p = &g_race.lap[0];
    vrx_sim_input input = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    pc_keys keys;
    int circuit = circuit_from_args(argc, argv);
    int64_t start_us;
    uint32_t last_telemetry_tick = 0;
    int quit = 0;
#ifdef _WIN32
    int have_window = 0; /* S3a: render window created? */
    int menus = 0;       /* a window, and no --no-menu */
    int replay_over = 0; /* it has shown all of the race */
    int after = MENU_MAIN; /* the menu after this race */
    int shift = 0;       /* asked for, waiting for the next tick */
    int debug_view = 0;  /* S3d: F1 toggles it */
    int give_up; /* QUIT picked now */
    int restart; /* a new race now, in the career too */
    int64_t last_us;     /* the driver iteration before */
    vrx_sim_telemetry wheel_telemetry = { 0 };
    vrx_render_memory render_memory;
    vrx_render_scene scene_prev, scene_now; /* the last two ticks */
#endif

    /* Line-buffered stdout so the 10 Hz telemetry shows up live when
     * redirected/piped as well as on a console. */
    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("%s %s (PC development build)\n",
           vrx_core_name(), vrx_core_version());
#ifdef _WIN32
    printf("drive: W/Up=throttle  S/Down=brake  A/D or Left/Right=steer"
           "  E/F=gear up/down (manual)  R=reset  C=next circuit"
           "  M=next car  V=camera  B=look back"
           "  Enter=pause  F1=debug view  Esc/Q=quit\n");
#else
    printf("drive: W/Up=throttle  S/Down=brake  A/D or Left/Right=steer"
           "  R=reset  C=next circuit  M=next car  V=camera  Q=quit\n");
#endif

    pc_kb_init();
    /* S3b-7: initialize the Prototype 01 test circuit (stadium "0",
     * D-S3-23) so the renderer has a track to draw and the car -
     * spawned at the origin by vrx_sim_reset, yaw 0 - starts on the
     * start straight facing the direction of travel. The world module
     * is portable; the Linux terminal driver ignores the track. */
    /* S5-8: the circuit table loads the track and places the scenery
     * (S3d, drawn on Windows). */
    g_car_model = car_from_args(argc, argv);
    g_weather = weather_from_args(argc, argv);
    g_reversed = reversed_from_args(argc, argv);
    g_view = view_from_args(argc, argv);
    printf("camera: %s (V = next camera)\n", vrx_camera_mode_name(g_view));
#ifdef _WIN32
    /* S3a: render window + portable core. If the window cannot be
     * created (no display/driver), keep driving headless - the sim
     * loop and telemetry are unaffected. */
    have_window = (pc_render_init() == 0);
    if (!have_window) {
        fprintf(stderr, "pc_render: window unavailable; running headless\n");
    }
    vrx_sound_init(&g_sound);
    if (have_window) {
        (void)pc_sound_init();
    }
    vrx_render_init(pc_now_us);
    vrx_render_memory_get(&render_memory);
    printf("render memory: framebuffer=%u z_buffer=%u meshes=%u world=%u"
           " total=%u bytes\n",
           render_memory.framebuffer, render_memory.z_buffer,
           render_memory.meshes, render_memory.world, render_memory.total);
    /* The menus come first with a window (D-MENU-1); they pick the car
     * and the circuit. */
    (void)pc_career_load(&g_career);
    vrx_records_init(&g_records);
    (void)pc_records_load(&g_records);
    vrx_options_init(&g_options);
    (void)pc_options_load(&g_options);
    menus = have_window && menu_from_args(argc, argv);
    g_time_trial = !menus && time_trial_from_args(argc, argv);

    if (menus && !((demo_from_args(argc, argv)
                        ? pc_show_demo(&g_show) && pc_show_title(&g_show)
                        : pc_show_intro(&g_show)) &&
                   run_menu(&g_car_model, &circuit, MENU_MAIN))) {
        vrx_render_shutdown();
        pc_sound_shutdown();
        pc_render_shutdown();
        pc_kb_done();
        printf("quit from the menu\n");
        return 0;
    }
    if (!menus) {
        music_start();
    }
    g_perf_start_us = pc_now_us();
#endif
    if (night_from_args(argc, argv)) {
        g_night = 1;
    }
#ifdef _WIN32
    if (have_window && !menus && two_from_args(argc, argv)) {
        g_split.car[0] = g_car_model;
        g_split.circuit = circuit;
        while (run_split() == PC_SPLIT_DONE) {
            printf("two players: P%d and P%d\n", g_split.place[0],
                   g_split.place[1]);
        }
        vrx_render_shutdown();
        pc_sound_shutdown();
        pc_render_shutdown();
        pc_kb_done();
        return 0;
    }
#endif
    load_circuit(circuit);
    /* buggy-5 (D-BUG-5): a car the circuit allows (Sidewinder: buggy) */
    g_car_model = vrx_circuit_car_for(circuit, g_car_model,
                                      VRX_CAR_MODEL_COUNT);
    printf("car: %s (M = next car)\n", vrx_car_model_name(g_car_model));
    start_race(race, circuit);
#ifdef _WIN32
    scene_from_sim(&scene_now, sim_p);
    scene_prev = scene_now;
    opponents_from_race(race, 0);
#endif
    start_us = pc_now_us();
#ifdef _WIN32
    last_us = start_us;
#endif

    while (!quit) {
        /* 60 ticks per 1000000 us = 3 per 50000; the remainder is how far
         * this frame lies between two ticks. */
        int64_t now_us = pc_now_us();
        int64_t tick_time, want;
        int i, car_changed = 0;

#ifdef _WIN32
        if (g_pause.open) {
            start_us += now_us - last_us; /* the race's clock stands still */
        }
        last_us = now_us;
#endif
        tick_time = (now_us - start_us) * 3;
        want = tick_time / 50000 - (int64_t)sim_p->tick;
        pc_keys_poll(&keys);
        quit = keys.quit;
#ifdef _WIN32
        quit |= pc_render_poll_quit(); /* window close == Esc/Q */
        debug_view ^= keys.debug;
        give_up = restart = 0;
        if (g_replaying) {
            /* Nothing to drive: only the way out. */
            int leave = keys.menu.confirm || keys.menu.back || replay_over;

            debug_view = 0;
            keys.reset = keys.circuit = keys.car = keys.view = 0;
            keys.look_back = 0;
            if (leave && !quit) {
                replay_over = 0;
                vrx_sound_silence(&g_sound);
                pc_sound_update(&g_sound);
                if (!run_menu(&g_car_model, &circuit, after)) {
                    break;
                }
                load_circuit(circuit);
                car_changed = 1;
                keys.reset = restart = 1; /* the race, or the replay again */
            }
        } else if (g_pause.open) {
            int cursor = g_pause.cursor;
            int picked = vrx_pause_update(&g_pause, &keys.menu);

            vrx_sound_pause(&g_sound, &g_pause, cursor, picked);
            pc_sound_update(&g_sound);
            keys.reset = keys.circuit = keys.car = keys.view = 0;
            keys.menu.confirm = 0; /* it was for the pause menu */
            if (picked == VRX_PAUSE_RESTART) {
                /* In the career too: nothing is counted. */
                keys.reset = restart = 1;
            } else if (picked == VRX_PAUSE_QUIT) {
                give_up = 1;
                quit |= !menus; /* no menus to go back to */
            }
        } else if (keys.pause &&
                   !(menus && race->phase == VRX_RACE_FINISHED)) {
            vrx_pause_open(&g_pause);
            vrx_sound_silence(&g_sound);
            pc_sound_update(&g_sound);
            keys.reset = keys.circuit = keys.car = keys.view = 0;
        } else if (keys.look_back != g_look_back) {
            g_look_back = keys.look_back;
            /* Both snapshots, as for V below. */
            scene_from_sim(&scene_now, sim_p);
            scene_from_sim(&scene_prev, sim_p);
        }
        if (menus && !g_replaying && g_career_race && !restart) {
            /* No other car or circuit in the career, and a restart only
             * from the pause menu. */
            keys.reset = keys.circuit = keys.car = 0;
        }
        if (menus && !g_replaying && !car_changed &&
            (keys.reset || keys.circuit || keys.car || quit)) {
            /* This race goes away without the menu: keep its times under
             * the last name used (D-REC-3). */
            records_from_race(race, circuit);
            memset(&g_records_new, 0, sizeof g_records_new);
        }
        if (menus && !g_replaying && !keys.reset) {
            int over = race->phase == VRX_RACE_FINISHED;
            /* Enter, or by itself after 5 s (D-CRR-10); or QUIT. */
            int leave = give_up ||
                        (over && (keys.menu.confirm || vrx_race_over(race)));

            if (leave && !quit) {
                records_from_race(race, circuit);
                if (g_career_race) {
                    vrx_career_race_end(&g_career, race, !over);
                    career_store();
                }
                after = g_career_race ? MENU_RESULT
                        : over        ? MENU_RACE_OVER
                                      : MENU_MAIN;
                g_last_place = race->finish_place[0];
                g_last_cars = race->car_count;
                vrx_sound_silence(&g_sound);
                pc_sound_update(&g_sound);
                if ((over && !give_up && !pc_show_podium(&g_show, race)) ||
                    !run_menu(&g_car_model, &circuit, after)) {
                    break;
                }
                load_circuit(circuit);
                car_changed = 1;
                keys.reset = 1; /* the next race starts below */
            }
        }
#endif
        if (keys.circuit) {
            /* C: the next circuit, a new race on it (S5-8). */
            circuit = (circuit + 1) % VRX_CIRCUIT_COUNT;
            load_circuit(circuit);
            g_car_model = vrx_circuit_car_for(circuit, g_car_model,
                                              VRX_CAR_MODEL_COUNT);
            car_changed = 1;
            keys.reset = 1;
        }
        if (keys.view) {
            /* V: the next camera (D-CAMSW-1); looks only. */
            g_view = vrx_camera_mode_next(g_view);
            printf("camera: %s (V = next camera)\n",
                   vrx_camera_mode_name(g_view));
#ifdef _WIN32
            overview_refit();
            /* Both snapshots, so the blended frame does not swing
             * between the two cameras. */
            scene_from_sim(&scene_now, sim_p);
            scene_from_sim(&scene_prev, sim_p);
#endif
        }
        if (keys.car) {
            /* M: the next car the circuit allows, a new race with it
             * (buggy-5, D-BUG-5: the cars differ in their physics now). */
            g_car_model = vrx_circuit_car_for(
                circuit, (g_car_model + 1) % VRX_CAR_MODEL_COUNT,
                VRX_CAR_MODEL_COUNT);
            car_changed = 1;
            keys.reset = 1;
        }
        if (car_changed) {
            printf("car: %s\n", vrx_car_model_name(g_car_model));
#ifdef _WIN32
            scene_now.car_model = g_car_model;
            scene_prev.car_model = g_car_model;
#endif
        }
        if (keys.reset) {
            /* R: back to the grid, a new race. */
#ifdef _WIN32
            if (g_replaying) {
                vrx_replay_rewind(&g_replay, race);
                vrx_tv_cameras_place(&g_tv);
            } else {
                start_race(race, circuit);
            }
#else
            start_race(race, circuit);
#endif
            last_telemetry_tick = 0;
            /* Tick 0 is now: without this the loop would fast-forward
             * through all the wall time before the reset. */
            start_us = pc_now_us();
            tick_time = 0;
            want = 0;
#ifdef _WIN32
            scene_from_sim(&scene_now, sim_p);
            scene_prev = scene_now;
            opponents_from_race(race, 0);
#endif
        }
        input.throttle = keys.throttle;
        input.brake = keys.brake;
        input.steering = keys.steering;

        if (want > MAX_TICKS_PER_FRAME) {
            want = MAX_TICKS_PER_FRAME;
        }
#ifdef _WIN32
        if (keys.shift != 0) {
            shift = keys.shift;
        }
        if (g_pause.open || keys.reset) {
            shift = 0;
        }
        if (g_pause.open) {
            want = 0;
        }
#endif
        for (i = 0; i < want; i++) {
#ifdef _WIN32
            int64_t step_us;

            if (!g_replaying) {
                if (shift != 0 && vrx_race_shift(race, shift)) {
                    vrx_replay_record_shift(&g_replay, shift);
                }
                shift = 0;
                vrx_replay_record(&g_replay, &input);
            } else if (!vrx_replay_next(&g_replay, &input)) {
                replay_over = 1;
                break;
            } else {
                (void)vrx_race_shift(race, vrx_replay_shift(&g_replay));
            }
            step_us = pc_now_us();
            vrx_race_step_telemetry(race, &input, &wheel_telemetry);
            g_physics_us += pc_now_us() - step_us;
            g_physics_ticks++;
            scene_prev = scene_now;
            scene_from_sim(&scene_now, sim_p);
            if (g_tv_cut) {
                /* A cut, not a swing from one camera to the next. */
                vrx_render_scene cut = scene_now;

                memcpy(cut.car_position, scene_prev.car_position,
                       sizeof cut.car_position);
                scene_prev = cut;
            }
            opponents_from_race(race, 1);
            if (!g_replaying) {
                pc_ghost_tick(race);
                if (g_time_trial &&
                    race->last_event[0] == VRX_LAP_EVENT_COMPLETED &&
                    (g_trial_best == 0 || lap_p->last_ticks < g_trial_best)) {
                    g_trial_best = lap_p->last_ticks;
                }
            }
#else
            vrx_race_step(race, &input);
#endif
            if (race->last_event[0] == VRX_LAP_EVENT_COMPLETED) {
                printf("lap %u: %.2f s (best %.2f s), place %u/%u\n",
                       (unsigned)lap_p->laps_completed,
                       (double)lap_p->last_ticks / VRX_SIM_HZ,
                       (double)lap_p->best_ticks / VRX_SIM_HZ,
                       (unsigned)race->position[0],
                       (unsigned)race->car_count);
            }
            if (race->phase == VRX_RACE_FINISHED &&
                race->finish_tick[0] == sim_p->tick) {
                printf("finished: place %u of %u (R for a new race)\n",
                       (unsigned)race->finish_place[0],
                       (unsigned)race->car_count);
            }
            if (sim_p->tick - last_telemetry_tick >= TELEMETRY_EVERY) {
                telemetry(sim_p);
                last_telemetry_tick = sim_p->tick;
            }
        }
#ifdef _WIN32
        if (!g_pause.open) {
            sound_from_race(race);
        }
        /* Render every driver iteration, blended between the last two
         * ticks (D-S3-50): the display rarely runs at exactly 60 Hz, and
         * repeating whole ticks unevenly shows as judder in turns. The
         * picture is one tick (17 ms) behind the sim. */
        if (have_window) {
            vrx_render_scene scene;
            float blend = (float)(tick_time % 50000) / 50000.0f;
            int k;

            vrx_render_scene_lerp(&scene_prev, &scene_now, blend, &scene);
            for (k = 0; k + 1 < race->car_count; k++) {
                vrx_render_scene_lerp(&g_opp_prev[k], &g_opp_now[k], blend,
                                      &g_opp_draw[k]);
            }
            vrx_render_set_opponents(g_opp_draw, race->car_count - 1);
            shadows_from_race(race, &scene);
            vrx_night_cars(&scene, g_opp_draw, race->car_count - 1,
                           view_is_overview() && !g_replaying);
            pc_ghost_scene(&scene, blend);
            vrx_render_frame(&scene, g_render_fb, &g_render_timings);
            rain_draw(&scene, race, (int)want);
            if (g_replaying) {
                replay_prompt_draw();
            } else {
                vrx_hud_draw(g_render_fb, sim_p, lap_p);
                vrx_hud_draw_race(g_render_fb, race);
                reversed_draw(race);
                pc_ghost_hud(g_render_fb, race);
            }
            if (menus && !g_replaying) {
                race_prompt_draw(race);
            }
            if (view_is_overview() && !g_replaying) {
                vrx_overview_marker_draw(g_render_fb, &g_overview,
                                         scene.car_position);
            }
            if (debug_view) {
                vrx_debug_view_draw(g_render_fb, sim_p, &wheel_telemetry,
                                    &g_perf, &render_memory);
            }
            if (g_pause.open) {
                pause_draw();
            }
            pc_render_present(g_render_fb);
            render_dump_timings();
            perf_frame_done();
        }
#endif
        if (want == 0) {
            pc_sleep_ms(1);
        }
    }

    pc_kb_done();
#ifdef _WIN32
    vrx_render_shutdown();
    pc_sound_shutdown();
    pc_render_shutdown();
#endif
    printf("quit: %u ticks (%lld ms wall)\n",
           sim_p->tick, (long long)((pc_now_us() - start_us) / 1000));
    return 0;
}