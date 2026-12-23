#ifndef VRX_GRAPHICS_VRX_HUD_VALUES_H
#define VRX_GRAPHICS_VRX_HUD_VALUES_H

/* The numbers the driver HUD shows, in integers (S4-3). Every platform draws
 * them its own way but takes them from here, so the HUDs always agree. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "world/vrx_lap.h"

typedef struct vrx_hud_values {
    int kmh;                /* ground-plane speed, rounded */
    int gear;               /* 1.., -1 = reverse */
    int rpm;                /* rounded */
    int upshift;            /* 1 at or above the upshift rpm */
    unsigned lap;           /* lap being driven, from 1 */
    uint32_t current_ticks; /* running lap */
    int lap_running;        /* 0: show no running time yet */
    uint32_t last_ticks;    /* 0 = none */
    uint32_t best_ticks;    /* 0 = none */
} vrx_hud_values;

void vrx_hud_values_get(vrx_hud_values *out, const vrx_sim_state *sim,
                        const vrx_lap_state *lap);

/* "M:SS.hh" from sim ticks (hundredths truncated); 0 ticks -> "-:--.--".
 * Returns the snprintf-style length. */
int vrx_hud_format_time(uint32_t ticks, char *buf, int cap);

/* The running lap: like vrx_hud_format_time, but 0:00.00 on the tick the
 * line is crossed. */
int vrx_hud_format_current(const vrx_hud_values *values, char *buf, int cap);

/* One character: the gear's number, or R. */
const char *vrx_hud_gear_text(int gear);

/* The race panel (S5-5, D-S5-18; Saturn D-HUD-1): what every platform
 * shows top left and in the middle. */
struct vrx_race;
typedef enum vrx_hud_banner {
    VRX_HUD_BANNER_NONE = 0,
    VRX_HUD_BANNER_COUNT,   /* the countdown, "3" "2" "1" */
    VRX_HUD_BANNER_GO,      /* the first second of racing */
    VRX_HUD_BANNER_FINISHED /* "FINISHED P2" */
} vrx_hud_banner;

typedef struct vrx_hud_race {
    int shown;            /* 0: a race without a grid (VRX_RACE_FREE) */
    int place, cars;      /* "POS place/cars" */
    int lap, laps;        /* "LAP lap/laps", lap kept within 1..laps;
                           * laps 0 = no end, "LAP lap" (D-GHO-1) */
    int banner;           /* vrx_hud_banner */
    char banner_text[16]; /* "3", "GO", "FINISHED P2" or "" */
    int damage;           /* percent, 0..100; -1 = car damage is off
                           * (career mode, D-CRR-3) */
} vrx_hud_race;

void vrx_hud_race_get(vrx_hud_race *out, const struct vrx_race *race);

/* Adds everything the HUD shows to an FNV-1a hash (start with
 * VRX_HUD_HASH_START), to compare platforms. */
#define VRX_HUD_HASH_START 0x811C9DC5u
uint32_t vrx_hud_hash(uint32_t hash, const vrx_hud_values *values);

/* vrx_hud_hash at every VRX_HUD_HASH_INTERVAL-th tick of the driven laps
 * (vrx_determinism.h). */
#define VRX_HUD_HASH_INTERVAL 30u
extern const uint32_t vrx_hud_laps_hash;

#endif /* VRX_GRAPHICS_VRX_HUD_VALUES_H */
