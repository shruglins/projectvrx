/* Game loop (S4-3). See sat_game.h. */

#include "sat_game.h"

#include <yaul.h>

#include <stdio.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "ai/vrx_replay.h"
#include "audio/vrx_sound.h"
#include "career/vrx_career.h"
#include "core/vrx_determinism.h"
#include "core/vrx_options.h"
#include "core/vrx_prof.h"
#include "graphics/vrx_camera_fx.h"
#include "graphics/vrx_camera_mode.h"
#include "graphics/vrx_camera_top_fx.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_overview_fx.h"
#include "graphics/vrx_pause.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_road_quads.h"
#include "graphics/vrx_tv_camera.h"
#include "sat_cd.h"
#include "sat_check.h"
#include "sat_host.h"
#include "sat_hud.h"
#include "sat_irq.h"
#include "sat_lwram.h"
#include "sat_menu.h"
#include "sat_rain.h"
#include "sat_save.h"
#include "sat_sky.h"
#include "sat_slave.h"
#include "sat_sound.h"
#include "sat_time.h"
#include "sat_video.h"
#include "world/vrx_circuits.h"
#include "world/vrx_lap.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"
#include "world/vrx_weather.h"

#define BLANKS_PER_FRAME 2u
#define MAX_TICKS        8u         /* per picture, as on the PC; beyond it
                                     * the game slows down */
#define STEER_LOCK       ((fx32)2048) /* turn units, as on the PC */
#define TOP_MARKS_BACK   10 /* segments (about 19 m): road marks behind the
                             * car under the top-down camera */

typedef struct pad_state {
    vrx_sim_input input;
    bool reset; /* START, pressed since the last frame */
    bool check; /* pressed since the last frame */
    bool times; /* X with L held, pressed since the last frame */
    bool car;   /* Y: next car model, pressed since the last frame */
    bool circuit; /* Y with L held: next circuit, pressed since the last */
    bool look_back; /* R, Z or X held */
    bool camera;  /* L alone: next camera, released since the last frame */
    vrx_menu_input menu; /* the pre-race menus: D-pad, A/C/START, B */
} pad_state;

/* What the time of a picture goes into. VDP1 draws beside the CPU, and so
 * does the second CPU, which runs the physics (D-S5-33). */
typedef enum stage {
    STAGE_INPUT,   /* pad, or the test driver */
    STAGE_SOUND,   /* what is heard, and the SCSP */
    STAGE_PHYSICS, /* waiting for the second CPU, cars or ticks; in the
                    * driven-laps check all ticks, on this CPU */
    STAGE_ROAD,    /* camera, view and road quads */
    STAGE_OBJECTS, /* cars and scenery, sorting */
    STAGE_COMMANDS, /* VDP1 command table and its transfer */
    STAGE_HUD,
    STAGE_ALL,     /* the whole CPU work */
    STAGE_VDP1,
    STAGE_CPU2,    /* the second CPU's job: cars, ticks and test driver */
    STAGE_COUNT
} stage;

static const char *const g_stage_name[STAGE_COUNT] = {
    "input", "sound", "physics", "road", "objects", "commands", "HUD", "all", "VDP1",
    "CPU 2"
};

typedef struct frame_stats {
    uint32_t frames, late, dropped_ticks; /* late: more than two ticks due */
    uint32_t max_ticks;
    uint32_t quads, quads_max, quads_dropped;
    uint32_t last[STAGE_COUNT], max[STAGE_COUNT]; /* timer counts */
    uint32_t worst[STAGE_COUNT];          /* of the slowest picture */
    uint32_t worst_frame, worst_ticks, worst_segment;
    uint32_t sum_us[STAGE_COUNT];
} frame_stats;

/* Cars beside the player's in the load test, 8 m apart on the same line. */
#define MAX_EXTRA_CARS 5
#define EXTRA_CAR_TICKS 45

/* S5-5 (D-S5-18): the game is a race of six from the grid, player at the
 * back. The driven-laps check runs a race of one car, which is the S4
 * game bit for bit. */
#define RACE_CARS 6

/* One physics step, written by whichever CPU runs the ticks. Uncached, so
 * the other CPU reads what is in memory. */
typedef struct step_stats {
    uint32_t tick_max, tick_sum_us;
#ifdef VRX_PROF_HEADER
    uint32_t parts[VRX_PROF_COUNT]; /* of the slowest step */
#endif
} step_stats;

/* The second CPU's job (D-S5-33): the cars of the picture (D-SFD-2), then up
 * to `ticks` race ticks, with the pad input or, with `driver`, the test
 * driver; they stop early at `end`. */
typedef enum job_stop { STOP_NEVER, STOP_TICK, STOP_FINISH } job_stop;
typedef struct physics_job {
    uint32_t ticks, end;
    uint8_t stop;
    bool driver;
    bool record; /* the input goes into g_replay */
    bool replay; /* the input comes from it, up to its end */
    vrx_sim_input input;
} physics_job;

static volatile uint32_t g_blanks;
static uint32_t g_last_blank;
/* While a job runs, g_race is the second CPU's; this CPU draws g_shown, a
 * copy taken when the job before ended. So the picture shows the race one
 * picture late, and the physics of the next picture runs beside it. */
static vrx_race g_race;
static vrx_race g_shown;
/* The last race driven with the pad (D-CRR-13). The second CPU writes and
 * reads it tick by tick, this one starts it: uncached, so no purges. */
static SAT_LWRAM_UNCACHED vrx_replay g_replay;
static bool g_replay_over __uncached; /* the job came to its end */
static bool g_recording; /* the pad races, not the runner's */
static bool g_replaying;
static vrx_tv_cameras g_tv;
static int g_last_place, g_last_cars; /* of that race, for the menu */
static vrx_sound g_sound;
#define g_sim (g_race.player)  /* car 0 */
#define g_lap (g_race.lap[0])
#define g_shown_sim (g_shown.player)
#define g_shown_lap (g_shown.lap[0])
static physics_job g_job;     /* written here, read there after a purge */
static bool g_job_out;        /* a job has started and not been waited for */
static volatile uint32_t g_job_counts __uncached; /* its timer counts */
/* The cars of the picture in progress (D-SFD-2). The second CPU draws them
 * before it runs the ticks, so this one, busy with the road and the scenery
 * meanwhile, does not wait for the physics. */
#define CAR_QUADS 400 /* six buggies take up to 245 */
static vrx_quad g_car_quads[CAR_QUADS] __aligned(4);
static vrx_cars_apart g_cars;
static volatile bool g_cars_done __uncached;
static bool g_prepared; /* picture_prepare done, draw_world to come */
static vrx_view g_view;
static step_stats g_steps __uncached;
static vrx_render_scene g_opp_scene[VRX_RACE_MAX_OPPONENTS];
static vrx_car_spin g_opp_spin[VRX_RACE_MAX_OPPONENTS];
static vrx_render_scene g_scene;
static vrx_chase_camera_fx g_camera;
/* The camera list of the PC (D-CAMSW-1), pad L. */
static int g_camera_mode = VRX_CAMERA_CHASE;
static bool g_look_back; /* the chase camera looks back (D-CRR-11) */
static vrx_top_camera_fx g_top_camera;
static vrx_overview_fx g_overview_fit[VRX_OVERVIEW_STYLE_COUNT]; /* of the
                                  * loaded circuit; valid 0 = not yet */
static const vrx_overview_fx *g_overview;
static vrx_car_spin g_spin;
static frame_stats g_stats;
static uint32_t g_ticks_due; /* in this picture */
static uint32_t g_stage_counts[STAGE_COUNT]; /* picture in progress */
#ifdef VRX_PROF_HEADER
uint32_t sat_prof_counts[2][VRX_PROF_COUNT];
int sat_prof_part[2];
uint16_t sat_prof_start[2];
static uint32_t g_cpu2_parts[VRX_PROF_COUNT]; /* jobs ended this picture */
static struct {
    uint32_t sum_us[VRX_PROF_COUNT], max[VRX_PROF_COUNT];
    uint32_t worst[VRX_PROF_COUNT]; /* of the slowest picture */
} g_parts;
#endif
static uint16_t g_all_start;
static bool g_show_times;
static int g_car_model;   /* the player's vrx_car_model_id */
static int g_circuit;     /* vrx_circuit_id, the test circuit at boot */
static int g_night;       /* picked last; game_init applies it (D-NGT-5) */
static int g_weather;     /* vrx_weather of the arcade races, D-RAIN-6 */
static int g_name_frames; /* pictures the name stays on screen */
static int g_line_chars;  /* letters on the top line, for the box behind it */

