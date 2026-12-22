#ifndef VRX_CORE_VRX_DETERMINISM_H
#define VRX_CORE_VRX_DETERMINISM_H

/* Determinism check (S4-1, D-S4-2/D-S4-11): one scripted run whose state
 * hashes must be the same on every platform. The PC tests and the Saturn
 * disc both run it against the table below, so either side drifting is
 * caught.
 *
 * Usage: initialise circuit v1, vrx_sim_reset, then for tick t = 0 ..
 * VRX_DETERMINISM_TICKS - 1 step with vrx_determinism_input(t). After every
 * VRX_DETERMINISM_INTERVAL ticks compare vrx_state_hash with the next entry.
 * The caller owns the loop so it can time the steps. No I/O, no float. */

#include <stdint.h>

#include "core/vrx_sim.h"

#define VRX_DETERMINISM_TICKS    1800u
#define VRX_DETERMINISM_INTERVAL 600u
#define VRX_DETERMINISM_HASHES \
    (VRX_DETERMINISM_TICKS / VRX_DETERMINISM_INTERVAL)

/* A change here means the simulation changed: re-pin only together with a
 * recorded decision to change the physics. */
extern const uint32_t vrx_determinism_expected[VRX_DETERMINISM_HASHES];

/* Scripted throttle, brake and steering for step number `tick`. */
void vrx_determinism_input(uint32_t tick, vrx_sim_input *out);

/* FNV-1a style hash, one 32-bit word at a time, over tick, position,
 * velocity, rotation, angular velocity, wheels, rpm, gear, surface and
 * barrier contact. Hashes values, not bytes: independent of byte order and
 * struct padding. */
uint32_t vrx_state_hash(const vrx_sim_state *s);

/* Second check (S4-3): a driven run with lap timing. From vrx_sim_reset and
 * vrx_lap_init, step with vrx_determinism_drive until VRX_DETERMINISM_LAPS
 * laps are done, then compare lap times (ticks) and the state hash. */
#define VRX_DETERMINISM_LAPS 1
extern const uint32_t vrx_determinism_lap_ticks[VRX_DETERMINISM_LAPS];
extern const uint32_t vrx_determinism_laps_hash;

/* Third check: the start of the real race, when all cars are close together.
 * vrx_race_start with six cars, the player in the last slot, then this many
 * steps with vrx_determinism_drive: the countdown and 15 s of racing. Compare
 * vrx_race_hash (ai/vrx_race.h). */
#define VRX_DETERMINISM_RACE_TICKS (180u + 900u)
extern const uint32_t vrx_determinism_race_hash;
/* The same start on the off-road figure 8 (vrx_circuits.h). */
extern const uint32_t vrx_determinism_offroad_race_hash;
extern const uint32_t vrx_determinism_sidewinder_race_hash; /* D-SW-6 */
extern const uint32_t vrx_determinism_maple_race_hash; /* D-ASP-4 */
extern const uint32_t vrx_determinism_trial_race_hash;
extern const uint32_t vrx_determinism_big_dukes_race_hash; /* D-BD-1 */

/* Fourth check: a one-lap race from the grid on the figure 8, the player in
 * the last slot, until VRX_RACE_FINISHED: over the bridge and through the
 * tunnel. Alone, and with six cars. */
typedef struct vrx_determinism_lap_race {
    uint8_t cars;
    uint32_t ticks; /* vrx_race_tick at the finish */
    uint32_t hash;  /* vrx_race_hash */
} vrx_determinism_lap_race;
#define VRX_DETERMINISM_OFFROAD_LAPS 2
extern const vrx_determinism_lap_race
    vrx_determinism_offroad_lap[VRX_DETERMINISM_OFFROAD_LAPS];

/* Test driver, not an opponent: steers at a point five segments ahead and
 * holds 11-13 m/s, which every corner of circuit v1 allows. Repeatable. */
void vrx_determinism_drive(const vrx_sim_state *sim, vrx_sim_input *out);

/* Compare the inline fx32 operations, the platform's divider included, with
 * the reference versions in fx32.c: every pair of edge values plus `pairs`
 * pseudo-random pairs (S4-2). Returns the number of differences. Saturates
 * on purpose, so it leaves the sticky flag cleared; not for
 * VRX_FP_CHECK_OVERFLOW builds. */
uint32_t vrx_determinism_math_errors(uint32_t pairs);

#endif /* VRX_CORE_VRX_DETERMINISM_H */
