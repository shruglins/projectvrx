#ifndef VRX_PHYSICS_VRX_BARRIER_H
#define VRX_PHYSICS_VRX_BARRIER_H

/* Track boundary collision response (S3b-5, D-S3-34/35).
 *
 * The barrier geometry comes from vrx_track_barrier() (engine/world); this
 * module only resolves the car against it. The car's outline is five
 * body-fixed points - the nose tip and the four body corners - turned by
 * yaw only. Each point found beyond the barrier gets a planar rigid-body
 * impulse (CoM velocity + yaw rate) and is pushed back to the line.
 *
 * The contact is off-centre, so a hit also turns the car along the wall.
 * That matters because the car has no reverse gear (D-S2d-6): a plain
 * clamp of the CoM would leave it stuck nose-first. fx32-only, no I/O. */

#include "core/vrx_sim.h" /* vrx_vehicle_state */
#include "math/fx32.h"

#define VRX_BARRIER_POINT_COUNT 5

/* Outline (m, Q16.16; body frame). Matches the car mesh (D-S3-27): nose
 * tip +2.60, body +-1.90; half width 0.85 = wheel outer faces. */
#define VRX_BARRIER_NOSE_Z     ((fx32)170394) /* 2.60 m */
#define VRX_BARRIER_BODY_Z     ((fx32)124518) /* 1.90 m */
#define VRX_BARRIER_HALF_WIDTH ((fx32)55706)  /* 0.85 m */
/* No outline point is farther than this from the CoM. */
#define VRX_BARRIER_REACH      ((fx32)(3 * 65536))

/* Fraction of the impact speed returned; none below the rest speed, so a
 * car leaning on the wall does not buzz. */
#define VRX_BARRIER_RESTITUTION ((fx32)13107) /* 0.2 */
#define VRX_BARRIER_REST_SPEED  ((fx32)65536) /* 1 m/s */
/* Scrape friction: kept low so the car can slide off under power. */
#define VRX_BARRIER_FRICTION    ((fx32)6554)  /* 0.1 */

/* Drive-away assist: with the nose on the wall below ASSIST_SPEED, throttle
 * plus steering pivots the car at this yaw rate in the steered direction.
 * The tyres resist pivoting at rest, so without it a car stopped within
 * ~10 deg of square stays pinned for 10-30 s (measured 2026-12-19, even
 * with a frictionless wall) and there is no reverse gear to back out. */
#define VRX_BARRIER_ASSIST_SPEED ((fx32)65536) /* 1 m/s */
#define VRX_BARRIER_ASSIST_YAW   ((fx32)45875) /* 0.7 rad/s */

/* World position (y = CoM height) of outline point i, 0 = nose tip. */
void vrx_barrier_point(const vrx_vehicle_state *v, int i, fx32 out[3]);

/* Resolve the car against the barrier near segment `hint` (the sim's
 * track_hint). Returns 1 when any point touched. Without a track, or with
 * the whole outline inside, the state is left bit-identical. */
int vrx_barrier_solve(vrx_vehicle_state *v, int hint);

#endif /* VRX_PHYSICS_VRX_BARRIER_H */
