#ifndef VRX_AI_VRX_RACE_H
#define VRX_AI_VRX_RACE_H

/* A race of up to six cars (S5, D-S5-1, D-S5-18). Car 0 is the player: the
 * existing vrx_sim_state, full physics, driven by the caller's input. Cars
 * 1..VRX_RACE_MAX_CARS-1 are opponents (vrx_opponent.h). Each car has its
 * own lap state.
 *
 * One race tick, always in this order: player step, opponents 1..n-1,
 * car-to-car contact for pairs (i, j), i < j ascending (vrx_contact.h),
 * lap updates 0..n-1. With car_count 1 the player's state and lap evolve
 * bit-identically to stepping them by hand (the S4 game).
 *
 * fx32 and integer ticks only, no heap, no I/O, no SDL or console headers
 * (spec principle 1). Reads the track singleton, never writes it. */

#include <stdint.h>

#include "ai/vrx_opponent.h"
#include "core/vrx_sim.h"
#include "world/vrx_lap.h"

#define VRX_RACE_MAX_CARS 6
#define VRX_RACE_MAX_OPPONENTS (VRX_RACE_MAX_CARS - 1)

typedef struct vrx_race {
    uint8_t car_count;                         /* 1..VRX_RACE_MAX_CARS */
    vrx_sim_state player;                      /* car 0 */
    vrx_opponent opponent[VRX_RACE_MAX_OPPONENTS]; /* car k = opponent[k-1] */
    vrx_lap_state lap[VRX_RACE_MAX_CARS];
    vrx_lap_event last_event[VRX_RACE_MAX_CARS]; /* of the last tick */
    uint8_t contact[VRX_RACE_MAX_CARS]; /* 1 = touched another car */
} vrx_race;

/* Player reset at the origin (vrx_sim_reset), opponents reset and held at
 * the origin, lap states cleared. car_count is clamped to 1..MAX. */
void vrx_race_init(vrx_race *r, int car_count);

/* One race tick (order above). */
void vrx_race_step(vrx_race *r, const vrx_sim_input *player_input);

/* Sim tick of the race (the player's). */
uint32_t vrx_race_tick(const vrx_race *r);

/* Body of car 0..car_count-1; NULL outside that range. */
const vrx_vehicle_state *vrx_race_body(const vrx_race *r, int car);

/* Nearest segment of a car (its track hint). */
int vrx_race_segment(const vrx_race *r, int car);

#endif /* VRX_AI_VRX_RACE_H */