/* Career mode (D-CRR-4). Only the first CPU uses it. */
static vrx_career g_career;
static bool g_career_race; /* this race is the career's next one */
static bool g_prompt;      /* finished: the top line says how to go on */
static vrx_pause g_pause;  /* D-PAU-1 */
static vrx_options g_options; /* D-OPT-1 */

static vrx_sim_state g_extra[MAX_EXTRA_CARS];
static vrx_car_spin g_extra_spin[MAX_EXTRA_CARS];
static int g_extra_count;

static SAT_IRQ_BODY void blank_in(void)
{
    g_blanks++;
    sat_rain_blank();
    sat_video_blank_in();
}

static void on_blank_in(void *work)
{
    (void)work;
    sat_irq_run(blank_in);
}

static volatile bool g_pad_hold; /* no pad requests: career_store */

static SAT_IRQ_BODY void blank_out(void)
{
    sat_video_blank_out();
    if (!g_pad_hold) {
        smpc_peripheral_intback_issue();
    }
}

static void on_blank_out(void *work)
{
    (void)work;
    sat_irq_run(blank_out);
}

static void pad_read(pad_state *out)
{
    static bool was_start, was_x, was_y, was_right, was_l, l_alone;
    smpc_peripheral_digital_t pad;
    bool start, x, y, right, l;

    smpc_peripheral_process();
    smpc_peripheral_digital_port(1, &pad);
    if (!pad.connected) {
        pad.pressed.raw = 0;
    }
    out->input.throttle =
        pad.pressed.button.a || pad.pressed.button.c ? VRX_ONE : VRX_ZERO;
    out->input.brake = pad.pressed.button.b ? VRX_ONE : VRX_ZERO;
    out->input.steering = VRX_ZERO;
    if (pad.pressed.button.left && !pad.pressed.button.right) {
        out->input.steering = -STEER_LOCK;
    } else if (pad.pressed.button.right && !pad.pressed.button.left) {
        out->input.steering = STEER_LOCK;
    }
    start = pad.pressed.button.start;
    x = pad.pressed.button.x;
    y = pad.pressed.button.y;
    /* The right shoulder button of a modern pad is Z in Ymir, its right
     * trigger R: both do the same. L held makes it the determinism check,
     * which ends the race, so not a single button. */
    right = pad.pressed.button.z || pad.pressed.button.r;
    out->car = y && !was_y && !pad.pressed.button.l;
    out->circuit = y && !was_y && pad.pressed.button.l;
    out->look_back = (right || x) && !pad.pressed.button.l;
    out->reset = start && !was_start;
    out->check = right && !was_right && pad.pressed.button.l;
    out->times = x && !was_x && pad.pressed.button.l;
    /* L on its own (D-CAMSW-1): the next camera when it is let go, unless
     * another button of the L pairs was pressed while it was held. */
    l = pad.pressed.button.l;
    l_alone = (l && !was_l) || (l_alone && !right);
    l_alone = l_alone && !x && !y;
    out->camera = !l && was_l && l_alone;
    l_alone = l_alone && l;
    was_l = l;
    was_start = start;
    was_x = x;
    was_y = y;
    was_right = right;
    {
        static uint16_t was_menu;
        uint16_t now = (uint16_t)(
            (pad.pressed.button.up ? 1u : 0u) |
            (pad.pressed.button.down ? 2u : 0u) |
            (pad.pressed.button.left ? 4u : 0u) |
            (pad.pressed.button.right ? 8u : 0u) |
            (pad.pressed.button.a || pad.pressed.button.c ||
                     pad.pressed.button.start
                 ? 16u
                 : 0u) |
            (pad.pressed.button.b ? 32u : 0u));
        uint16_t edge = (uint16_t)(now & ~was_menu);

        out->menu.up = (edge & 1u) != 0;
        out->menu.down = (edge & 2u) != 0;
        out->menu.left = (edge & 4u) != 0;
        out->menu.right = (edge & 8u) != 0;
        out->menu.confirm = (edge & 16u) != 0;
        out->menu.back = (edge & 32u) != 0;
        was_menu = now;
    }
}

/* The time since *start belongs to `what`; the next stage starts now. */
static void stage_end(stage what, uint16_t *start)
{
    uint16_t now = sat_time_now();

    g_stage_counts[what] += (uint16_t)(now - *start);
    *start = now;
}

static void draw_hud(void)
{
    uint16_t start = sat_time_now();
    vrx_hud_values hud;
    vrx_hud_race race;

    vrx_hud_values_get(&hud, &g_shown_sim, &g_shown_lap);
    vrx_hud_race_get(&race, &g_shown);
    /* The stage times (L + X) are text in the same corner. */
    sat_hud_update(&hud, &race, !g_show_times);
    sat_hud_pause(&g_pause);
    stage_end(STAGE_HUD, &start);
}

/* The race as it is now becomes the picture's. Only with no job running. */
static void shown_update(void)
{
    memcpy(&g_shown, &g_race, sizeof g_shown);
}

/* The shown race to the SCSP. Before the drawing, so that no transfer to the
 * VDPs is in the way (D-SND-8). */
static void sound_race(void)
{
    uint16_t start = sat_time_now();

    vrx_sound_race(&g_sound, &g_shown);
    sat_sound_update(&g_sound);
    stage_end(STAGE_SOUND, &start);
}

/* Once, before the first use: the runner commands skip the menus. */
static void sound_ready(void)
{
    static bool ready;

    if (!ready) {
        vrx_sound_init(&g_sound);
        ready = true;
    }
}

static void sound_off(void)
{
    vrx_sound_silence(&g_sound);
    sat_sound_update(&g_sound);
}

/* A race begins: the other song. A replay has the one of its race. */
static void music_start(void)
{
    static int song = SAT_SONGS - 1;

    if (!g_replaying) {
        song = (song + 1) % SAT_SONGS;
    }
    sat_music_play(song);
}

/* Wait for the second CPU's job, if one runs; then g_race is this CPU's to
 * read and change again. */
static void physics_wait(void)
{
    uint16_t start;

    if (!g_job_out) {
        return;
    }
    start = sat_time_now();
    sat_slave_wait();
    g_job_out = false;
    stage_end(STAGE_PHYSICS, &start);
    stage_end(STAGE_ALL, &g_all_start);
    g_stage_counts[STAGE_CPU2] += g_job_counts;
    /* This CPU may still hold the race as it was before the job. */
    cpu_cache_area_purge(&g_race, sizeof g_race);
#ifdef VRX_PROF_HEADER
    {
        int i;

        cpu_cache_area_purge(sat_prof_counts[1], sizeof sat_prof_counts[1]);
        for (i = 0; i < VRX_PROF_COUNT; i++) {
            g_cpu2_parts[i] += sat_prof_counts[1][i];
            sat_prof_counts[1][i] = 0;
        }
    }
#endif
}

/* A new race of `cars` on the grid, the player in the last place; with
 * `laps` 0 one car at the origin, the start line of circuit v1. */
static void race_begin(int cars, int laps)
{
    /* physics numbers of each car (buggy-1, D-BUG-2): the player's car,
     * then the opponents' models in turn, as they are drawn */
    uint8_t car[VRX_RACE_MAX_CARS];

    if (g_career_race) {
        /* its own cars, upgrades and damage (D-CRR-4) */
        vrx_career_race_start(&g_career, &g_race);
        g_car_model = g_race.player.vehicle.car;
        memset(g_opp_spin, 0, sizeof g_opp_spin);
        return;
    }
    /* a car the circuit allows (buggy-5, D-BUG-5: Sidewinder = buggy);
     * buggies all round on the Sidewinder (buggy-6, D-BUG-6) */
    g_car_model = vrx_circuit_race_cars(g_circuit, g_car_model,
                                        VRX_RACE_MAX_CARS, car);
    if (laps == 0) {
        vrx_race_init_cars(&g_race, 1, car);
    } else {
        vrx_race_start_cars(&g_race, cars, cars - 1, laps, car);
    }
    memset(g_opp_spin, 0, sizeof g_opp_spin);
}

static bool camera_is_overview(void)
{
    return !g_replaying && (g_camera_mode == VRX_CAMERA_CIRCUIT ||
                            g_camera_mode == VRX_CAMERA_MAP);
}

/* The whole-circuit camera fitted to the loaded circuit (D-CAMSW-3), in the
 * picture between the name line at the top and the HUD panel. Each style
 * once per race: it looks at every segment twelve times (0.13 s on the
 * test circuit, 0.23 s on the figure 8, one late picture). */
