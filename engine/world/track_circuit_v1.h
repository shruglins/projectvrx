#ifndef VRX_WORLD_TRACK_CIRCUIT_V1_H
#define VRX_WORLD_TRACK_CIRCUIT_V1_H

/* Prototype 01 test circuit control points (S3b-7, D-S3-23).
 *
 * A stadium "0" (owner directive: "really simple... two straight lines
 * and 2 curves"): two 120 m straights (x = 0 and x = -80, z in
 * [-60, 60]) joined by two R = 40 m semicircular curves. 16 control
 * points at ~30 m spacing -> 256 segments at 16 samples/span (D-S3-13).
 * Constant width 12 m, no banking, all dry asphalt, flat ground.
 *
 * Placement (load-bearing): cp0 = world origin on the right straight,
 * cp1/cp_last symmetric about it, so segment 0 sits at the origin with
 * tangent +Z - exactly where vrx_sim_reset spawns the car (yaw 0 =
 * nose +Z, main.c never repositions): the car starts ON the
 * start/finish line facing the direction of travel.
 *
 * Known limitation (D-S3-22): no boundary containment yet - the car
 * can drive off into the grass (mu 0.45 is the only off-track effect);
 * R resets. Spec 14 criterion 6 stays open until S3b-5 is un-deferred. */

#include "world/vrx_track.h"

#define VRX_TRACK_CIRCUIT_V1_COUNT ((uint16_t)16)

extern const vrx_track_cp vrx_track_circuit_v1[VRX_TRACK_CIRCUIT_V1_COUNT];

#endif /* VRX_WORLD_TRACK_CIRCUIT_V1_H */