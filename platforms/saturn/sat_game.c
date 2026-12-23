/* Game loop (S4-3). See sat_game.h. */

#include "sat_game.h"

#include <yaul.h>

#include <stdio.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "ai/vrx_ghost.h"
#include "ai/vrx_replay.h"
#include "ai/vrx_two.h"
#include "audio/vrx_sound.h"
#include "career/vrx_career.h"
#include "career/vrx_records.h"
#include "core/vrx_determinism.h"
#include "core/vrx_options.h"
#include "core/vrx_prof.h"
#include "graphics/vrx_camera_fx.h"
#include "graphics/vrx_camera_mode.h"
#include "graphics/vrx_camera_top_fx.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_overview_fx.h"
#include "graphics/vrx_pause.h"
#include "graphics/vrx_hud_panel.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_road_quads.h"
#include "graphics/vrx_show.h"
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
#include "sat_text.h"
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
    int8_t shift; /* D-pad up: +1, down: -1, pressed since the last frame */
    bool any;     /* any button is down */
    int8_t hold;  /* D-pad up: +1, down: -1, held */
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
#define TWO_CARS  4 /* two people and two opponents (D-SFT-4) */
#define GHOST_NEAR ((fx32)(3 * 65536 / 2)) /* m */
#define SHOW_WARM_TICKS 120 /* not from standing on the grid */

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
/* Who drives. */
typedef enum job_driver { DRIVER_PAD, DRIVER_TEST, DRIVER_SHOW } job_driver;
typedef struct physics_job {
    uint32_t ticks, end;
    uint8_t stop;
    uint8_t driver; /* job_driver */
    bool cars;   /* draws the cars first */
    bool ghost;  /* a time trial: g_ghost gets every tick */
    int8_t shift[2]; /* gears of the two people, in the first tick */
    bool record; /* the input goes into g_replay */
    bool replay; /* the input comes from it, up to its end */
    vrx_sim_input input, second; /* second: the second player's */
} physics_job;

static volatile uint32_t g_blanks;
static uint32_t g_last_blank;
/* While a job runs, g_race is the second CPU's; this CPU draws g_shown, a
 * copy taken when the job before ended. So the picture shows the race one
 * picture late, and the physics of the next picture runs beside it. */
static vrx_two g_two; /* .second only in a race of two players */
#define g_race (g_two.race)
/* The copy, and in a race of two players the same as the second one sees it
 * (vrx_two_swapped). Everything that draws reads g_shown: g_seen_race[g_half]. */
static vrx_race g_seen_race[2];
static int g_half; /* the half of the split screen in progress, else 0 */
#define g_shown (g_seen_race[g_half])
static bool g_two_on; /* the race is of two players */
static int g_two_place[2]; /* in the last one */
static int g_car_model2;
static bool g_showing; /* the race is only for looking at (D-SHOW-1) */
/* Time trial (D-GHO-1): alone, without an end, against the best lap. The
 * second CPU writes it tick by tick; both read it: past the cache. */
static SAT_LWRAM_UNCACHED vrx_ghost_run g_ghost;
static bool g_time_trial;
static uint32_t g_ghost_key = UINT32_MAX; /* what g_ghost.best is of */
static uint32_t g_trial_best __uncached;  /* best lap driven, 0 = none */
static bool g_ghost_new __uncached;       /* g_ghost.best is not saved yet */
static vrx_vehicle_state g_ghost_body;    /* in the picture, if */
static bool g_ghost_shows;
/* Best times (D-REC-1), and what the last race brought: the next menu asks
 * for its name first. */
static VRX_SLOW_RAM vrx_records g_records;
static vrx_records_new g_records_new;
/* The last race driven with the pad (D-CRR-13). The second CPU writes and
 * reads it tick by tick, this one starts it: uncached, so no purges. */
static SAT_LWRAM_UNCACHED vrx_replay g_replay;
static bool g_replay_over __uncached; /* the job came to its end */
static bool g_recording; /* the pad races, not the runner's */
static bool g_replaying;
static vrx_tv_cameras g_tv;
static int g_last_place, g_last_cars; /* of that race, for the menu */
static vrx_sound g_sound, g_sound2; /* the second player's */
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
#define CAR_QUADS 520 /* six cars take up to 384 with their shadows, the four
                       * of a split screen 256 for each half (D-CAR-10) */
static vrx_quad g_car_quads[CAR_QUADS] __aligned(4);
static vrx_cars_apart g_apart[2]; /* one for each half of a split screen */
#define g_cars (g_apart[0])
static vrx_car_looks g_looks;
static volatile bool g_cars_done __uncached;
static bool g_prepared; /* picture_prepare done, draw_world to come */
static vrx_view g_view;
static step_stats g_steps __uncached;
static vrx_render_scene g_opp_scene[VRX_RACE_MAX_OPPONENTS];
static vrx_car_spin g_opp_spins[2][VRX_RACE_MAX_OPPONENTS];
#define g_opp_spin (g_opp_spins[g_half])
static vrx_render_scene g_scene;
static vrx_chase_camera_fx g_cameras[2];
#define g_camera (g_cameras[g_half])
/* The camera list of the PC (D-CAMSW-1), pad L. */
static int g_camera_mode = VRX_CAMERA_CHASE;
static bool g_look_backs[2]; /* the chase camera looks back (D-CRR-11) */
#define g_look_back (g_look_backs[g_half])
static vrx_top_camera_fx g_top_camera;
static vrx_overview_fx g_overview_fit[VRX_OVERVIEW_STYLE_COUNT]; /* of the
                                  * loaded circuit; valid 0 = not yet */
static const vrx_overview_fx *g_overview;
static vrx_car_spin g_spins[2];
#define g_spin (g_spins[g_half])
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
static int g_reversed;     /* of arcade races, picked in the menu (D-REV-4) */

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

/* What a pad was like the last time. */
typedef struct pad_before {
    bool was_start, was_x, was_y, was_right, was_l, l_alone;
    uint16_t was_menu;
} pad_before;