static void camera_prepare(void)
{
    static const vrx_overview_band band = {
        (fx32)(65536 * 95 / 100),
        (fx32)(65536 * (VRX_QUADS_CENTER_Y - 14) / VRX_QUADS_FOCAL_Y),
        (fx32)(65536 * (VRX_QUADS_CENTER_Y - (VRX_QUADS_HEIGHT - 44)) /
               VRX_QUADS_FOCAL_Y)
    };

    int style = g_camera_mode == VRX_CAMERA_MAP ? VRX_OVERVIEW_STRAIGHT
                                                : VRX_OVERVIEW_TILTED;

    vrx_chase_camera_fx_reset(&g_camera);
    vrx_top_camera_fx_reset(&g_top_camera);
    g_overview = &g_overview_fit[style];
    if (camera_is_overview() && !g_overview_fit[style].valid) {
        vrx_overview_fx_fit(&g_overview_fit[style], style, &band);
    }
}

/* The camera fields of g_scene for the shown race. */
static void camera_update(void)
{
    if (g_replaying && g_tv.count > 0) {
        (void)vrx_tv_cameras_update(&g_tv, &g_shown_sim, &g_scene);
        return;
    }
    switch (g_camera_mode) {
    case VRX_CAMERA_TOP_NORTH:
    case VRX_CAMERA_TOP_TURN:
        vrx_top_camera_fx_update(&g_top_camera, &g_shown_sim,
                                 g_camera_mode == VRX_CAMERA_TOP_TURN
                                     ? VRX_TOP_ROTATE
                                     : VRX_TOP_FIXED,
                                 &g_scene);
        break;
    case VRX_CAMERA_CIRCUIT:
    case VRX_CAMERA_MAP:
        vrx_overview_fx_apply(g_overview, &g_scene);
        break;
    default:
        vrx_chase_camera_fx_update(&g_camera, &g_shown_sim, &g_scene);
        if (g_look_back) {
            vrx_camera_look_back(&g_scene);
        }
        break;
    }
}

/* Over the whole-circuit views the cars are a few pixels long: a yellow
 * arrow points down at the player's (D-CAMSW-3). Drawn last. */
static void player_marker(vrx_quad_list *list, const vrx_view *view)
{
    vrx_view_vertex car, tip, left, right;
    int u = 1 << vrx_quads_double;

    vrx_view_point(view, g_scene.car_position[0],
                   g_scene.car_position[1] + VRX_ONE,
                   g_scene.car_position[2], &car);
    if (car.code != 0) {
        return; /* off the picture */
    }
    tip = car;
    tip.sy = (int16_t)(car.sy - 4 * u);
    left = car;
    left.sx = (int16_t)(car.sx - 5 * u);
    left.sy = (int16_t)(car.sy - 13 * u);
    right = left;
    right.sx = (int16_t)(car.sx + 5 * u);
    vrx_quad_add(list, &tip, &left, &right, &right,
                 (uint16_t)VRX_COLOR_MENU_YELLOW);
}

/* Only with no job running. */
static void stats_clear(void)
{
    g_stats = (frame_stats){ 0 };
    memset(g_stage_counts, 0, sizeof g_stage_counts);
    memset((void *)&g_steps, 0, sizeof g_steps);
#ifdef VRX_PROF_HEADER
    memset(&g_parts, 0, sizeof g_parts);
    memset(sat_prof_counts, 0, sizeof sat_prof_counts);
    memset(g_cpu2_parts, 0, sizeof g_cpu2_parts);
#endif
}

static int night_next(void)
{
    return g_night && vrx_night_circuit(g_circuit);
}

/* The weather of the next race: the replay's, the career's, or the one
 * picked (dry for the runner, unless its command says otherwise). Night races
 * are dry (D-NGT-7). */
static int weather_next(void)
{
    if (g_replaying) {
        return g_replay.weather;
    }
    return g_career_race   ? vrx_career_weather(&g_career, g_career.races)
           : night_next() ? VRX_WEATHER_DRY
                          : g_weather;
}

/* Which way round the next race goes (D-REV-3): the replay's, the career's;
 * arcade races go forwards here. */
static int reversed_next(void)
{
    return g_replaying     ? g_replay.reversed
           : g_career_race ? vrx_career_reversed(g_career.races)
                           : 0;
}

/* The text layer for the stage times: always there but in high-res, where
 * its letters are half as large. */
static void times_layer(void)
{
    vdp2_scrn_disp_t layers = vdp2_scrn_display_get();

    if (vrx_quads_double) {
        vdp2_scrn_display_set(g_show_times
                                  ? layers | VDP2_SCRN_DISPTP_NBG3
                                  : layers & ~VDP2_SCRN_DISPTP_NBG3);
    }
}

/* The circuit and the race on it, a new one or the replay's; everything a
 * picture needs. Loads g_circuit too: the determinism check leaves another
 * one. */
static void game_init(int cars, int laps)
{
    physics_wait();
    sound_ready();
    vrx_weather_set(weather_next()); /* the road takes its grip from it */
    vrx_circuit_load_direction(g_circuit, reversed_next());
    vrx_night_set(night_next()); /* before the colours */
    sat_video_high_res(g_options.high_res != 0); /* menus are 352x240 */
    sat_video_colors();
    sat_sky_colors();
    if (g_replaying) {
        vrx_replay_rewind(&g_replay, &g_race);
        memset(g_opp_spin, 0, sizeof g_opp_spin);
        vrx_tv_cameras_place(&g_tv);
    } else {
        race_begin(cars, laps);
    }
    memset(g_overview_fit, 0, sizeof g_overview_fit); /* fit again */
    shown_update();
    vrx_night_init(g_circuit);
    vrx_road_quads_init();
    vrx_road_marks_init_circuit(vrx_circuit_get(g_circuit)->road_marks,
                                vrx_circuit_get(g_circuit)->features,
                                vrx_circuit_get(g_circuit)->feature_count);
    (void)vrx_car_model_get(0); /* builds the models now, not in a picture */
    g_spin = (vrx_car_spin){ 0 };
    g_prompt = false;
    g_pause.open = 0;
    camera_prepare();
    dbgio_puts("\x1b[H\x1b[2J");
    g_line_chars = 0;
    dbgio_flush();
    sat_hud_init();
    draw_hud();
    sat_hud_show(!g_replaying);
    times_layer();
    sat_rain_start();
    stats_clear();
    vdp_sync_vblank_in_set(on_blank_in, NULL);
    vdp_sync_vblank_out_set(on_blank_out, NULL);
    g_last_blank = g_blanks;
}

/* Wait for the next picture's turn; returns the ticks due. */
static uint32_t frame_begin(void)
{
    uint32_t due;

    while (g_blanks - g_last_blank < BLANKS_PER_FRAME) {
    }
    due = g_blanks - g_last_blank;
    g_last_blank += due;
    g_stats.frames++;
    g_stats.late += due > BLANKS_PER_FRAME;
    if (due > MAX_TICKS) {
        g_stats.dropped_ticks += due - MAX_TICKS;
        due = MAX_TICKS;
    }
    g_stats.max_ticks = due > g_stats.max_ticks ? due : g_stats.max_ticks;
    g_all_start = sat_time_now();
    g_ticks_due = due;
    return due;
}

/* One race tick, on either CPU: every car, contact and laps. */
static vrx_lap_event race_tick(const vrx_sim_input *input)
{
    uint16_t start = sat_time_now();
    uint32_t counts;
#ifdef VRX_PROF_HEADER
    uint32_t *prof = sat_prof_counts[sat_prof_cpu()];
    uint32_t before[VRX_PROF_COUNT];
    int i;

    memcpy(before, prof, sizeof before);
#endif
    vrx_race_step(&g_race, input);
    counts = sat_time_since(start);
#ifdef VRX_PROF_HEADER
    for (i = 0; i < VRX_PROF_COUNT && counts > g_steps.tick_max; i++) {
        g_steps.parts[i] = prof[i] - before[i];
    }
#endif
    g_steps.tick_sum_us += sat_time_us(counts);
    if (counts > g_steps.tick_max) {
        g_steps.tick_max = counts;
    }
    return g_race.last_event[0];
}

/* One tick on this CPU (the driven-laps check). */
static vrx_lap_event tick(const vrx_sim_input *input)
{
    uint16_t start = sat_time_now();
    vrx_lap_event event = race_tick(input);

    stage_end(STAGE_PHYSICS, &start);
    /* In parts: the timer wraps after 78 ms, which many ticks can take. */
    stage_end(STAGE_ALL, &g_all_start);
    return event;
}

static bool race_going(const vrx_race *r, int stop, uint32_t end)
{
    switch (stop) {
    case STOP_TICK:
        return r->player.tick < end;
    case STOP_FINISH:
        return r->phase != VRX_RACE_FINISHED;
    default:
        return true;
    }
}

/* The cars, on either CPU. */
static void cars_draw(void)
{
    vrx_cars_apart_draw(&g_cars, &g_view, &g_scene, &g_spin);
}

