#ifndef VRX_WORLD_TRACK_CIRCUIT_V1_H
#define VRX_WORLD_TRACK_CIRCUIT_V1_H

/* Provisional test circuit control points (S3b-2).
 *
 * PROVISIONAL - a simple closed 16-point loop (ellipse-ish, ~60-93 m
 * control-point spacing) for generation sanity only. The final
 * Prototype 01 test circuit (spec section 14, with authored banking,
 * surfaces and checkpoint layout) is S3b-7 and replaces this table in
 * the same slot (docs/track_format.md section 10). */

#include "world/vrx_track.h"

#define VRX_TRACK_CIRCUIT_V1_COUNT ((uint16_t)16)

extern const vrx_track_cp vrx_track_circuit_v1[VRX_TRACK_CIRCUIT_V1_COUNT];

#endif /* VRX_WORLD_TRACK_CIRCUIT_V1_H */