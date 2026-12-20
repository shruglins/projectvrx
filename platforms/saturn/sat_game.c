/* Game loop (S4-3). See sat_game.h. */

#include "sat_game.h"

#include <yaul.h>

#include <stdio.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "core/vrx_prof.h"
#include "graphics/vrx_camera_fx.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_road_quads.h"
#include "sat_check.h"
#include "sat_host.h"
#include "sat_hud.h"
#include "sat_time.h"
#include "sat_video.h"
#include "world/vrx_circuits.h"
#include "world/vrx_lap.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

#define BLANKS_PER_FRAME 2u
#define MAX_TICKS        8u         /* per picture, as on the PC; beyond it
                                     * the game slows down */
#define STEER_LOCK       ((fx32)2048) /* turn units, as on the PC */

typedef struct pad_state {
    vrx_sim_input input;
    bool reset; /* pressed since the last frame */
    bool check; /* pressed since the last frame */
    bool times; /* pressed since the last frame */
    bool car;   /* Y: next car model, pressed since the last frame */
    bool circuit; /* R or Z: next circuit, pressed since the last frame */
} pad_state;

/* What the time of a picture goes into. VDP1 draws beside the CPU. */
typedef enum stage {
    STAGE_INPUT,   /* pad, or the test driver */
    STAGE_PHYSICS, /* all ticks of the picture, lap clock */
    STAGE_ROAD,    /* camera, view and road quads */
    STAGE_OBJECTS, /* cars and scenery, sorting */
    STAGE_COMMANDS, /* VDP1 command table and its transfer */
    STAGE_HUD,
    STAGE_ALL,     /* the whole CPU work */
    STAGE_VDP1,
    STAGE_COUNT
} stage;

static const char *const g_stage_name[STAGE_COUNT] = {
    "input", "physics", "road", "objects", "commands", "HUD", "all", "VDP1"
};