/* The job, on the second CPU. */
static void job_run(void)
{
    uint32_t n = g_job.ticks, counts;
    uint16_t cars_start = sat_time_now();
#ifdef VRX_PROF_HEADER
    sat_prof_part[1] = VRX_PROF_NONE;
    sat_prof_start[1] = sat_time_now();
#endif
    cars_draw();
    SAT_COMPILER_BARRIER();
    g_cars_done = true;
    counts = sat_time_since(cars_start);
    while (n-- > 0 && race_going(&g_race, g_job.stop, g_job.end)) {
        uint16_t start = sat_time_now();
        vrx_sim_input input = g_job.input;

        if (g_job.driver) {
            vrx_determinism_drive(&g_sim, &input);
        }
        if (g_job.replay && !vrx_replay_next(&g_replay, &input)) {
            g_replay_over = true;
            break;
        }
        if (g_job.record) {
            vrx_replay_record(&g_replay, &input);
        }
        (void)race_tick(&input);
        counts += sat_time_since(start);
    }
#ifdef VRX_PROF_HEADER
    (void)vrx_prof_enter(VRX_PROF_NONE);
#endif
    g_job_counts = counts;
}

/* Load test: the cars beside the player's, not sorted against the rest. */
static void draw_extra_cars(vrx_quad_list *list, const vrx_view *view)
{
    static vrx_render_scene scene;
    int i;

    for (i = g_extra_count - 1; i >= 0; i--) {
        vrx_scene_set_car(&scene, &g_extra[i]);
        scene.car_model = (g_car_model + 1 + i) % VRX_CAR_SALOON_COUNT;
        scene.flat_shading = 1;
        vrx_car_spin_update(&g_extra_spin[i], &scene);
        vrx_car_quads_add(list, view, &scene, &g_extra_spin[i]);
    }
}

/* The segment the drawing order starts from: the car's, or for a camera of
 * the replay the one it stands beside. */
static int near_segment(void)
{
    return g_replaying && g_tv.count > 0 ? g_tv.shot[g_tv.active].segment
                                         : g_shown_sim.track_hint;
}

/* The camera looks back along the lap. */
static bool looks_back(void)
{
    if (g_replaying && g_tv.count > 0) {
        int n = vrx_track_get()->header.segment_count;
        int d = g_shown_sim.track_hint - near_segment();

        d += d < 0 ? n : 0;
        return d > n / 2;
    }
    return g_look_back && g_camera_mode == VRX_CAMERA_CHASE;
}

/* A dark box behind the text of the top line, which clouds would hide
 * (D-SKY-1). VDP1, just under the text layer; added last. */
static void line_box(vrx_quad_list *list)
{
    static const vrx_view_vertex zero;
    vrx_view_vertex a = zero, b = zero, c = zero, d = zero;

    if (g_line_chars == 0 || g_show_times || vrx_quads_double) {
        return;
    }
    /* The text starts in the second column; 8 pixels a letter. */
    a.sx = d.sx = 4;
    b.sx = c.sx = (int16_t)(8 + 8 * g_line_chars + 3);
    c.sy = d.sy = 9;
    (void)vrx_quad_add(list, &a, &b, &c, &d, (uint16_t)VRX_COLOR_MENU_BLACK);
}

/* What both CPUs need to draw g_shown: the camera, and every car's place and
 * wheels. */
static void picture_prepare(void)
{
    uint16_t start = sat_time_now();
    int i, n = g_shown.car_count - 1;

    vrx_scene_set_car(&g_scene, &g_shown_sim);
    g_scene.car_model = g_car_model;
    g_scene.flat_shading = 1;
    camera_update();
    vrx_view_set(&g_view, &g_scene);
    g_view.far = camera_is_overview();
    g_view.back = looks_back();
    for (i = 0; i < n; i++) {
        vrx_scene_set_body(&g_opp_scene[i], vrx_race_body(&g_shown, i + 1),
                           g_shown_sim.tick);
        /* Each drawn as its physics number (buggy-6). */
        g_opp_scene[i].car_model = vrx_race_body(&g_shown, i + 1)->car;
        g_opp_scene[i].flat_shading = 1;
        g_opp_scene[i].car_braking = vrx_race_braking(&g_shown, i + 1);
        vrx_car_spin_update(&g_opp_spin[i], &g_opp_scene[i]);
    }
    if (vrx_night_on) { /* the lights that fall on the cars too */
        vrx_night_cars(&g_scene, g_opp_scene, n, g_view.far);
        vrx_night_view(&g_view);
    }
    vrx_object_quads_set_opponents(g_opp_scene, g_opp_spin, n);
    vrx_car_spin_update(&g_spin, &g_scene);
    vrx_quad_list_init(&g_cars.list, g_car_quads, CAR_QUADS);
    vrx_cars_apart_begin(&g_cars, &g_view, near_segment());
    g_prepared = true;
    stage_end(STAGE_OBJECTS, &start);
}

/* Give the second CPU this picture's cars (g_shown) to draw and the next
 * `ticks` to run: the pad input for all of them, or the test driver with
 * `input` NULL. draw_world does the rest of the picture. */
static void physics_start(uint32_t ticks, const vrx_sim_input *input,
                          job_stop stop, uint32_t end)
{
    g_job.ticks = ticks;
    g_job.end = end;
    g_job.stop = (uint8_t)stop;
    g_job.driver = input == NULL && !g_replaying;
    g_job.replay = g_replaying;
    g_job.record = g_recording;
    if (input != NULL) {
        g_job.input = *input;
    }
    picture_prepare();
    g_cars_done = false;
    g_job_out = true;
    sat_slave_start(job_run);
}

/* Wait until the second CPU has drawn the cars; then g_cars is this CPU's to
 * read. */
static void cars_wait(void)
{
    while (!g_cars_done) {
    }
    SAT_COMPILER_BARRIER();
    cpu_cache_area_purge(&g_cars, sizeof g_cars);
    cpu_cache_area_purge(g_car_quads, g_cars.list.count * sizeof(vrx_quad));
}

/* The picture of g_shown: road and scenery here, the cars from the job that
 * physics_start began, or without one here too. */
static void draw_world(void)
{
    bool chase = g_replaying || g_camera_mode == VRX_CAMERA_CHASE;
    bool cars_here = !g_prepared;
    vrx_quad_list *list = sat_video_begin();
    const vrx_view *view = &g_view;
    uint16_t start;

    if (cars_here) {
        picture_prepare();
    }
    g_prepared = false;
    start = sat_time_now();
    if (cars_here) {
        cars_draw();
        stage_end(STAGE_OBJECTS, &start);
    }
    vrx_road_marks_both_ways(view->back || g_replaying);
    if (vrx_night_on) {
        vrx_night_stars_add(list, view);
    }
    sat_video_horizon(vrx_view_horizon(view));
    sat_rain_view(view, g_shown_sim.vehicle.velocity, g_ticks_due);
    if (vrx_night_on) {
        sat_sky_hide(); /* the night has its own sky and stars (D-NGT-7) */
    } else {
        sat_sky_view(view);
    }
    {
        /* Off-road marks go with the road (D-OFFM-1). */
        int n = vrx_track_get()->header.segment_count;
        int from = g_shown_sim.track_hint - TOP_MARKS_BACK;

        vrx_road_marks_begin(chase
                                 ? g_shown_sim.track_hint
                             : camera_is_overview() ? -1
                             : from < 0 ? from + n : from);
    }
    vrx_road_quads_add(list, view, near_segment());
    if (chase) {
        vrx_road_marks_quads_add(list, view, g_shown_sim.track_hint);
    } else if (!camera_is_overview()) {
        /* Top-down: the road behind the car shows too, so the window of
         * marks starts further back (D-CAMSW-2). From the whole-circuit
         * view they would be under a pixel wide: not drawn. */
        int n = vrx_track_get()->header.segment_count;
        int from = g_shown_sim.track_hint - TOP_MARKS_BACK;

        vrx_road_marks_quads_add(list, view, from < 0 ? from + n : from);
    }
    stage_end(STAGE_ROAD, &start);

    draw_extra_cars(list, view);
    vrx_object_quads_add(list, view, &g_scene, &g_spin, near_segment());
    if (camera_is_overview()) {
        player_marker(list, view);
    }
    line_box(list);
    stage_end(STAGE_OBJECTS, &start);
    if (!cars_here) {
        cars_wait();
        stage_end(STAGE_PHYSICS, &start);
    }

    g_stats.quads = list->count + g_cars.list.count;
    g_stats.quads_max =
        g_stats.quads > g_stats.quads_max ? g_stats.quads : g_stats.quads_max;
    g_stats.quads_dropped += list->dropped + g_cars.list.dropped;
    g_stage_counts[STAGE_VDP1] = sat_video_plot_time();
    g_stats.quads_dropped += sat_video_draw(&g_cars);
    stage_end(STAGE_COMMANDS, &start);
}

