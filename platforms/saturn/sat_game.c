/* Game loop (S4-3). See sat_game.h. */

#include "sat_game.h"

#include <yaul.h>

#include <stdio.h>

#include "core/vrx_determinism.h"
#include "graphics/vrx_hud_values.h"
#include "sat_check.h"
#include "sat_host.h"
#include "sat_time.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_lap.h"
#include "world/vrx_track.h"

#define BLANKS_PER_FRAME 2u
#define MAX_TICKS        8u         /* per picture, as on the PC; beyond it
                                     * the game slows down */
#define STEER_LOCK       ((fx32)2048) /* turn units, as on the PC */

typedef struct pad_state {
    vrx_sim_input input;
    bool reset; /* pressed since the last frame */
    bool check; /* pressed since the last frame */
} pad_state;

typedef struct frame_stats {
    uint32_t frames, late, dropped_ticks; /* late: more than two ticks due */
    uint32_t max_ticks;
    uint32_t work_max, physics_max;       /* timer counts */
    uint32_t work_sum_us, physics_sum_us;
} frame_stats;

static volatile uint32_t g_blanks;
static uint32_t g_last_blank;
static vrx_sim_state g_sim;
static vrx_lap_state g_lap;
static frame_stats g_stats;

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
    static bool was_start, was_z;
    smpc_peripheral_digital_t pad;
    bool start, z;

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
    z = pad.pressed.button.z;
    out->reset = start && !was_start;
    out->check = z && !was_z;
    was_start = start;
    was_z = z;
}

static void game_init(void)
{
    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_sim_reset(&g_sim);
    vrx_lap_init(&g_lap);
    g_stats = (frame_stats){ 0 };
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
    return due;
}

static vrx_lap_event tick(const vrx_sim_input *input)
{
    uint16_t start = sat_time_now();
    vrx_lap_event event;
    uint32_t counts;

    vrx_sim_step(&g_sim, input);
    event = vrx_lap_update(&g_lap, g_sim.vehicle.position, g_sim.tick);
    counts = sat_time_since(start);
    g_stats.physics_sum_us += sat_time_us(counts);
    if (counts > g_stats.physics_max) {
        g_stats.physics_max = counts;
    }
    return event;
}

/* Debug text until the HUD exists (S4-7). */
static void draw(void)
{
    vrx_hud_values hud;
    char now[12], last[12], best[12];

    vrx_hud_values_get(&hud, &g_sim, &g_lap);
    vrx_hud_format_current(&hud, now, sizeof now);
    vrx_hud_format_time(hud.last_ticks, last, sizeof last);
    vrx_hud_format_time(hud.best_ticks, best, sizeof best);
    dbgio_printf("\x1b[H\n PROJECT VRX\n\n"
                 " %3d km/h  gear %d  %4d rpm \n\n"
                 " LAP %u  %s\n LAST   %s\n BEST   %s\n\n"
                 " segment %3d  off road %s\n"
                 " late pictures %lu  \n\n"
                 " A/C throttle  B brake  </> steer\n"
                 " START restart  Z check\n",
                 hud.kmh, hud.gear, hud.rpm, hud.lap, now, last, best,
                 g_sim.track_hint,
                 g_sim.surface == VRX_SURFACE_DRY_ASPHALT ? "no " : "YES",
                 (unsigned long)g_stats.late);
    dbgio_flush();
    vdp2_sync();
}

static void frame_end(uint16_t start)
{
    uint32_t counts = sat_time_since(start);

    g_stats.work_sum_us += sat_time_us(counts);
    if (counts > g_stats.work_max) {
        g_stats.work_max = counts;
    }
}

void sat_game_run(void)
{
    pad_state pad;

    game_init();
    dbgio_puts("\x1b[H\x1b[2J");
    while (true) {
        uint32_t ticks = frame_begin();
        uint16_t start = sat_time_now();

        pad_read(&pad);
        if (pad.check) {
            dbgio_puts("\x1b[H\x1b[2J");
            sat_check_run();
            dbgio_puts("\n START: back to the game\n");
            dbgio_flush();
            vdp2_sync();
            do {
                frame_begin();
                pad_read(&pad);
            } while (!pad.reset);
            game_init();
            dbgio_puts("\x1b[H\x1b[2J");
            continue;
        }
        if (pad.reset) {
            vrx_sim_reset(&g_sim);
            vrx_lap_restart(&g_lap);
        }
        while (ticks-- > 0) {
            tick(&pad.input);
        }
        draw();
        frame_end(start);
    }
}

void sat_game_run_laps(void)
{
    uint32_t blanks, hash;
    bool ok = true;

    game_init();
    sat_host_printf("DRIVEN LAPS\n");
    blanks = g_blanks;
    while (g_lap.laps_completed < VRX_DETERMINISM_LAPS) {
        uint32_t ticks = frame_begin();
        uint16_t start = sat_time_now();

        while (ticks-- > 0 && g_lap.laps_completed < VRX_DETERMINISM_LAPS) {
            vrx_sim_input input;

            vrx_determinism_drive(&g_sim, &input);
            if (tick(&input) == VRX_LAP_EVENT_COMPLETED) {
                uint32_t want =
                    vrx_determinism_lap_ticks[g_lap.laps_completed - 1];

                ok = ok && g_lap.last_ticks == want;
                sat_host_printf("lap %u: %lu ticks, PC %lu\n",
                                g_lap.laps_completed,
                                (unsigned long)g_lap.last_ticks,
                                (unsigned long)want);
            }
        }
        draw();
        frame_end(start);
    }
    blanks = g_blanks - blanks;
    hash = vrx_state_hash(&g_sim);
    ok = ok && hash == vrx_determinism_laps_hash;
    sat_host_printf("state %08lx, PC %08lx\n", (unsigned long)hash,
                    (unsigned long)vrx_determinism_laps_hash);
    sat_host_printf("%lu ticks in %lu blanks, %lu pictures, %lu late, "
                    "max %lu ticks, %lu dropped\n",
                    (unsigned long)g_sim.tick, (unsigned long)blanks,
                    (unsigned long)g_stats.frames, (unsigned long)g_stats.late,
                    (unsigned long)g_stats.max_ticks,
                    (unsigned long)g_stats.dropped_ticks);
    sat_host_printf("us per tick: avg %lu max %lu; per picture: avg %lu "
                    "max %lu\n",
                    (unsigned long)(g_stats.physics_sum_us / g_sim.tick),
                    (unsigned long)sat_time_us(g_stats.physics_max),
                    (unsigned long)(g_stats.work_sum_us / g_stats.frames),
                    (unsigned long)sat_time_us(g_stats.work_max));
    sat_host_printf(ok ? "RESULT: SAME AS THE PC\n" : "RESULT: DIFFERENT\n");
}