typedef struct frame_stats {
    uint32_t frames, late, dropped_ticks; /* late: more than two ticks due */
    uint32_t max_ticks;
    uint32_t tick_max, tick_sum_us;       /* one physics step */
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

static volatile uint32_t g_blanks;
static uint32_t g_last_blank;
static vrx_race g_race;
#define g_sim (g_race.player)  /* car 0 */
#define g_lap (g_race.lap[0])
static vrx_render_scene g_opp_scene[VRX_RACE_MAX_OPPONENTS];
static vrx_car_spin g_opp_spin[VRX_RACE_MAX_OPPONENTS];
static vrx_render_scene g_scene;
static vrx_chase_camera_fx g_camera;
static vrx_car_spin g_spin;
static frame_stats g_stats;
static uint32_t g_ticks_due; /* in this picture */
static uint32_t g_stage_counts[STAGE_COUNT]; /* picture in progress */
#ifdef VRX_PROF_HEADER
uint32_t sat_prof_counts[VRX_PROF_COUNT];
int sat_prof_part;
uint16_t sat_prof_start;
static struct {
    uint32_t sum_us[VRX_PROF_COUNT], max[VRX_PROF_COUNT];
    uint32_t worst[VRX_PROF_COUNT]; /* of the slowest picture */
    uint32_t step[VRX_PROF_COUNT];  /* of the slowest physics step */
} g_parts;
#endif
static uint16_t g_all_start;
static bool g_show_times;
static int g_car_model;   /* the player's vrx_car_model_id */
static int g_circuit;     /* vrx_circuit_id, the test circuit at boot */
static int g_name_frames; /* pictures the name stays on screen */

static vrx_sim_state g_extra[MAX_EXTRA_CARS];
static vrx_car_spin g_extra_spin[MAX_EXTRA_CARS];
static int g_extra_count;

static void on_blank_in(void *work)
{
    (void)work;
    g_blanks++;
}

static void on_blank_out(void *work)
{
    (void)work;
    smpc_peripheral_intback_issue();
}

static void pad_read(pad_state *out)
{
    static bool was_start, was_x, was_y, was_right;
    smpc_peripheral_digital_t pad;
    bool start, x, y, right;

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
    out->car = y && !was_y;
    out->circuit = right && !was_right && !pad.pressed.button.l;
    out->reset = start && !was_start;
    out->check = right && !was_right && pad.pressed.button.l;
    out->times = x && !was_x;
    was_start = start;
    was_x = x;
    was_y = y;
    was_right = right;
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

    vrx_hud_values_get(&hud, &g_sim, &g_lap);
    sat_hud_update(&hud);
    stage_end(STAGE_HUD, &start);
}

/* A new race of `cars` on the grid, the player in the last place; with
 * `laps` 0 one car at the origin, the start line of circuit v1. */
static void race_begin(int cars, int laps)
{
    if (laps == 0) {
        vrx_race_init(&g_race, 1);
    } else {
        vrx_race_start(&g_race, cars, cars - 1, laps);
    }
    memset(g_opp_spin, 0, sizeof g_opp_spin);
}

static void stats_clear(void)
{
    g_stats = (frame_stats){ 0 };
    memset(g_stage_counts, 0, sizeof g_stage_counts);
#ifdef VRX_PROF_HEADER
    memset(&g_parts, 0, sizeof g_parts);
    memset(sat_prof_counts, 0, sizeof sat_prof_counts);
#endif
}

/* Loads g_circuit too: the determinism check leaves another one. */
static void game_init(int cars, int laps)
{
    vrx_circuit_load(g_circuit);
    race_begin(cars, laps);
    vrx_road_quads_init();
    (void)vrx_car_model_get(0); /* builds the models now, not in a picture */
    g_spin = (vrx_car_spin){ 0 };
    vrx_chase_camera_fx_reset(&g_camera);
    dbgio_puts("\x1b[H\x1b[2J");
    dbgio_flush();
    sat_hud_init();
    draw_hud();
    sat_hud_show(true);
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

static vrx_lap_event tick(const vrx_sim_input *input)
{
    uint16_t start = sat_time_now();
    uint32_t counts;
    vrx_lap_event event;
#ifdef VRX_PROF_HEADER
    uint32_t before[VRX_PROF_COUNT];
    int i;

    memcpy(before, sat_prof_counts, sizeof before);
#endif
    vrx_race_step(&g_race, input); /* every car, contact and laps */
    counts = sat_time_since(start);
#ifdef VRX_PROF_HEADER
    for (i = 0; i < VRX_PROF_COUNT && counts > g_stats.tick_max; i++) {
        g_parts.step[i] = sat_prof_counts[i] - before[i];
    }
#endif
    g_stats.tick_sum_us += sat_time_us(counts);
    g_stats.tick_max =
        counts > g_stats.tick_max ? counts : g_stats.tick_max;
    event = g_race.last_event[0];
    stage_end(STAGE_PHYSICS, &start);
    /* In parts: the timer wraps after 78 ms, which many ticks can take. */
    stage_end(STAGE_ALL, &g_all_start);
    return event;
}

/* Load test: the cars beside the player's, not sorted against the rest. */
static void draw_extra_cars(vrx_quad_list *list, const vrx_view *view)
{
    static vrx_render_scene scene;
    int i;

    for (i = g_extra_count - 1; i >= 0; i--) {
        vrx_scene_set_car(&scene, &g_extra[i]);
        scene.car_model = (g_car_model + 1 + i) % VRX_CAR_MODEL_COUNT;
        scene.flat_shading = 1;
        vrx_car_spin_update(&g_extra_spin[i], &scene);
        vrx_car_quads_add(list, view, &scene, &g_extra_spin[i]);
    }
}

static void draw_world(void)
{
    uint16_t start = sat_time_now();
    vrx_quad_list *list = sat_video_begin();
    vrx_view view;

    vrx_scene_set_car(&g_scene, &g_sim);
    g_scene.car_model = g_car_model;
    g_scene.flat_shading = 1;
    vrx_chase_camera_fx_update(&g_camera, &g_sim, &g_scene);
    vrx_view_set(&view, &g_scene);
    sat_video_horizon(vrx_view_horizon(&view));
    vrx_road_quads_add(list, &view, g_sim.track_hint);
    stage_end(STAGE_ROAD, &start);

    draw_extra_cars(list, &view);
    {
        int i, n = g_race.car_count - 1;

        for (i = 0; i < n; i++) {
            vrx_scene_set_body(&g_opp_scene[i], vrx_race_body(&g_race, i + 1),
                               g_sim.tick);
            /* The other models in turn (looks only). */
            g_opp_scene[i].car_model =
                (g_car_model + 1 + i) % VRX_CAR_MODEL_COUNT;
            g_opp_scene[i].flat_shading = 1;
            vrx_car_spin_update(&g_opp_spin[i], &g_opp_scene[i]);
        }
        vrx_object_quads_set_opponents(g_opp_scene, g_opp_spin, n);
    }
    vrx_car_spin_update(&g_spin, &g_scene);
    vrx_object_quads_add(list, &view, &g_scene, &g_spin, g_sim.track_hint);
    stage_end(STAGE_OBJECTS, &start);

    g_stats.quads = list->count;
    g_stats.quads_max =
        list->count > g_stats.quads_max ? list->count : g_stats.quads_max;
    g_stats.quads_dropped += list->dropped;
    g_stage_counts[STAGE_VDP1] = sat_video_plot_time();
    sat_video_draw();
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

/* A name on the top line for two seconds. */
static void name_show(const char *name)
{
    g_name_frames = 60;
    if (!g_show_times) {
        dbgio_printf("\x1b[H %-20s\n", name);
        dbgio_flush();
    }
}

/* Y: the next car model. */
static void car_next(void)
{
    g_car_model = (g_car_model + 1) % VRX_CAR_MODEL_COUNT;
    name_show(vrx_car_model_name(g_car_model));
}

/* R or Z: the next circuit and a new race on it. */
static void circuit_next(void)
{
    g_circuit = (g_circuit + 1) % VRX_CIRCUIT_COUNT;
    game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
    name_show(vrx_circuit_get(g_circuit)->name);
}

static void name_fade(void)
{
    if (g_name_frames > 0 && --g_name_frames == 0 && !g_show_times) {
        dbgio_printf("\x1b[H %-20s\n", "");
        dbgio_flush();
    }
}

/* Sky and ground alone, for pages of text. */
static void clear_picture(void)
{
    sat_hud_show(false);
    sat_video_begin();
    sat_video_draw();
    sat_video_show();
    dbgio_puts("\x1b[H\x1b[2J");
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
        g_stats.worst_segment = (uint32_t)g_sim.track_hint;
    }
#ifdef VRX_PROF_HEADER
    vrx_prof_enter(VRX_PROF_NONE); /* the rest of this picture */
    for (i = 0; i < VRX_PROF_COUNT; i++) {
        uint32_t counts = sat_prof_counts[i];

        g_parts.sum_us[i] += sat_time_us(counts);
        g_parts.max[i] = counts > g_parts.max[i] ? counts : g_parts.max[i];
        g_parts.worst[i] = worst ? counts : g_parts.worst[i];
        sat_prof_counts[i] = 0;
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

void sat_game_run(void)
{
    pad_state pad;

    game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
    while (true) {
        uint32_t ticks = frame_begin();
        uint16_t input_start = sat_time_now();

        pad_read(&pad);
        stage_end(STAGE_INPUT, &input_start);
        if (pad.check) {
            clear_picture();
            sat_check_run();
            dbgio_puts("\n START: back to the game\n");
            dbgio_flush();
            vdp2_sync();
            do {
                frame_begin();
                pad_read(&pad);
            } while (!pad.reset);
            game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
            continue;
        }
        if (pad.circuit) {
            circuit_next();
            continue;
        }
        if (pad.times) {
            g_show_times = !g_show_times;
            dbgio_puts("\x1b[H\x1b[2J");
            dbgio_flush();
        }
        if (pad.reset) {
            /* START: back to the grid */
            race_begin(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
        }
        if (pad.car) {
            car_next(); /* looks only: the race goes on */
        }
        name_fade();
        while (ticks-- > 0) {
            tick(&pad.input);
        }
        draw_world();
        draw_hud();
        frame_end();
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
                    (unsigned long)(g_stats.tick_sum_us / ticks),
                    (unsigned long)sat_time_us(g_stats.tick_max));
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
                        (unsigned long)sat_time_us(g_parts.step[i]));
    }
#endif
}

/* Drive the race from game_init to tick `end`, or to the finish with
 * `end` 0, and report the stage times from the release on. */
static void race_measure(uint32_t end)
{
    uint32_t start = 0, blanks = 0;
    bool released = false;

    while (end != 0 ? g_sim.tick < end : g_race.phase != VRX_RACE_FINISHED) {
        uint32_t ticks;

        if (!released && g_race.phase != VRX_RACE_COUNTDOWN) {
            /* Measure from the release: the grid stands still before. */
            released = true;
            stats_clear();
            start = g_sim.tick;
            blanks = g_blanks;
        }
        ticks = frame_begin();
        while (ticks-- > 0 && (end != 0 ? g_sim.tick < end
                                        : g_race.phase != VRX_RACE_FINISHED)) {
            vrx_sim_input input;
            uint16_t input_start = sat_time_now();

            vrx_determinism_drive(&g_sim, &input);
            stage_end(STAGE_INPUT, &input_start);
            tick(&input);
        }
        draw_world();
        draw_hud();
        frame_end();
    }
    blanks = g_blanks - blanks;
    clear_picture();
    report_stages(g_sim.tick - start, blanks, g_race.car_count);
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

void sat_game_run_race(int circuit, unsigned seconds)
{
    uint32_t end;

    seconds = seconds == 0 ? 15 : seconds;
    g_circuit = circuit;
    game_init(RACE_CARS, VRX_RACE_LAPS_DEFAULT);
    end = g_race.go_tick + seconds * VRX_SIM_HZ;
    sat_host_printf("RACE START, %s, %u s\n",
                    vrx_circuit_get(circuit)->name, seconds);
    race_measure(end);
    if (end != VRX_DETERMINISM_RACE_TICKS) {
        sat_host_printf("race %08lx\nRESULT: DONE, no PC result for this "
                        "length\n", (unsigned long)vrx_race_hash(&g_race));
        return;
    }
    race_check(circuit == VRX_CIRCUIT_OFFROAD_8
                   ? vrx_determinism_offroad_race_hash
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