/* Tenths of a millisecond. */
static unsigned tenths(uint32_t us)
{
    return (unsigned)((us + 50) / 100);
}

/* Table of the stages, last picture, average and worst, in ms. */
static void show_times(void)
{
    int i;

    if (!g_show_times || g_stats.frames % 16 != 1 || g_stats.frames < 16) {
        return;
    }
    dbgio_puts("\x1b[H ms       last   avg   max\n");
    for (i = 0; i < STAGE_COUNT; i++) {
        unsigned last = tenths(sat_time_us(g_stats.last[i]));
        unsigned avg = tenths(g_stats.sum_us[i] / g_stats.frames);
        unsigned max = tenths(sat_time_us(g_stats.max[i]));

        dbgio_printf(" %-8s%3u.%u %3u.%u %3u.%u\n", g_stage_name[i],
                     last / 10, last % 10, avg / 10, avg % 10, max / 10,
                     max % 10);
    }
    dbgio_printf(" late %lu  quads %lu max %lu  \n",
                 (unsigned long)g_stats.late, (unsigned long)g_stats.quads,
                 (unsigned long)g_stats.quads_max);
    dbgio_flush();
}

/* The top line of a race. The stage times have it to themselves. */
static void line_show(const char *text)
{
    g_line_chars = (int)strlen(text);
    if (vrx_quads_double) {
        sat_hud_line(g_show_times ? "" : text, false);
    } else if (!g_show_times) {
        dbgio_printf("\x1b[H %-20s\n", text);
        dbgio_flush();
    }
}

/* The top line without a name: empty, or how to leave a finished race. */
static void prompt_show(void)
{
    line_show(g_prompt ? "START: CONTINUE" : "");
}

/* A name on the top line for two seconds. */
static void name_show(const char *name)
{
    g_name_frames = 60;
    line_show(name);
}

/* Y: the next car the circuit allows (Autobahn 3, Henry F, Bird Roadster,
 * Buggy; on the Sidewinder and Big Dukes only the buggy), and a new race with it: the
 * cars differ in their physics (buggy-5, D-BUG-5). */
static void car_next(void)
{
    g_car_model = vrx_circuit_car_for(
        g_circuit, (g_car_model + 1) % VRX_CAR_MODEL_COUNT,
        VRX_CAR_MODEL_COUNT);
    game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
    name_show(vrx_car_model_name(g_car_model));
}

/* L: the next camera (D-CAMSW-1). */
static void camera_next(void)
{
    static const char *const shown[VRX_CAMERA_MODE_COUNT] = {
        "CHASE CAMERA", "TOP DOWN", "TOP DOWN, TURNING", "WHOLE CIRCUIT",
        "CIRCUIT MAP"
    };

    g_camera_mode = vrx_camera_mode_next(g_camera_mode);
    camera_prepare();
    name_show(shown[g_camera_mode]);
}

/* L held + Y: the next circuit and a new race on it. */
static void circuit_next(void)
{
    g_circuit = (g_circuit + 1) % VRX_CIRCUIT_COUNT;
    game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
    name_show(vrx_circuit_get(g_circuit)->name);
}

/* A race driven with the pad, on the grid: with a reverse gear, and recorded
 * for the replay. Only with no job running. */
static void race_driven(void)
{
    vrx_race_set_reverse(&g_race, 1);
    vrx_replay_begin(&g_replay, &g_race, g_circuit);
    g_recording = true;
}

/* It is over: what the menu says about it. */
static void race_left(void)
{
    g_recording = false;
    g_look_back = false;
    g_last_place = g_race.finish_place[0];
    g_last_cars = g_race.car_count;
    sound_off();
}

static void name_fade(void)
{
    if (g_name_frames > 0 && --g_name_frames == 0) {
        prompt_show();
    }
}

/* Sky and ground alone, for pages of text. */
static void clear_picture(void)
{
    sound_off();
    sat_video_high_res(false);
    sat_hud_show(false);
    sat_rain_hide();
    sat_sky_hide();
    sat_video_begin();
    (void)sat_video_draw(NULL);
    sat_video_show();
    dbgio_puts("\x1b[H\x1b[2J");
    g_line_chars = 0;
}

static void frame_end(void)
{
    bool worst;
    int i;

    show_times();
    stage_end(STAGE_ALL, &g_all_start);
    worst = g_stage_counts[STAGE_ALL] > g_stats.max[STAGE_ALL];
    if (worst) {
        memcpy(g_stats.worst, g_stage_counts, sizeof g_stats.worst);
        g_stats.worst_frame = g_stats.frames;
        g_stats.worst_ticks = g_ticks_due;
        g_stats.worst_segment = (uint32_t)g_shown_sim.track_hint;
    }
#ifdef VRX_PROF_HEADER
    vrx_prof_enter(VRX_PROF_NONE); /* the rest of this picture */
    for (i = 0; i < VRX_PROF_COUNT; i++) {
        /* Both CPUs: the parts of the job that ended in this picture. */
        uint32_t counts = sat_prof_counts[0][i] + g_cpu2_parts[i];

        g_parts.sum_us[i] += sat_time_us(counts);
        g_parts.max[i] = counts > g_parts.max[i] ? counts : g_parts.max[i];
        g_parts.worst[i] = worst ? counts : g_parts.worst[i];
        sat_prof_counts[0][i] = 0;
        g_cpu2_parts[i] = 0;
    }
#endif
    for (i = 0; i < STAGE_COUNT; i++) {
        uint32_t counts = g_stage_counts[i];

        g_stats.last[i] = counts;
        g_stats.sum_us[i] += sat_time_us(counts);
        g_stats.max[i] = counts > g_stats.max[i] ? counts : g_stats.max[i];
        g_stage_counts[i] = 0;
    }
    /* Not before the first blank: the picture belongs to the second. */
    while (g_blanks == g_last_blank) {
    }
    sat_video_show();
}

/* The saved career and settings, or none; once. */
static void career_ready(void)
{
    static bool ready;

    if (!ready) {
        (void)sat_save_load(&g_career);
        (void)sat_save_load_options(&g_options);
        ready = true;
    }
}

/* Save the career, or the settings, with the pad requests stopped: the save sends commands to
 * the same chip (SMPC), and a request from the blank interrupt in the middle
 * of one could wait for ever. Only with the blank handlers installed. */
static void save_store(bool settings)
{
    uint32_t blank;

    g_pad_hold = true;
    blank = g_blanks;
    while (g_blanks - blank < 2) { /* the last request has ended */
    }
    if (settings) {
        (void)sat_save_store_options(&g_options);
    } else {
        (void)sat_save_store(&g_career);
    }
    g_pad_hold = false;
}

/* Pictures of the menu: CPU time (pad, menu, quads, text) and VDP1 time. */
typedef struct menu_times {
    uint32_t pictures, cpu_sum_us, cpu_max, vdp1_max, quads_max;
} menu_times;

/* The pre-race menus until a circuit is picked (D-MENU-1), one picture every
 * two blanks like the race. With `script` (the runner) the pad is replaced
 * by its presses, one per picture: u d l r = D-pad, a = A, b = B, '.' =
 * nothing; after the script it returns after `hold` more pictures, or when a
 * circuit is picked. The picks go to g_car_model, g_circuit and
 * g_career_race. Career mode only without a script; `open`: the main screen,
 * the career race just counted, or the arcade race just run. */
typedef enum menu_open { MENU_MAIN, MENU_RESULT, MENU_RACE_OVER } menu_open;