static void pad_port(int port, pad_state *out)
{
    static pad_before before[2];
    pad_before *b = &before[port];
    smpc_peripheral_digital_t pad;
    bool start, x, y, right, l;

    smpc_peripheral_digital_port((uint8_t)(port + 1), &pad);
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
    out->car = y && !b->was_y && !pad.pressed.button.l;
    out->circuit = y && !b->was_y && pad.pressed.button.l;
    out->look_back = (right || x) && !pad.pressed.button.l;
    out->reset = start && !b->was_start;
    out->check = right && !b->was_right && pad.pressed.button.l;
    out->times = x && !b->was_x && pad.pressed.button.l;
    /* L on its own (D-CAMSW-1): the next camera when it is let go, unless
     * another button of the L pairs was pressed while it was held. */
    l = pad.pressed.button.l;
    b->l_alone = (l && !b->was_l) || (b->l_alone && !right);
    b->l_alone = b->l_alone && !x && !y;
    out->camera = !l && b->was_l && b->l_alone;
    b->l_alone = b->l_alone && l;
    b->was_l = l;
    b->was_start = start;
    b->was_y = y;
    b->was_right = right;
    out->any = (pad.pressed.raw & 0xFFF8u) != 0; /* 13 buttons */
    {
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
        uint16_t edge = (uint16_t)(now & ~b->was_menu);

        out->menu.up = (edge & 1u) != 0;
        out->menu.down = (edge & 2u) != 0;
        out->menu.left = (edge & 4u) != 0;
        out->menu.right = (edge & 8u) != 0;
        out->menu.confirm = (edge & 16u) != 0;
        out->menu.back = (edge & 32u) != 0;
        out->menu.reverse = x && !b->was_x;
        out->shift = (int8_t)((int)out->menu.up - (int)out->menu.down);
        out->hold = (int8_t)((int)(now & 1u) - (int)(now >> 1 & 1u));
        b->was_menu = now;
    }
    b->was_x = x;
}

static void pads_read(pad_state pad[2])
{
    smpc_peripheral_process();
    pad_port(0, &pad[0]);
    pad_port(1, &pad[1]);
}

/* The first player's. */
static void pad_read(pad_state *out)
{
    smpc_peripheral_process();
    pad_port(0, out);
}

/* Both players' buttons in the menus. */
static void menu_join(vrx_menu_input *to, const vrx_menu_input *from)
{
    to->up |= from->up;
    to->down |= from->down;
    to->left |= from->left;
    to->right |= from->right;
    to->confirm |= from->confirm;
    to->back |= from->back;
    to->reverse |= from->reverse;
}

/* The time since *start belongs to `what`; the next stage starts now. */
static void stage_end(stage what, uint16_t *start)
{
    uint16_t now = sat_time_now();

    g_stage_counts[what] += (uint16_t)(now - *start);
    *start = now;
}

/* Behind or ahead of the ghost, and for 3 s how a lap went (D-GHO-1). */
#define RESULT_TICKS 180u
static void trial_hud(void)
{
    int32_t ticks = g_ghost.delta;
    bool shown = g_ghost.has_delta != 0, best = false;
    char text[16] = "";

    if (g_ghost.has_result && g_shown_lap.current_ticks < RESULT_TICKS) {
        best = g_ghost.improved != 0;
        ticks = g_ghost.result;
        shown = true;
    }
    if (best && ticks == 0) {
        strcpy(text, "BEST LAP"); /* the first */
    } else if (shown) {
        unsigned hundredths =
            (unsigned)(ticks < 0 ? -ticks : ticks) * 100u / VRX_SIM_HZ;

        snprintf(text, sizeof text, "%s%c%u.%02u", best ? "BEST " : "",
                 ticks < 0 ? '-' : '+', hundredths / 100u, hundredths % 100u);
    }
    sat_hud_trial(text, best        ? VRX_HUD_GOLD_2
                        : ticks < 0 ? VRX_HUD_GREEN
                                    : VRX_HUD_RED);
}

static void draw_hud(void)
{
    uint16_t start = sat_time_now();
    vrx_hud_values hud;
    vrx_hud_race race;

    if (g_two_on) {
        sat_hud_pause(&g_pause);
        for (g_half = 0; g_half < 2; g_half++) {
            vrx_hud_values_get(&hud, &g_shown_sim, &g_shown_lap);
            vrx_hud_race_get(&race, &g_shown);
            sat_hud_half(g_half, &hud, &race);
        }
        g_half = 0;
        stage_end(STAGE_HUD, &start);
        return;
    }
    vrx_hud_values_get(&hud, &g_shown_sim, &g_shown_lap);
    vrx_hud_race_get(&race, &g_shown);
    /* The stage times (L + X) are text in the same corner. */
    sat_hud_update(&hud, &race, !g_show_times);
    if (g_time_trial && !g_pause.open) {
        trial_hud();
    }
    sat_hud_pause(&g_pause);
    stage_end(STAGE_HUD, &start);
}

/* A race for looking at: car VRX_SHOW_CAR changes places with the player's,
 * which the cameras follow (D-SHOW-1). Only to look at, not to step. */
static void film(vrx_race *r)
{
    vrx_opponent *o = &r->opponent[VRX_SHOW_CAR - 1];
    vrx_vehicle_state body = r->player.vehicle;
    int hint = r->player.track_hint;

    r->player.vehicle = o->body;
    r->player.track_hint = o->track_hint;
    o->body = body;
    o->track_hint = (int16_t)hint;
}

/* The race as it is now becomes the picture's. Only with no job running. */
static void shown_update(void)
{
    memcpy(&g_seen_race[0], &g_race, sizeof g_race);
    if (g_two_on) {
        vrx_two_swapped(&g_two, &g_seen_race[1]);
    }
    if (g_showing) {
        film(&g_seen_race[0]);
    }
    g_ghost_shows = false;
    if (g_time_trial && g_lap.phase == VRX_LAP_RUNNING &&
        vrx_ghost_pose(&g_ghost.best, g_lap.current_ticks, &g_ghost_body)) {
        fx32 dx = g_ghost_body.position[0] - g_sim.vehicle.position[0];
        fx32 dz = g_ghost_body.position[2] - g_sim.vehicle.position[2];

        /* Not where it is inside the player's car. */
        g_ghost_shows = dx > GHOST_NEAR || dx < -GHOST_NEAR ||
                        dz > GHOST_NEAR || dz < -GHOST_NEAR;
    }
}

/* The shown race to the SCSP. Before the drawing, so that no transfer to the
 * VDPs is in the way (D-SND-8). */
static void sound_race(void)
{
    uint16_t start = sat_time_now();

    vrx_sound_race(&g_sound, &g_shown);
    sat_sound_update(&g_sound);
    if (g_two_on) {
        /* Both cars are heard; what is the same for both plays once. */
        static vrx_sound second;
        const vrx_race *r = &g_seen_race[1];

        vrx_sound_race(&g_sound2, r);
        second = g_sound2;
        if (r->phase == VRX_RACE_COUNTDOWN ||
            vrx_race_tick(r) - r->go_tick < VRX_SIM_HZ) {
            second.voice[VRX_VOICE_RACE].atten = VRX_SOUND_SILENT;
        }
        sat_sound_update_second(&second);
    }
    stage_end(STAGE_SOUND, &start);
}

