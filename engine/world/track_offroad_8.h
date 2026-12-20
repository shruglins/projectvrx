#ifndef VRX_WORLD_TRACK_OFFROAD_8_H
#define VRX_WORLD_TRACK_OFFROAD_8_H

/* Off-road circuit "figure 8" (S5-8, D-S5-23): two banked loops joined by
 * two straights that cross at different heights - the upper one on a
 * bridge, the lower one through a tunnel under it. The lower straight is
 * gravel with bumps. Layout notes in track_offroad_8.c. */

#include "world/vrx_track.h"

#define VRX_TRACK_OFFROAD_8_COUNT ((uint16_t)30)

extern const vrx_track_cp vrx_track_offroad_8[VRX_TRACK_OFFROAD_8_COUNT];
extern const vrx_track_cp_ext vrx_track_offroad_8_ext[VRX_TRACK_OFFROAD_8_COUNT];

#endif /* VRX_WORLD_TRACK_OFFROAD_8_H */
