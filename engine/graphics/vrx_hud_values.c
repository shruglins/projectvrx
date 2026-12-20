/* HUD numbers (S4-3). See vrx_hud_values.h. */

#include "graphics/vrx_hud_values.h"

#include <stdio.h>

#include "math/fx_vec3.h"
#include "physics/vrx_drivetrain.h"

void vrx_hud_values_get(vrx_hud_values *out, const vrx_sim_state *sim,
                        const vrx_lap_state *lap)
{
    const vrx_vehicle_state *v = &sim->vehicle;
    fx_vec3 ground = { v->velocity[0], VRX_ZERO, v->velocity[2] };
    uint32_t speed = (uint32_t)fx_vec3_len(ground);

    /* Units of 2^-11 m/s, so that every fx32 speed fits. */
    out->kmh = (int)(((speed >> 5) * 36u + 5u * 2048u) / (10u * 2048u));
    out->gear = (int)(v->gear >> 16);
    out->rpm = (int)((v->engine_rpm >> 16) + (v->engine_rpm >> 15 & 1));
    out->upshift = v->engine_rpm >= VRX_DRIVETRAIN_UPSHIFT_RPM;
    out->lap = lap->laps_completed + 1u;
    out->current_ticks = lap->current_ticks;
    out->lap_running = lap->phase == VRX_LAP_RUNNING;
    out->last_ticks = lap->last_ticks;
    out->best_ticks = lap->best_ticks;
}

static int format(uint32_t ticks, char *buf, int cap)
{
    uint32_t seconds = ticks / VRX_SIM_HZ;

    return snprintf(buf, (size_t)cap, "%u:%02u.%02u",
                    (unsigned)(seconds / 60u), (unsigned)(seconds % 60u),
                    (unsigned)(ticks % VRX_SIM_HZ * 100u / VRX_SIM_HZ));
}

int vrx_hud_format_time(uint32_t ticks, char *buf, int cap)
{
    if (ticks == 0) {
        return snprintf(buf, (size_t)cap, "-:--.--");
    }
    return format(ticks, buf, cap);
}

int vrx_hud_format_current(const vrx_hud_values *values, char *buf, int cap)
{
    return values->lap_running ? format(values->current_ticks, buf, cap)
                               : vrx_hud_format_time(0, buf, cap);
}