/* Once, before the first use: the runner commands skip the menus. */
static void sound_ready(void)
{
    static bool ready;

    if (!ready) {
        vrx_sound_init(&g_sound);
        vrx_sound_init(&g_sound2);
        ready = true;
    }
}

static void sound_off(void)
{
    vrx_sound_silence(&g_sound);
    sat_sound_update(&g_sound);
    vrx_sound_silence(&g_sound2);
    sat_sound_update_second(&g_sound2);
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
    cpu_cache_area_purge(&g_two, sizeof g_two);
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

/* The saves. */
typedef enum save_what {
    SAVE_CAREER, SAVE_OPTIONS, SAVE_RECORDS, SAVE_GHOST, SAVE_GHOST_LOAD,
    SAVE_RECORDS_LOAD /* only the check of the saves; see career_ready */
} save_what;
static bool g_no_saves; /* the runner: leave the backup RAM alone */

/* Save something, or load a ghost, with the pad requests stopped: that sends
 * commands to the same chip (SMPC), and a request from the blank interrupt in
 * the middle of one could wait for ever. Only with the blank handlers
 * installed. */
static void save_do(save_what what)
{
    uint32_t blank;

    if (g_no_saves) {
        if (what == SAVE_GHOST_LOAD) {
            g_ghost.best.ticks = 0;
        }
        return;
    }
    g_pad_hold = true;
    blank = g_blanks;
    while (g_blanks - blank < 2) { /* the last request has ended */
    }
    switch (what) {
    case SAVE_CAREER:
        (void)sat_save_store(&g_career);
        break;
    case SAVE_OPTIONS:
        (void)sat_save_store_options(&g_options);
        break;
    case SAVE_RECORDS:
        (void)sat_save_store_records(&g_records);
        break;
    case SAVE_GHOST:
        (void)sat_save_store_ghost(&g_ghost.best, g_ghost_key);
        break;
    case SAVE_RECORDS_LOAD:
        (void)sat_save_load_records(&g_records);
        break;
    default:
        (void)sat_save_load_ghost(&g_ghost.best, g_ghost_key);
        break;
    }
    g_pad_hold = false;
}

/* The race is over, given up or started again: its times count, under the
 * last name used until another is entered (D-REC-2). */
static void records_from_race(void)
{
    int course = VRX_COURSE(g_circuit, vrx_track_reversed());

    if (g_two_on) {
        return;
    }
    if (g_time_trial) {
        /* The panel's best may be the stored ghost's: only laps driven now
         * count (D-ALL-2). */
        int place = vrx_records_submit_lap(&g_records, VRX_RECORD_ARCADE,
                                           course, g_race.player.vehicle.car,
                                           g_trial_best);

        g_trial_best = 0;
        if (place > 0) {
            memset(&g_records_new, 0, sizeof g_records_new);
            g_records_new.mode = VRX_RECORD_ARCADE;
            g_records_new.course = (uint8_t)course;
            g_records_new.place[VRX_RECORD_LAP] = (uint8_t)place;
            save_do(SAVE_RECORDS);
        }
    } else if (vrx_records_submit_race(&g_records,
                                       g_career_race ? VRX_RECORD_CAREER
                                                     : VRX_RECORD_ARCADE,
                                       course, &g_race, &g_records_new)) {
        save_do(SAVE_RECORDS);
    }
}

/* This race goes away without the menu: no name is asked for. */
static void race_dropped(void)
{
    records_from_race();
    memset(&g_records_new, 0, sizeof g_records_new);
}

/* The best lap of this course, car and weather, from the save if it is not
 * here already. The circuit is loaded. */
static void ghost_start(void)
{
    uint32_t key = (uint32_t)VRX_COURSE(g_circuit, vrx_track_reversed())
                       << 16 |
                   (uint32_t)g_race.player.vehicle.car << 8 |
                   (uint32_t)vrx_weather_get();

    if (key != g_ghost_key) {
        g_ghost_key = key;
        g_ghost_new = false;
        save_do(SAVE_GHOST_LOAD);
    }
    vrx_ghost_run_begin(&g_ghost);
    g_race.lap[0].best_ticks = g_ghost.best.ticks; /* the panel's BEST */
    g_trial_best = 0;
}

/* A new race of `cars` on the grid, the player in the last place; with
 * `laps` 0 one car at the origin, the start line of circuit v1. */
static void race_begin(int cars, int laps)
{
    /* physics numbers of each car (buggy-1, D-BUG-2): the player's car,
     * then the opponents' models in turn, as they are drawn */
    uint8_t car[VRX_RACE_MAX_CARS];

    memset(g_spins, 0, sizeof g_spins);
    memset(g_opp_spins, 0, sizeof g_opp_spins);
    if (g_career_race) {
        /* its own cars, upgrades and damage (D-CRR-4) */
        vrx_career_race_start(&g_career, &g_race);
        g_car_model = g_race.player.vehicle.car;
        return;
    }
    if (g_showing) {
        static int turn;

        vrx_show_race_start(&g_race, g_circuit, turn++);
        g_race.go_tick = g_race.player.tick + 1; /* nobody waits for it */
        return;
    }
    if (g_two_on) {
        vrx_two_start_cars(&g_two, g_circuit, g_car_model, g_car_model2,
                           TWO_CARS);
        vrx_two_set_manual(&g_two, g_options.manual);
        return;
    }
    /* a car the circuit allows (buggy-5, D-BUG-5: Sidewinder = buggy);
     * buggies all round on the Sidewinder (buggy-6, D-BUG-6) */
    g_car_model = vrx_circuit_race_cars(g_circuit, g_car_model,
                                        VRX_RACE_MAX_CARS, car);
    if (g_time_trial) {
        vrx_race_start_cars(&g_race, 1, 0, 1, car);
        vrx_race_set_endless(&g_race);
        ghost_start();
        return;
    }
    if (laps == 0) {
        vrx_race_init_cars(&g_race, 1, car);
    } else {
        vrx_race_start_cars(&g_race, cars, cars - 1, laps, car);
    }
}

/* The trackside cameras show it: a replay, or a race for looking at. */
static bool filmed(void)
{
    return g_replaying || g_showing;
}

static bool camera_is_overview(void)
{
    return !filmed() && (g_camera_mode == VRX_CAMERA_CIRCUIT ||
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

    vrx_chase_camera_fx_reset(&g_cameras[0]);
    vrx_chase_camera_fx_reset(&g_cameras[1]);
    vrx_top_camera_fx_reset(&g_top_camera);
    g_overview = &g_overview_fit[style];
    if (camera_is_overview() && !g_overview_fit[style].valid) {
        vrx_overview_fx_fit(&g_overview_fit[style], style, &band);
    }
}

/* The camera fields of g_scene for the shown race. */
static void camera_update(void)
{
    if (filmed() && g_tv.count > 0) {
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
        if (g_two_on) {
            /* A half is low, and the car would not fit in it: the camera
             * is a quarter further from what it looks at (D-TWO-3). */
            int i;

            for (i = 0; i < 3; i++) {
                g_scene.camera_position[i] +=
                    (g_scene.camera_position[i] - g_scene.camera_target[i]) /
                    4;
            }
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
    return !g_showing && g_night && vrx_night_circuit(g_circuit);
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
           : g_showing || night_next() ? VRX_WEATHER_DRY
                          : g_weather;
}

/* Which way round the next race goes (D-REV-3): the replay's, the career's;
 * or as picked. */
static int reversed_next(void)
{
    return g_replaying     ? g_replay.reversed
           : g_career_race ? vrx_career_reversed(g_career.races)
           : g_showing     ? 0
                           : g_reversed;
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
    /* Menus are 352x240, and so are the split screen and the show. */
    sat_video_high_res(g_options.high_res != 0 && !g_two_on && !g_showing);
    sat_video_colors();
    sat_sky_colors();
    if (g_replaying) {
        vrx_replay_rewind(&g_replay, &g_race);
        memset(g_spins, 0, sizeof g_spins);
        memset(g_opp_spins, 0, sizeof g_opp_spins);
    } else {
        race_begin(cars, laps);
    }
    if (filmed()) {
        vrx_tv_cameras_place(&g_tv);
    }
    memset(g_overview_fit, 0, sizeof g_overview_fit); /* fit again */
    shown_update();
    vrx_night_init(g_circuit);
    vrx_road_quads_init();
    vrx_road_marks_init_circuit(vrx_circuit_get(g_circuit)->road_marks,
                                vrx_circuit_get(g_circuit)->features,
                                vrx_circuit_get(g_circuit)->feature_count);
    (void)vrx_car_model_get(0); /* builds the models now, not in a picture */

    g_prompt = false;
    g_pause.open = 0;
    camera_prepare();
    dbgio_puts("\x1b[H\x1b[2J");
    g_line_chars = 0;
    dbgio_flush();
    sat_hud_init(!g_two_on);
    draw_hud();
    sat_hud_show(!filmed());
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

/* One race tick, on either CPU: every car, contact and laps. input: one for
 * each player. */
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
    if (g_two_on) {
        vrx_two_step(&g_two, input);
    } else {
        vrx_race_step(&g_race, input);
    }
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
    vrx_cars_apart_draw(&g_apart[g_half], &g_view, &g_scene, &g_spin);
}

/* After every tick of a time trial, on the second CPU. */
static void ghost_tick(void)
{
    if (vrx_ghost_run_tick(&g_ghost, &g_lap, g_race.last_event[0],
                           vrx_race_body(&g_race, 0))) {
        g_ghost_new = true;
    }
    if (g_race.last_event[0] == VRX_LAP_EVENT_COMPLETED &&
        (g_trial_best == 0 || g_lap.last_ticks < g_trial_best)) {
        g_trial_best = g_lap.last_ticks;
    }
}

/* The job, on the second CPU. */
static void job_run(void)
{
    uint32_t n = g_job.ticks, counts;
    uint16_t cars_start = sat_time_now();
    bool first = true;
#ifdef VRX_PROF_HEADER
    sat_prof_part[1] = VRX_PROF_NONE;
    sat_prof_start[1] = sat_time_now();
#endif
    if (g_job.cars) {
        cars_draw();
    }
    SAT_COMPILER_BARRIER();
    g_cars_done = true;
    counts = sat_time_since(cars_start);
    while (n-- > 0 && race_going(&g_race, g_job.stop, g_job.end)) {
        uint16_t start = sat_time_now();
        vrx_sim_input input[2] = { g_job.input, g_job.second };

        if (g_job.driver == DRIVER_TEST) {
            vrx_determinism_drive(&g_sim, &input[0]);
            if (g_two_on) {
                vrx_determinism_drive(&g_two.second, &input[1]);
            }
        } else if (g_job.driver == DRIVER_SHOW) {
            vrx_show_drive(&g_race, &input[0]);
        }
        if (g_job.replay) {
            if (!vrx_replay_next(&g_replay, &input[0])) {
                g_replay_over = true;
                break;
            }
            (void)vrx_race_shift(&g_race, vrx_replay_shift(&g_replay));
        } else if (first && g_two_on) {
            vrx_two_shift(&g_two, 0, g_job.shift[0]);
            vrx_two_shift(&g_two, 1, g_job.shift[1]);
        } else if (first && g_job.shift[0] != 0 &&
                   vrx_race_shift(&g_race, g_job.shift[0]) && g_job.record) {
            vrx_replay_record_shift(&g_replay, g_job.shift[0]);
        }
        first = false;
        if (g_job.record) {
            vrx_replay_record(&g_replay, &input[0]);
        }
        (void)race_tick(input);
        if (g_job.ghost) {
            ghost_tick();
        }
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
    return filmed() && g_tv.count > 0 ? g_tv.shot[g_tv.active].segment
                                         : g_shown_sim.track_hint;
}

/* The camera looks back along the lap. */
static bool looks_back(void)
{
    if (filmed() && g_tv.count > 0) {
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

    if (g_showing || g_line_chars == 0 || g_show_times || vrx_quads_double) {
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
static void looks_set(void)
{
    int k;

    for (k = 0; k < VRX_RACE_MAX_CARS; k++) {
        g_looks.color[k] =
            (uint16_t)(k == 0 ? VRX_COLOR_CAR : VRX_COLOR_OPPONENT + k - 1);
        g_looks.segment[k] = (int16_t)(k < g_shown.car_count
                                           ? vrx_race_segment(&g_shown, k)
                                           : VRX_CAR_NO_SHADOW);
    }
    if (g_half == 1) { /* the two people keep their colours */
        g_looks.color[0] = VRX_COLOR_OPPONENT;
        g_looks.color[1] = VRX_COLOR_CAR;
    }
    if (g_ghost_shows) {
        g_looks.color[1] = VRX_COLOR_OPPONENT | VRX_COLOR_MESH;
    }
    vrx_object_quads_set_looks(&g_looks);
}

static void picture_prepare(void)
{
    uint16_t start = sat_time_now();
    int i, n = g_shown.car_count - 1;
    vrx_cars_apart *apart = &g_apart[g_half];

    vrx_scene_set_car(&g_scene, &g_shown_sim);
    g_scene.car_model = g_shown_sim.vehicle.car;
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
    if (g_ghost_shows) { /* alone otherwise: it is the one other car */
        vrx_scene_set_body(&g_opp_scene[0], &g_ghost_body, g_shown_sim.tick);
        g_opp_scene[0].car_model = g_shown_sim.vehicle.car;
        g_opp_scene[0].flat_shading = 1;
        g_opp_scene[0].car_braking = 0;
        vrx_car_spin_update(&g_opp_spin[0], &g_opp_scene[0]);
        n = 1;
    }
    looks_set();
    vrx_object_quads_set_opponents(g_opp_scene, g_opp_spin, n);
    vrx_car_spin_update(&g_spin, &g_scene);
    if (g_two_on) {
        vrx_quad_list_init(&apart->list,
                           &g_car_quads[g_half * (CAR_QUADS / 2)],
                           CAR_QUADS / 2);
    } else {
        vrx_quad_list_init(&apart->list, g_car_quads, CAR_QUADS);
    }
    vrx_cars_apart_begin(apart, &g_view, near_segment());
    g_prepared = true;
    stage_end(STAGE_OBJECTS, &start);
}

/* Give the second CPU this picture's cars (g_shown) to draw and the next
 * `ticks` to run: the pad input for all of them, or the test driver with
 * `input` NULL. draw_world does the rest of the picture. */
static void shifts_set(int first, int second)
{
    g_job.shift[0] = (int8_t)(g_options.manual ? first : 0);
    g_job.shift[1] = (int8_t)(g_options.manual ? second : 0);
}

static void physics_start(uint32_t ticks, const vrx_sim_input *input,
                          job_stop stop, uint32_t end)
{
    g_job.ticks = ticks;
    g_job.end = end;
    g_job.stop = (uint8_t)stop;
    g_job.driver = g_showing                       ? DRIVER_SHOW
                   : input == NULL && !g_replaying ? DRIVER_TEST
                                                   : DRIVER_PAD;
    g_job.replay = g_replaying;
    g_job.record = g_recording;
    g_job.ghost = g_time_trial;
    g_job.cars = !g_two_on; /* draw_halves draws them */
    if (input != NULL) {
        g_job.input = *input;
    }
    if (g_job.cars) {
        picture_prepare();
    }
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

/* ---- The words of the show (D-SHOW-2) ---------------------------------- */

typedef enum show_kind { SHOW_INTRO, SHOW_LAST, SHOW_TITLE, SHOW_DEMO } show_kind;
static show_kind g_show_kind;
static uint32_t g_show_blanks; /* since it began */

#define TITLE_IN 90 /* blanks until the title is in its place */

/* PROJECT VRX: the words come from both sides. */
static void title_add(vrx_quad_list *list, uint32_t in)
{
    enum { SCALE = 4, Y = 65 };
    int left = in < TITLE_IN ? TITLE_IN - (int)in : 0;
    int off = left * left * VRX_QUADS_WIDTH / (TITLE_IN * TITLE_IN);
    int w = sat_text_width("PROJECT VRX", SCALE);
    int first = sat_text_width("PROJECT", SCALE);
    int last = sat_text_width("VRX", SCALE);
    int x = (VRX_QUADS_WIDTH - w) / 2;

    sat_text_quads(list, x + first / 2 - off, Y, SCALE, VRX_COLOR_MENU_TEXT,
                   "PROJECT");
    sat_text_quads(list, x + w - last / 2 + off, Y, SCALE,
                   VRX_COLOR_MENU_YELLOW, "VRX");
    if (left == 0) {
        sat_text_rect(list, x, Y + 7 * SCALE + 5, w, 2,
                      VRX_COLOR_MENU_YELLOW);
    }
}

static void show_words(vrx_quad_list *list)
{
    enum { BAR = 25 };
    bool lit = g_show_blanks % 60 < 40;

    switch (g_show_kind) {
    case SHOW_INTRO:
    case SHOW_LAST:
        sat_text_rect(list, 0, 0, VRX_QUADS_WIDTH, BAR, VRX_COLOR_MENU_BLACK);
        sat_text_rect(list, 0, VRX_QUADS_HEIGHT - BAR, VRX_QUADS_WIDTH, BAR,
                      VRX_COLOR_MENU_BLACK);
        if (g_show_kind == SHOW_LAST) {
            title_add(list, g_show_blanks);
        }
        break;
    case SHOW_TITLE:
        title_add(list, TITLE_IN);
        if (lit) {
            sat_text_quads(list, VRX_QUADS_WIDTH / 2, 165, 2,
                           VRX_COLOR_MENU_TEXT, "PRESS START");
        }
        break;
    default:
        if (lit) {
            sat_text_quads(list, VRX_QUADS_WIDTH / 2, 20, 3,
                           VRX_COLOR_MENU_YELLOW, "DEMO");
        }
        sat_text_quads(list, VRX_QUADS_WIDTH / 2, VRX_QUADS_HEIGHT - 24, 1,
                       VRX_COLOR_MENU_TEXT, "PRESS ANY BUTTON");
        break;
    }
}

/* Road, marks and scenery of g_view, with the gaps for its cars. */
static void view_quads(vrx_quad_list *list, uint16_t *start)
{
    const vrx_view *view = &g_view;
    bool chase = filmed() || g_camera_mode == VRX_CAMERA_CHASE;

    vrx_road_marks_both_ways(view->back || filmed());
    if (vrx_night_on) {
        vrx_night_stars_add(list, view);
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
    stage_end(STAGE_ROAD, start);

    draw_extra_cars(list, view);
    vrx_object_quads_add(list, view, &g_scene, &g_spin, near_segment());
}

static void quads_counted(uint32_t quads, uint32_t dropped)
{
    g_stats.quads = quads;
    g_stats.quads_max =
        g_stats.quads > g_stats.quads_max ? g_stats.quads : g_stats.quads_max;
    g_stats.quads_dropped += dropped;
}

/* The picture of a race of two players (D-SFT-4): both halves here, while
 * the second CPU runs the ticks. */
static void draw_halves(void)
{
    vrx_quad_list *list = sat_video_begin();
    int second = 0;
    uint16_t start;

    for (g_half = 0; g_half < 2; g_half++) {
        int horizon;

        picture_prepare();
        g_prepared = false;
        start = sat_time_now();
        cars_draw();
        stage_end(STAGE_OBJECTS, &start);
        if (g_half == 0) {
            sat_rain_view(&g_view, g_shown_sim.vehicle.velocity, g_ticks_due);
        } else {
            second = list->count;
        }
        /* The sky is the screen behind; the ground differs. */
        horizon = vrx_view_horizon(&g_view);
        horizon = horizon < 0 ? 0 : horizon;
        sat_text_rect(list, 0, horizon, VRX_QUADS_WIDTH,
                      VRX_QUADS_HEIGHT - horizon, VRX_COLOR_GROUND);
        if (vrx_night_on && list->count > 0) {
            list->quads[list->count - 1].light = (uint16_t)(
                0x1111u * (vrx_night_floor() * VRX_NIGHT_LEVELS >> 8));
        }
        view_quads(list, &start);
        /* A black line between the halves. */
        sat_text_rect(list, 0,
                      SAT_VIDEO_CROP + (g_half == 0 ? SAT_VIDEO_HALF - 1 : 0),
                      VRX_QUADS_WIDTH, 1, VRX_COLOR_MENU_BLACK);
        stage_end(STAGE_OBJECTS, &start);
    }
    g_half = 0;
    start = sat_time_now();
    sat_video_horizon(VRX_QUADS_HEIGHT);
    sat_sky_hide();
    quads_counted((uint32_t)(list->count + g_apart[0].list.count +
                             g_apart[1].list.count),
                  (uint32_t)(list->dropped + g_apart[0].list.dropped +
                             g_apart[1].list.dropped));
    g_stage_counts[STAGE_VDP1] = sat_video_plot_time();
    g_stats.quads_dropped +=
        sat_video_draw_halves(second, &g_apart[0], &g_apart[1]);
    stage_end(STAGE_COMMANDS, &start);
}

/* The picture of g_shown: road and scenery here, the cars from the job that
 * physics_start began, or without one here too. */
static void draw_world(void)
{
    bool cars_here = !g_prepared;
    vrx_quad_list *list;
    const vrx_view *view = &g_view;
    uint16_t start;

    if (g_two_on) {
        draw_halves();
        return;
    }
    list = sat_video_begin();
    if (cars_here) {
        picture_prepare();
    }
    g_prepared = false;
    start = sat_time_now();
    if (cars_here) {
        cars_draw();
        stage_end(STAGE_OBJECTS, &start);
    }
    sat_video_horizon(vrx_view_horizon(view));
    sat_rain_view(view, g_shown_sim.vehicle.velocity, g_ticks_due);
    if (vrx_night_on) {
        sat_sky_hide(); /* the night has its own sky and stars (D-NGT-7) */
    } else {
        sat_sky_view(view);
    }
    view_quads(list, &start);
    if (camera_is_overview()) {
        player_marker(list, view);
    }
    line_box(list);
    if (g_showing) {
        show_words(list);
    }
    stage_end(STAGE_OBJECTS, &start);
    if (!cars_here) {
        cars_wait();
        stage_end(STAGE_PHYSICS, &start);
    }

    quads_counted((uint32_t)(list->count + g_cars.list.count),
                  (uint32_t)(list->dropped + g_cars.list.dropped));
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
    if (g_two_on) {
        return; /* reverse is on for both, and there is no replay */
    }
    vrx_race_set_reverse(&g_race, 1);
    vrx_race_set_manual(&g_race, g_options.manual);
    vrx_replay_begin(&g_replay, &g_race, g_circuit);
    g_recording = true;
}

/* It is over: what the menu says about it. */
static void race_left(void)
{
    g_recording = false;
    g_look_backs[0] = g_look_backs[1] = false;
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
        vrx_records_init(&g_records);
        (void)sat_save_load_records(&g_records);
        ready = true;
    }
}

/* ---- The show (D-SHOW-1..3) --------------------------------------------- */

/* A black screen while a circuit loads, which takes seconds. */
static void black_picture(void)
{
    vrx_quad_list *list;

    physics_wait();
    sound_ready();
    sound_off();
    sat_video_high_res(false);
    vrx_night_set(0);
    sat_video_colors();
    sat_hud_show(false);
    sat_rain_hide();
    sat_sky_hide();
    list = sat_video_begin();
    sat_text_rect(list, 0, 0, VRX_QUADS_WIDTH, VRX_QUADS_HEIGHT,
                  VRX_COLOR_MENU_BLACK);
    (void)sat_video_draw(NULL);
    sat_video_show();
}

/* A race for looking at, under way on this circuit. */
static void show_open(int circuit)
{
    black_picture();
    g_career_race = g_two_on = g_time_trial = g_replaying = false;
    g_showing = true;
    g_show_times = false;
    g_show_blanks = 0;
    g_circuit = circuit;
    game_init(0, 0);
    /* On the second CPU like all ticks: what the engine keeps between them
     * may be out of date in this one's cache. */
    g_job = (physics_job){ .ticks = SHOW_WARM_TICKS,
                           .stop = STOP_NEVER,
                           .driver = DRIVER_SHOW };
    g_job_out = true;
    sat_slave_start(job_run);
    physics_wait();
    shown_update();
    stats_clear();
    g_last_blank = g_blanks;
}

/* The picture until a button (true), or until `blanks` have passed (0: never)
 * with nobody there. */
static bool show_run(show_kind kind, uint32_t blanks)
{
    pad_state pads[2];
    uint32_t from = g_blanks, quiet = from;
    bool before = true; /* not one that is still down */

    g_show_kind = kind;
    while (true) {
        uint32_t ticks = frame_begin();
        bool any, pressed;

        pads_read(pads);
        physics_wait();
        any = pads[0].any || pads[1].any;
        pressed = kind == SHOW_TITLE
                      ? pads[0].menu.confirm || pads[1].menu.confirm
                      : any && !before;
        before = any;
        quiet = any ? g_blanks : quiet;
        if (pressed || (blanks != 0 && g_blanks - quiet >= blanks)) {
            return pressed;
        }
        g_show_blanks = g_blanks - from;
        shown_update();
        physics_start(ticks, NULL, STOP_NEVER, 0);
        draw_world();
        frame_end();
    }
}

static void show_demo(void)
{
    static int circuit = VRX_CIRCUIT_COUNT - 1;
    int before = g_circuit;

    circuit = (circuit + 1) % VRX_CIRCUIT_COUNT;
    show_open(circuit);
    music_start();
    (void)show_run(SHOW_DEMO, 60 * 60);
    g_circuit = before;
}

/* The title, over the race that is shown already or a new one, and the demo
 * whenever nobody is there; until START. */
static void show_title(void)
{
    int before = g_circuit;

    if (!g_showing) {
        show_open(VRX_CIRCUIT_MAPLE_VALLEY);
    }
    while (!show_run(SHOW_TITLE, VRX_SHOW_IDLE_FRAMES)) {
        show_demo();
    }
    g_showing = false;
    g_circuit = before;
}

/* One circuit, not the PC's three: each takes about 7 s to load here. The
 * scenes are its cameras. */
static void show_intro(void)
{
    enum { SCENES = 8 * 60, LAST = 4 * 60 };
    int before = g_circuit;

    show_open(VRX_CIRCUIT_MAPLE_VALLEY);
    sat_music_play(0);
    if (!show_run(SHOW_INTRO, SCENES)) {
        (void)show_run(SHOW_LAST, LAST);
    }
    show_title();
    g_circuit = before;
}

/* The first three of the race just finished (D-SHOW-3), until a button. */
#define PODIUM_LOCK 40u /* blanks: not the button that ended the race */
static void podium_run(void)
{
    static vrx_show_podium podium;
    static vrx_menu_draw items[VRX_MENU_MAX_DRAW];

    physics_wait();
    vrx_show_podium_init(&podium, &g_race);
    sat_video_high_res(false);
    vrx_night_set(0); /* the menus' colours */
    sat_hud_show(false);
    sat_rain_hide();
    sat_sky_hide();
    dbgio_puts("\x1b[H\x1b[2J");
    g_line_chars = 0;
    dbgio_flush();
    sat_menu_init();
    g_last_blank = g_blanks;
    while (podium.frames < VRX_SHOW_PODIUM_FRAMES) {
        pad_state pad;
        uint32_t due;
        int count;

        while (g_blanks - g_last_blank < BLANKS_PER_FRAME) {
        }
        due = g_blanks - g_last_blank;
        g_last_blank += due;
        pad_read(&pad);
        if ((pad.menu.confirm || pad.menu.back) &&
            podium.frames >= PODIUM_LOCK) {
            break;
        }
        count = vrx_show_podium_layout(&podium, VRX_QUADS_WIDTH,
                                       VRX_QUADS_HEIGHT, items);
        /* The words change when a step comes up: other items then. */
        (void)sat_menu_draw_items(items, count, (uint32_t)count);
        podium.frames += due;
        while (g_blanks == g_last_blank) {
        }
        sat_video_show();
    }
    sat_menu_done();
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
typedef enum menu_open {
    MENU_MAIN, MENU_RESULT, MENU_RACE_OVER, MENU_TWO_RESULT
} menu_open;

/* Letters go on changing while up or down is held on the name screen. */
static void name_repeat(const vrx_menu *menu, pad_state *pad)
{
    static int held;

    if (menu->screen != VRX_MENU_NAME || pad->hold == 0) {
        held = 0;
    } else if (pad->menu.up || pad->menu.down) {
        held = 1;
    } else if (held > 0) {
        held++;
    }
    if (held > 12 && held % 3 == 0) {
        pad->menu.up = pad->hold > 0;
        pad->menu.down = pad->hold < 0;
    }
}

static void menu_run(const char *script, uint32_t hold, menu_times *times,
                     menu_open open)
{
    static vrx_menu menu;
    pad_state pad, pads[2];
    uint32_t saved, saved_options, named, idle;

menus:
    idle = 0;
    physics_wait();
    sat_video_high_res(false);
    sound_ready();
    sat_music_stop();
    vrx_night_set(0);
    vrx_menu_init(&menu, g_car_model, g_circuit);
    menu.night = g_night;
    vrx_menu_set_weather(&menu, g_weather);
    vrx_menu_set_reversed(&menu, g_reversed);
    if (script != NULL) {
        vrx_records_init(&g_records);
    }
    vrx_menu_set_records(&menu, &g_records);
    vrx_menu_set_options(&menu, &g_options, 1);
    vrx_menu_set_transmission(&menu, 1);
    vrx_menu_set_time_trial(&menu, 1);
    vrx_menu_set_two_players(&menu, g_car_model2);
    if (script == NULL) {
        career_ready();
        vrx_menu_set_career(&menu, &g_career);
        if (open == MENU_RESULT) {
            vrx_menu_career_result(&menu);
        } else if (open == MENU_RACE_OVER) {
            vrx_menu_race_over(&menu, g_last_place, g_last_cars);
        } else if (open == MENU_TWO_RESULT) {
            vrx_menu_two_result(&menu, g_two_place[0], g_two_place[1],
                                TWO_CARS);
        }
        vrx_menu_enter_name(&menu, &g_records_new);
        memset(&g_records_new, 0, sizeof g_records_new);
        vrx_menu_set_replay(&menu, open == MENU_RESULT ||
                                       open == MENU_RACE_OVER);
    }
    named = menu.record_changes;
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
        pads_read(pads);
        pad = pads[0];
        menu_join(&pad.menu, &pads[1].menu);
        pad.hold = pad.hold != 0 ? pad.hold : pads[1].hold;
        name_repeat(&menu, &pad);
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
                save_do(SAVE_CAREER);
            }
            if (menu.record_changes != named) {
                named = menu.record_changes;
                save_do(SAVE_RECORDS);
            }
            if (menu.option_changes != saved_options) {
                saved_options = menu.option_changes;
                save_do(SAVE_OPTIONS);
            }
            if (picked) {
                break;
            }
        }
        if (script == NULL) {
            uint32_t n = due;
            bool show = false;

            while (n-- > 0) {
                show |= vrx_show_idle(&idle, pads[0].any || pads[1].any ||
                                                 menu.screen !=
                                                     VRX_MENU_MAIN) != 0;
            }
            if (show) { /* nobody there */
                sat_menu_done();
                show_demo();
                show_title();
                open = MENU_MAIN;
                goto menus;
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
    g_two_on = script == NULL && menu.two_players != 0;
    g_time_trial = script == NULL && menu.time_trial != 0 &&
                   menu.career_race == 0 && !g_two_on;
    if (menu.two_players) {
        g_car_model2 = menu.car2;
    }
    g_reversed = menu.reversed;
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
        race_dropped();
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
        shifts_set(pad.shift, 0);
        physics_start(ticks, &pad.input, STOP_NEVER, 0);
        draw_world();
        draw_hud();
        frame_end();
    }
    race_left();
    records_from_race();
    if (finished) {
        podium_run();
    }
    vrx_career_race_end(&g_career, &g_race, !finished);
    save_do(SAVE_CAREER);
}

/* Arcade, a time trial or two players: from game_init to START after the
 * finish, or 5 s after it, or to QUIT in the pause menu. Returns whether the
 * race was finished. */
static bool arcade_race_run(void)
{
    pad_state pad, pads[2];
    bool finished, over;

    race_driven();
    if (vrx_track_reversed() && !g_two_on) {
        name_show("REVERSED");
    }
    while (true) {
        uint32_t ticks = frame_begin();
        uint16_t input_start = sat_time_now();

        pads_read(pads);
        pad = pads[0];
        if (g_two_on) { /* either of them pauses */
            menu_join(&pad.menu, &pads[1].menu);
            pad.reset |= pads[1].reset;
        }
        if (g_two_on || g_time_trial) {
            pad.check = pad.circuit = pad.car = false;
        }
        if (g_two_on) {
            pad.times = pad.camera = false;
        }
        stage_end(STAGE_INPUT, &input_start);
        /* The ticks of the last picture are done: draw them now, while the
         * second CPU runs the ticks of this one. */
        physics_wait();
        finished = g_two_on ? vrx_two_finished(&g_two) != 0
                            : g_race.phase == VRX_RACE_FINISHED;
        over = g_two_on ? vrx_two_over(&g_two) != 0
                        : finished && vrx_race_over(&g_race); /* D-CRR-10 */
        if (over || (finished ? pad.reset : race_paused(&pad, &ticks))) {
            finished = finished || over;
            break;
        }
        if (finished && !g_prompt && !g_two_on) {
            g_prompt = true;
            prompt_show();
        }
        shown_update();
        if (!g_pause.open) {
            sound_race();
        }
        if (pad.check || pad.circuit || pad.car) {
            race_dropped();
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
        g_look_backs[0] = pad.look_back;
        g_look_backs[1] = !g_pause.open && pads[1].look_back;
        name_fade();
        shifts_set(pad.shift, pads[1].shift);
        g_job.second = pads[1].input;
        physics_start(ticks, &pad.input, STOP_NEVER, 0);
        draw_world();
        draw_hud();
        frame_end();
    }
    race_left();
    records_from_race();
    if (g_ghost_new && g_time_trial) {
        save_do(SAVE_GHOST);
        g_ghost_new = false;
    }
    if (g_two_on) {
        g_two_place[0] = g_race.finish_place[0];
        g_two_place[1] = g_race.finish_place[1];
    } else if (finished && !g_time_trial) {
        podium_run();
    }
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

    career_ready(); /* before the blank handlers, see save_do */
    show_intro();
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
            bool finished = arcade_race_run();

            open = !finished || g_time_trial ? MENU_MAIN
                   : g_two_on                ? MENU_TWO_RESULT
                                             : MENU_RACE_OVER;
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
        for (i = 0; i < 4; i++) { /* CAREER is skipped */
            script[n++] = 'd';
        }
        script[n++] = 'a';
        script[n++] = 'a';
        screen = 0;
    } else if (screen == 5) { /* the options' list of controls (D-OPT-4) */
        for (i = 0; i < 4; i++) { /* CAREER is skipped */
            script[n++] = 'd';
        }
        script[n++] = 'a';
        script[n++] = 'd';
        script[n++] = 'd';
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

/* The ghost of a lap just driven and the records, saved and loaded again:
 * four ghosts in three places, so the oldest goes. */
static void saves_check(void)
{
    static const uint8_t store[] = { 1, 2, 3, 2, 4 };
    static const bool want[] = { false, true, true, true }; /* 1 .. 4 */
    uint32_t ticks;
    bool ok;
    int i;

    if (g_ghost.best.ticks == 0 && g_ghost.lap.count > 1) {
        /* No whole lap: what there is of one will do. */
        g_ghost.best = g_ghost.lap;
        g_ghost.best.ticks =
            (g_ghost.best.count - 1u) * VRX_GHOST_EVERY;
    }
    ticks = g_ghost.best.ticks;
    ok = ticks != 0;
    sat_host_printf("ghost of %lu ticks, %u poses\n", (unsigned long)ticks,
                    g_ghost.best.count);
    g_no_saves = false;
    sat_save_with_host();
    for (i = 0; i < (int)sizeof store; i++) {
        uint32_t from = g_blanks;

        g_ghost_key = store[i];
        save_do(SAVE_GHOST);
        sat_host_printf("ghost %d stored in %lu blanks\n", store[i],
                        (unsigned long)(g_blanks - from));
    }
    for (i = 0; i < 4; i++) {
        bool found;

        g_ghost_key = (uint32_t)i + 1u;
        save_do(SAVE_GHOST_LOAD);
        found = g_ghost.best.ticks == ticks;
        sat_host_printf("ghost %d: %s\n", i + 1, found ? "there" : "gone");
        ok = ok && found == want[i];
    }
    vrx_records_init(&g_records);
    sat_host_printf("record: place %d\n",
                    vrx_records_submit_lap(&g_records, VRX_RECORD_ARCADE, 0,
                                           0, ticks));
    save_do(SAVE_RECORDS);
    vrx_records_init(&g_records);
    save_do(SAVE_RECORDS_LOAD);
    ok = ok && g_records.entry[VRX_RECORD_ARCADE][0][VRX_RECORD_LAP][0]
                       .ticks == ticks;
    sat_host_printf(ok ? "SAVES: GOOD\n" : "SAVES: BAD\n");
}

void sat_game_run_feature(int kind, int circuit, unsigned seconds, int night)
{
    int i;

    g_no_saves = true;
    g_circuit = circuit;
    g_night = night;
    vdp_sync_vblank_in_set(on_blank_in, NULL);
    vdp_sync_vblank_out_set(on_blank_out, NULL);
    switch (kind) {
    case SAT_FEATURE_TWO:
    case SAT_FEATURE_TIME_TRIAL:
    case SAT_FEATURE_SAVES:
        g_two_on = kind == SAT_FEATURE_TWO;
        g_time_trial = !g_two_on;
        g_car_model2 = 1;
        game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
        race_measure(g_race.go_tick + (seconds == 0 ? 15 : seconds) *
                                          VRX_SIM_HZ);
        sat_host_printf("laps %u, best %lu, second player tick %lu\n",
                        g_lap.laps_completed,
                        (unsigned long)g_lap.best_ticks,
                        (unsigned long)g_two.second.tick);
        if (kind == SAT_FEATURE_SAVES) {
            saves_check();
        }
        break;
    case SAT_FEATURE_INTRO:
        show_intro();
        break;
    case SAT_FEATURE_TITLE:
        show_title();
        break;
    case SAT_FEATURE_DEMO:
        show_demo();
        break;
    default:
        game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
        for (i = 0; i < g_race.car_count; i++) {
            g_race.finish_place[i] = (uint8_t)(g_race.car_count - i);
        }
        g_race.finish_place[0] = 1;
        g_race.finish_place[g_race.car_count - 1] =
            (uint8_t)g_race.car_count;
        podium_run();
        break;
    }
    sat_host_printf("RESULT: DONE\n");
}