static void menu_run(const char *script, uint32_t hold, menu_times *times,
                     menu_open open)
{
    static vrx_menu menu;
    pad_state pad;
    uint32_t saved, saved_options;

    physics_wait();
    sat_video_high_res(false);
    sound_ready();
    sat_music_stop();
    vrx_night_set(0);
    vrx_menu_init(&menu, g_car_model, g_circuit);
    menu.night = g_night;
    vrx_menu_set_weather(&menu, g_weather);
    if (script == NULL) {
        career_ready();
        vrx_menu_set_career(&menu, &g_career);
        if (open == MENU_RESULT) {
            vrx_menu_career_result(&menu);
        } else if (open == MENU_RACE_OVER) {
            vrx_menu_race_over(&menu, g_last_place, g_last_cars);
        }
        vrx_menu_set_replay(&menu, open != MENU_MAIN);
    }
    vrx_menu_set_options(&menu, &g_options, 1);
    saved = menu.career_changes;
    saved_options = menu.option_changes;
    (void)vrx_car_model_get(0); /* builds the models now, not in a picture */
    sat_hud_show(false);
    sat_rain_hide();
    sat_sky_hide();
    dbgio_puts("\x1b[H\x1b[2J");
    g_line_chars = 0;
    dbgio_flush();
    sat_menu_init();
    vdp_sync_vblank_in_set(on_blank_in, NULL);
    vdp_sync_vblank_out_set(on_blank_out, NULL);
    g_last_blank = g_blanks;
    for (;;) {
        uint32_t due;
        uint16_t start;
        int quads;

        while (g_blanks - g_last_blank < BLANKS_PER_FRAME) {
        }
        due = g_blanks - g_last_blank;
        g_last_blank += due;
        start = sat_time_now();
        pad_read(&pad);
        if (script != NULL) {
            char c = *script;

            memset(&pad.menu, 0, sizeof pad.menu);
            pad.menu.up = c == 'u';
            pad.menu.down = c == 'd';
            pad.menu.left = c == 'l';
            pad.menu.right = c == 'r';
            pad.menu.confirm = c == 'a';
            pad.menu.back = c == 'b';
            if (c != '\0') {
                script++;
            } else if (hold-- == 0) {
                break;
            }
        }
        {
            int screen = menu.screen, cursor = menu.cursor;
            int picked = vrx_menu_update(&menu, &pad.menu);

            vrx_sound_menu(&g_sound, &menu, screen, cursor, &pad.menu);
            sat_sound_update(&g_sound);
            if (menu.career_changes != saved) {
                saved = menu.career_changes;
                save_store(false);
            }
            if (menu.option_changes != saved_options) {
                saved_options = menu.option_changes;
                save_store(true);
            }
            if (picked) {
                break;
            }
        }
        /* The selected car turns at the same pace at any picture rate. */
        menu.frames += due > 1 ? due - 1 : 0;
        quads = sat_menu_draw(&menu);
        if (times != NULL) {
            uint32_t counts = sat_time_since(start);
            uint32_t vdp1 = sat_video_plot_time();

            times->pictures++;
            times->cpu_sum_us += sat_time_us(counts);
            times->cpu_max = counts > times->cpu_max ? counts : times->cpu_max;
            times->vdp1_max = vdp1 > times->vdp1_max ? vdp1 : times->vdp1_max;
            times->quads_max = (uint32_t)quads > times->quads_max
                                   ? (uint32_t)quads
                                   : times->quads_max;
        }
        while (g_blanks == g_last_blank) {
        }
        sat_video_show();
    }
    sat_menu_done();
    g_replaying = script == NULL && menu.replay != 0;
    if (g_replaying) {
        g_circuit = g_replay.circuit; /* and the rest as it was */
        return;
    }
    g_car_model = menu.car;
    g_circuit = menu.circuit;
    g_weather = menu.weather;
    g_career_race = script == NULL && menu.career_race != 0;
    g_night = menu.night;
}

/* L held + X: the stage times on or off. */
static void times_toggle(void)
{
    g_show_times = !g_show_times;
    times_layer();
    if (vrx_quads_double) {
        sat_hud_line("", false);
    }
    dbgio_puts("\x1b[H\x1b[2J");
    g_line_chars = 0;
    dbgio_flush();
}

/* The pause menu of a race that is not over (D-PAU-1): START opens it. While
 * it is open the race gets no ticks and the pad does nothing else. RESTART
 * is done here. Returns whether QUIT was picked. Only with no job running. */
