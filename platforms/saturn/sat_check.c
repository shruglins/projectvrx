/* Determinism check screen (S4-1). See sat_check.h. */

#include "sat_check.h"

#include <yaul.h>

#include <stdio.h>

#include "core/vrx_determinism.h"
#include "sat_host.h"
#include "sat_time.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_track.h"

#define MATH_PAIRS 20000u

static vrx_sim_state g_sim;

static void show(const char *line)
{
    dbgio_puts(line);
    sat_host_printf("%s", line);
}

static void present(void)
{
    dbgio_flush();
    vdp2_sync();
    vdp2_sync_wait();
}

bool sat_check_run(void)
{
    static char line[64];
    vrx_sim_input input;
    uint32_t tick, sum = 0, min = UINT32_MAX, max = 0, errors;
    bool ok = true;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_sim_reset(&g_sim);

    show("\n DETERMINISM CHECK\n\n");
    errors = vrx_determinism_math_errors(MATH_PAIRS);
    ok = errors == 0;
    snprintf(line, sizeof line, " math differences: %lu\n\n",
             (unsigned long)errors);
    show(line);
    show(" tick  this disc expected\n");
    present();

    for (tick = 1; tick <= VRX_DETERMINISM_TICKS; tick++) {
        uint16_t start;
        uint32_t counts;

        vrx_determinism_input(tick - 1, &input);
        start = sat_time_now();
        vrx_sim_step(&g_sim, &input);
        counts = sat_time_since(start);

        sum += counts;
        min = counts < min ? counts : min;
        max = counts > max ? counts : max;

        if (tick % VRX_DETERMINISM_INTERVAL == 0) {
            uint32_t want = vrx_determinism_expected[
                tick / VRX_DETERMINISM_INTERVAL - 1];
            uint32_t got = vrx_state_hash(&g_sim);

            ok = ok && got == want;
            snprintf(line, sizeof line, " %4lu  %08lx  %08lx %s\n",
                     (unsigned long)tick, (unsigned long)got,
                     (unsigned long)want, got == want ? "OK" : "DIFFERENT");
            show(line);
            present();
        }
    }

    snprintf(line, sizeof line,
             "\n step us: avg %lu min %lu max %lu\n",
             (unsigned long)sat_time_us(sum / VRX_DETERMINISM_TICKS),
             (unsigned long)sat_time_us(min), (unsigned long)sat_time_us(max));
    show(line);
    show(ok ? "\n RESULT: SAME AS THE PC\n" : "\n RESULT: DIFFERENT\n");
    present();
    return ok;
}
