/* PC development driver (S1c, extended S2a): accumulator-based
 * fixed-timestep loop (spec section 7). The wall clock is integer
 * milliseconds only; every sim step is a pure engine-core call.
 * Simulation time is the tick counter - no double is used for simulation
 * time anywhere.
 *
 * Scheduling: ticks_due = floor(elapsed_ms * 3 / 50) (exact, drift-free).
 * A frame that runs late simply owes more ticks, which the next frames
 * catch up on, capped at MAX_TICKS_PER_FRAME per iteration so one slow
 * frame cannot freeze the driver.
 *
 * Demo run (15 s): 6 s full throttle, full brake to rest, then a 3 s
 * cornering preview - an external 4000 N force along the body heading,
 * applied 0.75 m left of the CoM, so the offset moment yaws the car
 * right (S2a rigid-body integration; docs/physics.md). Telemetry to
 * stdout at 10 Hz (spec 18 item 7; extended view lands with S2). */

#include <stdint.h>
#include <stdio.h>

#include "core/vrx_core.h"
#include "core/vrx_sim.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static int64_t pc_now_ms(void)
{
    return (int64_t)GetTickCount64();
}

static void pc_sleep_ms(int64_t ms)
{
    if (ms > 0) {
        Sleep((DWORD)ms);
    }
}
#else
#include <time.h>

static int64_t pc_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + (int64_t)ts.tv_nsec / 1000000;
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
#endif

#define SIM_RUN_MS        15000  /* demo length: 15 s at 60 Hz */
#define MAX_TICKS_PER_FRAME 8    /* catch-up cap per driver iteration */
#define TELEMETRY_EVERY     6    /* ticks -> 10 Hz telemetry dump */
#define BRAKE_AT_TICK    360     /* 6 s of full throttle, then full brake */
#define CORNER_AT_TICK  720      /* 12 s mark: cornering preview starts */
#define CORNER_END_TICK 900      /* preview runs 3 s, then force removed */
#define CORNER_FORCE_N  4000     /* N along the body heading */
#define CORNER_OFFSET_X ((fx32)-49152)  /* -0.75 m, body X (left of CoM) */

static void telemetry(const vrx_sim_state *sim)
{
    char line[256];
    vrx_sim_telemetry_format(sim, line, (int)sizeof line);
    printf("%s\n", line);
}

int main(void)
{
    vrx_sim_state sim;
    vrx_sim_input input;
    int64_t start_ms;
    int ticks_target;
    uint32_t last_telemetry_tick = 0;

    printf("%s %s (PC development build)\n",
           vrx_core_name(), vrx_core_version());

    vrx_sim_reset(&sim);
    input.throttle = VRX_ONE;
    input.brake = VRX_ZERO;
    input.steering = VRX_ZERO;

    ticks_target = (int)vrx_sim_ticks_due(SIM_RUN_MS);
    start_ms = pc_now_ms();

    while ((int64_t)ticks_target > (int64_t)sim.tick) {
        int64_t now_ms = pc_now_ms() - start_ms;
        int64_t due = vrx_sim_ticks_due(now_ms);
        int64_t want = due - (int64_t)sim.tick;
        int i;

        if (want > MAX_TICKS_PER_FRAME) {
            want = MAX_TICKS_PER_FRAME;
        }
        for (i = 0; i < want; i++) {
            if (sim.tick == BRAKE_AT_TICK) {
                input.throttle = VRX_ZERO;
                input.brake = VRX_ONE;
            }
            if (sim.tick == CORNER_AT_TICK) {
                input.throttle = VRX_ZERO;
                input.brake = VRX_ZERO;
            }
            if (sim.tick >= CORNER_AT_TICK && sim.tick < CORNER_END_TICK) {
                /* External force follows the body heading (fx32 trig in
                 * the driver; the engine path stays pure fx32). */
                fx_vec3 fwd;
                fx_vec3 F;
                fx_vec3 corner_off;
                fwd.x = fx_sin(sim.vehicle.rotation[0]);
                fwd.y = VRX_ZERO;
                fwd.z = fx_cos(sim.vehicle.rotation[0]);
                F = fx_vec3_scale(fwd, fx32_from_int(CORNER_FORCE_N));
                corner_off.x = CORNER_OFFSET_X;
                corner_off.y = VRX_ZERO;
                corner_off.z = VRX_ZERO;
                vrx_sim_set_external_force(&sim, F, corner_off);
            } else if (sim.tick == CORNER_END_TICK) {
                fx_vec3 zero = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
                vrx_sim_set_external_force(&sim, zero, zero);
            }
            vrx_sim_step(&sim, &input);
            if (sim.tick - last_telemetry_tick >= TELEMETRY_EVERY) {
                telemetry(&sim);
                last_telemetry_tick = sim.tick;
            }
        }
        if (want == 0) {
            pc_sleep_ms(1);
        }
    }

    if (last_telemetry_tick != sim.tick) {
        telemetry(&sim);
    }
    printf("done: %u ticks (%d ms at %d Hz)\n",
           sim.tick, (int)(SIM_RUN_MS), VRX_SIM_HZ);
    return 0;
}