static bool race_paused(pad_state *pad, uint32_t *ticks)
{
    int cursor = g_pause.cursor, picked;

    if (!g_pause.open) {
        if (!pad->reset) {
            return false;
        }
        vrx_pause_open(&g_pause);
        sound_off();
        picked = VRX_PAUSE_NONE;
    } else {
        picked = vrx_pause_update(&g_pause, &pad->menu);
        vrx_sound_pause(&g_sound, &g_pause, cursor, picked);
        sat_sound_update(&g_sound);
    }
    pad->check = pad->times = pad->car = pad->circuit = pad->camera = false;
    pad->look_back = g_look_back;
    if (picked == VRX_PAUSE_RESTART) {
        race_begin(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
        race_driven();
    }
    if (g_pause.open) {
        *ticks = 0;
        g_ticks_due = 0; /* the rain stands still too */
    }
    return picked == VRX_PAUSE_QUIT;
}

/* The career's next race, from game_init until the player leaves it: START
 * after the finish, or 5 s, or QUIT in the pause menu, which is last place.
 * Then it is counted and saved. The cars and the circuit cannot be changed. */
static void career_race_run(void)
{
    pad_state pad;
    bool finished;

    race_driven();
    if (vrx_track_reversed()) {
        name_show("REVERSED"); /* D-REV-4 */
    }
    while (true) {
        uint32_t ticks = frame_begin();
        uint16_t input_start = sat_time_now();

        pad_read(&pad);
        stage_end(STAGE_INPUT, &input_start);
        physics_wait();
        /* No job runs from here to physics_start: g_race is this CPU's. */
        finished = g_race.phase == VRX_RACE_FINISHED;
        if (finished ? pad.reset || vrx_race_over(&g_race)
                     : race_paused(&pad, &ticks)) {
            break;
        }
        shown_update();
        if (!g_pause.open) {
            sound_race();
        }
        if (pad.times) {
            times_toggle();
            prompt_show();
        }
        if (finished && !g_prompt) {
            g_prompt = true;
            prompt_show();
        }
        if (pad.camera) {
            camera_next(); /* looks only: the race goes on */
        }
        g_look_back = pad.look_back;
        name_fade();
        physics_start(ticks, &pad.input, STOP_NEVER, 0);
        draw_world();
        draw_hud();
        frame_end();
    }
    race_left();
    vrx_career_race_end(&g_career, &g_race, !finished);
    save_store(false);
}

/* Arcade: from game_init to START after the finish, or 5 s after it, or to
 * QUIT in the pause menu. Returns whether the race was finished. */
static bool arcade_race_run(void)
{
    pad_state pad;
    bool finished;

    race_driven();
    while (true) {
        uint32_t ticks = frame_begin();
        uint16_t input_start = sat_time_now();

        pad_read(&pad);
        stage_end(STAGE_INPUT, &input_start);
        /* The ticks of the last picture are done: draw them now, while the
         * second CPU runs the ticks of this one. */
        physics_wait();
        finished = g_race.phase == VRX_RACE_FINISHED;
        if (finished ? pad.reset || vrx_race_over(&g_race) /* D-CRR-10 */
                     : race_paused(&pad, &ticks)) {
            break;
        }
        if (finished && !g_prompt) {
            g_prompt = true;
            prompt_show();
        }
        shown_update();
        if (!g_pause.open) {
            sound_race();
        }
        if (pad.check) {
            clear_picture();
            vrx_weather_set(VRX_WEATHER_DRY); /* until game_init */
            sat_check_run();
            dbgio_puts("\n START: back to the game\n");
            dbgio_flush();
            vdp2_sync();
            do {
                frame_begin();
                pad_read(&pad);
            } while (!pad.reset);
            game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
            race_driven();
            continue;
        }
        if (pad.circuit) {
            circuit_next();
            race_driven();
            continue;
        }
        if (pad.times) {
            times_toggle();
        }
        if (pad.car) {
            car_next();
            race_driven();
        }
        if (pad.camera) {
            camera_next(); /* looks only: the race goes on */
        }
        g_look_back = pad.look_back;
        name_fade();
        physics_start(ticks, &pad.input, STOP_NEVER, 0);
        draw_world();
        draw_hud();
        frame_end();
    }
    race_left();
    return finished;
}

/* The last race again from the replay's cameras (D-CRR-13), to its end or to
 * START, A, B or C. Nothing is counted: the career is not touched. */
static void replay_run(void)
{
    pad_state pad;

    g_replay_over = false;
    g_show_times = false;
    if (vrx_quads_double) {
        sat_hud_line("", true); /* nothing but the line */
        sat_hud_show(true);
    }
    line_show("REPLAY   START: SKIP");
    while (true) {
        uint32_t ticks = frame_begin();
        uint16_t input_start = sat_time_now();

        pad_read(&pad);
        stage_end(STAGE_INPUT, &input_start);
        physics_wait();
        if (g_replay_over || pad.menu.confirm || pad.menu.back) {
            break;
        }
        shown_update();
        sound_race();
        physics_start(ticks, NULL, STOP_NEVER, 0);
        draw_world();
        frame_end();
    }
    sound_off();
    g_replaying = false;
}

void sat_game_run(void)
{
    menu_open open = MENU_MAIN;

    while (true) {
        menu_run(NULL, 0, NULL, open);
        game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
        music_start();
        if (g_replaying) {
            replay_run(); /* then the same menu again */
        } else if (g_career_race) {
            career_race_run();
            open = MENU_RESULT;
        } else {
            open = arcade_race_run() ? MENU_RACE_OVER : MENU_MAIN;
        }
    }
}

/* Put the extra cars on the road ahead of the player. */
static void extra_cars_init(int count)
{
    int i, t;

    g_extra_count = count > MAX_EXTRA_CARS ? MAX_EXTRA_CARS : count;
    memset(g_extra_spin, 0, sizeof g_extra_spin);
    for (i = 0; i < g_extra_count; i++) {
        vrx_sim_reset(&g_extra[i]);
        for (t = 0; t < 60 + (i + 1) * EXTRA_CAR_TICKS; t++) {
            vrx_sim_input input;

            vrx_determinism_drive(&g_extra[i], &input);
            vrx_sim_step(&g_extra[i], &input);
        }
    }
}

static void extra_cars_tick(void)
{
    uint16_t start = sat_time_now();
    int i;

    for (i = 0; i < g_extra_count; i++) {
        vrx_sim_input input;

        vrx_determinism_drive(&g_extra[i], &input);
        vrx_sim_step(&g_extra[i], &input);
    }
    stage_end(STAGE_PHYSICS, &start);
}

/* Pictures and the time of every stage, to the runner. */
static void report_stages(uint32_t ticks, uint32_t blanks, int cars)
{
    int i;

    sat_host_printf("%lu ticks in %lu blanks, %lu pictures, %lu late, "
                    "max %lu ticks, %lu dropped\n",
                    (unsigned long)ticks, (unsigned long)blanks,
                    (unsigned long)g_stats.frames, (unsigned long)g_stats.late,
                    (unsigned long)g_stats.max_ticks,
                    (unsigned long)g_stats.dropped_ticks);
    sat_host_printf("%d cars; physics step: avg %lu max %lu us\n", cars,
                    (unsigned long)(g_steps.tick_sum_us / ticks),
                    (unsigned long)sat_time_us(g_steps.tick_max));
    sat_host_printf("us per picture: avg, max, in the worst picture\n");
    for (i = 0; i < STAGE_COUNT; i++) {
        sat_host_printf(" %-8s %5lu %5lu %5lu\n", g_stage_name[i],
                        (unsigned long)(g_stats.sum_us[i] / g_stats.frames),
                        (unsigned long)sat_time_us(g_stats.max[i]),
                        (unsigned long)sat_time_us(g_stats.worst[i]));
    }
    sat_host_printf("worst picture: number %lu, %lu ticks, segment %lu\n",
                    (unsigned long)g_stats.worst_frame,
                    (unsigned long)g_stats.worst_ticks,
                    (unsigned long)g_stats.worst_segment);
    sat_host_printf("quads: max %lu, dropped %lu\n",
                    (unsigned long)g_stats.quads_max,
                    (unsigned long)g_stats.quads_dropped);
    sat_host_printf("CPU 2 stack: %lu bytes used\n",
                    (unsigned long)sat_slave_stack_used());
}

void sat_game_run_laps(int extra_cars, bool show_times_page)
{
    uint32_t blanks, hash, hud_hash = VRX_HUD_HASH_START;
    bool ok = true;

    g_show_times = show_times_page;
    g_circuit = VRX_CIRCUIT_TEST;
    vrx_circuit_load(g_circuit);
    extra_cars_init(extra_cars);
    game_init(1, 0);
    sat_host_printf("DRIVEN LAPS\n");
    blanks = g_blanks;
    while (g_lap.laps_completed < VRX_DETERMINISM_LAPS) {
        uint32_t ticks = frame_begin();

        while (ticks-- > 0 && g_lap.laps_completed < VRX_DETERMINISM_LAPS) {
            vrx_sim_input input;
            vrx_lap_event event;
            uint16_t input_start = sat_time_now();

            vrx_determinism_drive(&g_sim, &input);
            stage_end(STAGE_INPUT, &input_start);
            event = tick(&input);
            extra_cars_tick();
            if (g_sim.tick % VRX_HUD_HASH_INTERVAL == 0) {
                vrx_hud_values hud;

                vrx_hud_values_get(&hud, &g_sim, &g_lap);
                hud_hash = vrx_hud_hash(hud_hash, &hud);
            }
            if (event == VRX_LAP_EVENT_COMPLETED) {
                uint32_t want =
                    vrx_determinism_lap_ticks[g_lap.laps_completed - 1];

                ok = ok && g_lap.last_ticks == want;
                sat_host_printf("lap %u: %lu ticks, PC %lu\n",
                                g_lap.laps_completed,
                                (unsigned long)g_lap.last_ticks,
                                (unsigned long)want);
            }
        }
        shown_update(); /* one CPU here: the picture is the race as it is */
        draw_world();
        draw_hud();
        frame_end();
    }
    blanks = g_blanks - blanks;
    clear_picture();
    hash = vrx_state_hash(&g_sim);
    ok = ok && hash == vrx_determinism_laps_hash;
    sat_host_printf("state %08lx, PC %08lx\n", (unsigned long)hash,
                    (unsigned long)vrx_determinism_laps_hash);
    ok = ok && hud_hash == vrx_hud_laps_hash;
    sat_host_printf("HUD %08lx, PC %08lx\n", (unsigned long)hud_hash,
                    (unsigned long)vrx_hud_laps_hash);
    report_stages(g_sim.tick, blanks, g_extra_count + 1);
    sat_host_printf(ok ? "RESULT: SAME AS THE PC\n" : "RESULT: DIFFERENT\n");
}

/* The parts inside the engine (vrx_prof.h): a "profile" disc only. */
static void report_parts(void)
{
#ifdef VRX_PROF_HEADER
    static const char *const name[VRX_PROF_COUNT] = {
        "-", "player", "where", "drive", "traffic", "barrier", "contact",
        "laps", "search", "posts", "cars", "scenery"
    };
    int i;

    sat_host_printf("part us per picture: avg, max, in the worst picture; "
                    "in the slowest step\n");
    for (i = 1; i < VRX_PROF_COUNT; i++) {
        sat_host_printf(" %-8s %5lu %5lu %5lu  %5lu\n", name[i],
                        (unsigned long)(g_parts.sum_us[i] / g_stats.frames),
                        (unsigned long)sat_time_us(g_parts.max[i]),
                        (unsigned long)sat_time_us(g_parts.worst[i]),
                        (unsigned long)sat_time_us(g_steps.parts[i]));
    }
#endif
}

/* Is the SCSP playing? Its own view of the engine and opponent slots at the
 * end of the race, twice, 100 ms apart. */
static void sound_monitor(void)
{
    uint32_t until = g_blanks + 6;
    int i;

    sat_host_printf("SCSP slots 0-6 (position, envelope):");
    for (i = 0; i <= VRX_VOICE_OPPONENT + 1; i++) {
        sat_host_printf(" %04x", sat_sound_monitor(i));
    }
    while (g_blanks < until) {
    }
    sat_host_printf("\n                          later:");
    for (i = 0; i <= VRX_VOICE_OPPONENT + 1; i++) {
        sat_host_printf(" %04x", sat_sound_monitor(i));
    }
    sat_host_printf("\n");
}

/* Drive the race from game_init to tick `end`, or to the finish with
 * `end` 0, and report the stage times from the release on. The ticks run
 * on the second CPU, one picture ahead of the drawing (D-S5-33). */
static void race_measure(uint32_t end)
{
    job_stop stop = end != 0 ? STOP_TICK : STOP_FINISH;
    uint32_t start = 0, blanks = 0;
    bool released = false, high;

    do {
        uint32_t ticks = frame_begin();

        physics_wait();
        shown_update();
        sound_race();
        if (!released && g_race.phase != VRX_RACE_COUNTDOWN) {
            /* Measure from the release: the grid stands still before. */
            released = true;
            stats_clear();
            g_stats.frames = 1; /* this one */
            g_stats.max_ticks = ticks;
            start = g_sim.tick;
            blanks = g_last_blank - ticks;
        }
        if (race_going(&g_race, stop, end)) {
            physics_start(ticks, NULL, stop, end);
        } else {
            /* The blanks whose ticks ran; this picture only shows them. */
            blanks = g_last_blank - ticks - blanks;
        }
        draw_world();
        draw_hud();
        frame_end();
    } while (g_job_out);
    sound_monitor();
    high = vrx_quads_double != 0;
    clear_picture();
    if (high) {
        sat_host_printf("high-res: %lu fields late, %d colours\n",
                        (unsigned long)sat_video_fields_missed(),
                        sat_video_colors_used());
    }
    report_stages(g_sim.tick - start, blanks, g_race.car_count);
    sat_host_printf("sound: %lu starts, %lu bad words in sound RAM\n",
                    (unsigned long)sat_sound_starts(),
                    (unsigned long)sat_sound_loaded()->errors);
    sat_host_printf("sound: %lu of %lu bytes from the disc in %lu ms, "
                    "tries %d, checksum %08lx\n",
                    (unsigned long)sat_sound_loaded()->bytes,
                    (unsigned long)VRX_SOUND_BANK_BYTES,
                    (unsigned long)sat_sound_loaded()->ms,
                    sat_sound_loaded()->tries,
                    (unsigned long)sat_sound_checksum());
    sat_host_printf("sky: %lu of %lu bytes from the disc in %lu ms, "
                    "tries %d, %lu bad words\n",
                    (unsigned long)sat_sky_loaded()->bytes,
                    (unsigned long)SAT_SKY_BYTES,
                    (unsigned long)sat_sky_loaded()->ms,
                    sat_sky_loaded()->tries,
                    (unsigned long)sat_sky_loaded()->errors);
    report_parts();
}

/* The last lines of a race report. */
static void race_check(uint32_t want)
{
    uint32_t hash = vrx_race_hash(&g_race);

    sat_host_printf("race %08lx, PC %08lx\n", (unsigned long)hash,
                    (unsigned long)want);
    sat_host_printf(hash == want ? "RESULT: SAME AS THE PC\n"
                                 : "RESULT: DIFFERENT\n");
}

void sat_game_set_weather(int weather)
{
    g_weather = weather > 0 && weather < VRX_WEATHER_COUNT ? weather
                                                           : VRX_WEATHER_DRY;
}

void sat_game_set_high_res(bool on)
{
    g_options.high_res = on;
}

void sat_game_run_race(int circuit, unsigned seconds)
{
    uint32_t end;

    seconds = seconds == 0 ? 15 : seconds;
    g_circuit = circuit;
    game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
    end = g_race.go_tick + seconds * VRX_SIM_HZ;
    sat_host_printf("RACE START, %s%s, %u s\n",
                    vrx_circuit_get(circuit)->name,
                    vrx_night_on ? " at night" : "", seconds);
    music_start();
    race_measure(end);
    sat_cd_begin(500);
    sat_host_printf("music: track %d playing\n", sat_cd_playing());
    if (end != VRX_DETERMINISM_RACE_TICKS || vrx_weather_get() != VRX_WEATHER_DRY) {
        sat_host_printf("race %08lx\nRESULT: DONE, no PC result for this "
                        "length or weather\n", (unsigned long)vrx_race_hash(&g_race));
        return;
    }
    race_check(circuit == VRX_CIRCUIT_OFFROAD_8
                   ? vrx_determinism_offroad_race_hash
                   : circuit == VRX_CIRCUIT_SIDEWINDER
                         ? vrx_determinism_sidewinder_race_hash
                   : circuit == VRX_CIRCUIT_MAPLE_VALLEY
                         ? vrx_determinism_maple_race_hash
                   : circuit == VRX_CIRCUIT_TRIAL_MOUNTAIN
                         ? vrx_determinism_trial_race_hash
                   : circuit == VRX_CIRCUIT_BIG_DUKES
                         ? vrx_determinism_big_dukes_race_hash
                         : vrx_determinism_race_hash);
}

void sat_game_run_offroad_lap(int cars)
{
    const vrx_determinism_lap_race *want =
        &vrx_determinism_offroad_lap[cars > 1 ? 1 : 0];

    g_circuit = VRX_CIRCUIT_OFFROAD_8;
    game_init(want->cars, 1);
    sat_host_printf("ONE LAP, %s\n", vrx_circuit_get(g_circuit)->name);
    race_measure(0);
    sat_host_printf("finish: tick %lu, PC %lu\n",
                    (unsigned long)vrx_race_tick(&g_race),
                    (unsigned long)want->ticks);
    race_check(want->hash);
}

void sat_game_run_menu(int screen, int car, int circuit)
{
    static char script[20];
    menu_times times = { 0, 0, 0, 0, 0 };
    int n = 0, i;

    if (screen == 4) { /* the options, high-res switched on */
        script[n++] = 'd';
        script[n++] = 'a';
        script[n++] = 'a';
        screen = 0;
    }
    if (screen >= 1) {
        script[n++] = 'a'; /* ARCADE */
        for (i = 0; i < car && n < 8; i++) {
            script[n++] = 'r';
        }
    }
    if (screen >= 2) {
        script[n++] = 'a'; /* the car */
        for (i = 1; i <= circuit && n < 14; i++) {
            if (vrx_circuit_allows_car(i, car)) {
                script[n++] = 'r'; /* the cursor skips the greyed ones */
            }
        }
    }
    if (screen >= 3) {
        script[n++] = 'a'; /* the circuit */
        if (vrx_night_circuit(circuit)) {
            script[n++] = 'a'; /* by day */
        }
        script[n++] = 'a'; /* dry weather: the race starts */
    }
    script[n] = '\0';
    g_car_model = 0;
    g_circuit = VRX_CIRCUIT_TEST;
    menu_run(script, screen >= 3 ? 0 : 600, &times, MENU_MAIN); /* 20 s */
    sat_host_printf("MENU, screen %d, script \"%s\"\n", screen, script);
    sat_host_printf("%lu pictures; CPU us avg %lu max %lu; VDP1 max %lu us; "
                    "quads max %lu\n",
                    (unsigned long)times.pictures,
                    (unsigned long)(times.pictures != 0
                                        ? times.cpu_sum_us / times.pictures
                                        : 0),
                    (unsigned long)sat_time_us(times.cpu_max),
                    (unsigned long)sat_time_us(times.vdp1_max),
                    (unsigned long)times.quads_max);
    sat_host_printf("picked: car %d (%s), circuit %d (%s)\n", g_car_model,
                    vrx_car_model_name(g_car_model), g_circuit,
                    vrx_circuit_get(g_circuit)->name);
    if (screen >= 3) {
        /* The race the menu started, measured like commands 3 and 4. */
        sat_game_run_race(g_circuit, 0);
    } else {
        sat_host_printf("RESULT: DONE\n");
    }
}

void sat_game_run_race_camera(int circuit, int mode, unsigned seconds,
                              int night)
{
    uint16_t start;
    uint32_t fit_us, blanks;

    g_camera_mode = mode >= 0 && mode < VRX_CAMERA_MODE_COUNT
                        ? mode
                        : VRX_CAMERA_CHASE;
    /* The whole-circuit fit alone, timed: it runs on every switch to that
     * view, inside one picture. */
    g_circuit = circuit;
    g_night = night;
    vrx_circuit_load(circuit);
    memset(g_overview_fit, 0, sizeof g_overview_fit);
    vdp_sync_vblank_in_set(on_blank_in, NULL);
    blanks = g_blanks;
    start = sat_time_now();
    camera_prepare();
    fit_us = sat_time_us(sat_time_since(start));
    blanks = g_blanks - blanks;
    /* The timer wraps after 78 ms: past that, count the blanks. */
    fit_us = blanks >= 4 ? blanks * 16683u : fit_us;
    sat_host_printf("CAMERA %s, setup %lu us\n",
                    vrx_camera_mode_name(g_camera_mode),
                    (unsigned long)fit_us);
    sat_game_run_race(circuit, seconds);
}

void sat_game_run_replay(int circuit, unsigned seconds)
{
    vrx_sim_input input = { VRX_ONE, VRX_ZERO, VRX_ZERO };
    uint32_t end, driven;

    g_circuit = circuit;
    game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
    race_driven();
    music_start();
    end = g_race.go_tick + seconds * VRX_SIM_HZ;
    do {
        uint32_t ticks = frame_begin();
        uint32_t turn = g_last_blank / 40u % 4u;

        physics_wait();
        shown_update();
        sound_race();
        input.steering = turn == 1   ? VRX_REPLAY_STEER
                         : turn == 3 ? -VRX_REPLAY_STEER
                                     : VRX_ZERO;
        if (race_going(&g_race, STOP_TICK, end)) {
            physics_start(ticks, &input, STOP_TICK, end);
        }
        draw_world();
        draw_hud();
        frame_end();
    } while (g_job_out);
    driven = vrx_race_hash(&g_race);
    race_left();
    g_replaying = true;
    game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
    music_start();
    replay_run();
    clear_picture();
    sat_host_printf("replay: %lu ticks in %u runs, %d cameras, race %08lx, "
                    "replay %08lx\n", (unsigned long)g_replay.ticks,
                    g_replay.runs, g_tv.count, (unsigned long)driven,
                    (unsigned long)vrx_race_hash(&g_race));
    sat_host_printf("pictures: %lu late, quads: max %lu, dropped %lu\n",
                    (unsigned long)g_stats.late,
                    (unsigned long)g_stats.quads_max,
                    (unsigned long)g_stats.quads_dropped);
    sat_host_printf(driven == vrx_race_hash(&g_race)
                        ? "RESULT: SAME AGAIN\n" : "RESULT: DIFFERENT\n");
}
