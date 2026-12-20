#ifndef VRX_AI_VRX_OPPONENT_H
#define VRX_AI_VRX_OPPONENT_H

/* Opponent car (S5, D-S5-14): a light line-following motion model instead
 * of the player's full tyre and suspension step, because six full steps do
 * not fit the Saturn's frame (D-S4-19).
 *
 * The body is a vrx_vehicle_state so the barrier solve, car-to-car contact
 * and the render scene treat every car the same way. Only position,
 * velocity, yaw, yaw rate, steering angle and wheel speeds change; ride
 * height, pitch, roll and suspension lengths keep their vrx_sim_reset
 * values (flat ground). fx32 only, no I/O, no heap; no SDL or console
 * headers (spec principle 1). */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "math/fx32.h"

typedef struct vrx_opponent {
    vrx_vehicle_state body;
    int16_t track_hint;      /* last nearest segment (vrx_track_detect) */
    uint16_t surface;        /* vrx_surface under the car */
    uint16_t barrier_contact;/* 1 when the barrier was touched last tick */
    uint16_t held;           /* 1 = parked: the step does not move it */
} vrx_opponent;

/* Standing car at the origin, yaw 0, held (vrx_sim_reset attitude). */
void vrx_opponent_reset(vrx_opponent *o);

/* Put the car at (x, z) facing yaw, at standstill. Height, pitch, roll and
 * suspension stay at their reset values. */
void vrx_opponent_place(vrx_opponent *o, fx32 x, fx32 z, fx_turn yaw);

/* Advance one tick. A held car does not move. */
void vrx_opponent_step(vrx_opponent *o);

#endif /* VRX_AI_VRX_OPPONENT_H */
