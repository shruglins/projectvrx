/* HUD numbers (S4-3). See vrx_hud_values.h. */

#include "graphics/vrx_hud_values.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ai/vrx_race.h"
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
    /* No call for a sixth gear from who shifts by hand (D-TRN-4). */
    out->upshift = v->engine_rpm >= VRX_DRIVETRAIN_UPSHIFT_RPM &&
                   !(sim->manual && out->gear >= VRX_DRIVETRAIN_GEARS);
    out->lap = lap->laps_completed + 1u;
    out->current_ticks = lap->current_ticks;
    out->lap_running = lap->phase == VRX_LAP_RUNNING;
    out->last_ticks = lap->last_ticks;
    out->best_ticks = lap->best_ticks;
}

const char *vrx_hud_gear_text(int gear)
{
    static const char *const text[VRX_DRIVETRAIN_GEARS + 1] = {
        "R", "1", "2", "3", "4", "5"
    };

    return text[gear < 0 ? 0 : gear > VRX_DRIVETRAIN_GEARS
                                   ? VRX_DRIVETRAIN_GEARS : gear];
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

void vrx_hud_race_get(vrx_hud_race *out, const struct vrx_race *race)
{
    int cd;

    memset(out, 0, sizeof *out);
    out->damage = -1;
    if (race == NULL || race->phase == VRX_RACE_FREE) {
        return;
    }
    out->shown = 1;
    out->place = race->position[0];
    out->cars = race->car_count;
    out->laps = race->laps;
    out->lap = race->crossings[0] < 1 ? 1
               : race->crossings[0] > race->laps ? race->laps
                                                 : race->crossings[0];
    if (vrx_race_damage_on(race)) {
        out->damage = (int)((vrx_race_damage(race) * (int64_t)100 + 65535) >>
                            16);
    }
    cd = vrx_race_countdown(race);
    if (cd > 0) {
        out->banner = VRX_HUD_BANNER_COUNT;
        snprintf(out->banner_text, sizeof out->banner_text, "%d", cd);
    } else if (race->phase == VRX_RACE_RUNNING &&
               vrx_race_tick(race) - race->go_tick < VRX_SIM_HZ) {
        out->banner = VRX_HUD_BANNER_GO;
        snprintf(out->banner_text, sizeof out->banner_text, "GO");
    } else if (race->phase == VRX_RACE_FINISHED) {
        out->banner = VRX_HUD_BANNER_FINISHED;
        snprintf(out->banner_text, sizeof out->banner_text, "FINISHED P%d",
                 race->finish_place[0]);
    }
}

/* Measured 2026-12-20 on the PC (D-S4-18). */
const uint32_t vrx_hud_laps_hash = 0xf69cfa82u;

uint32_t vrx_hud_hash(uint32_t hash, const vrx_hud_values *values)
{
    char now[12], last[12], best[12], text[80];
    const char *p;

    vrx_hud_format_current(values, now, sizeof now);
    vrx_hud_format_time(values->last_ticks, last, sizeof last);
    vrx_hud_format_time(values->best_ticks, best, sizeof best);
    snprintf(text, sizeof text, "%d %d %d %d %u %s %s %s", values->kmh,
             values->gear, values->rpm, values->upshift, values->lap, now,
             last, best);
    for (p = text; *p != '\0'; p++) {
        hash = (hash ^ (uint8_t)*p) * 16777619u;
    }
    return hash;
}
