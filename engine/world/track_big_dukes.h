#ifndef VRX_WORLD_TRACK_BIG_DUKES_H
#define VRX_WORLD_TRACK_BIG_DUKES_H

/* Off-road circuit "Big Dukes" (owner request 2026-12-22, D-BD-1): an
 * arena dirt track after the owner's screenshot - two loops that cross at
 * the same level in a mud pit, ramps into it, mounds and humps. Generated
 * by tools/gen_track_big_dukes.py; notes in track_big_dukes.c. */

#include "world/vrx_track.h"

#define VRX_TRACK_BIG_DUKES_COUNT ((uint16_t)64)
#define VRX_TRACK_BIG_DUKES_FEATURES ((uint16_t)11)

extern const vrx_track_cp vrx_track_big_dukes[VRX_TRACK_BIG_DUKES_COUNT];
extern const vrx_track_cp_ext
    vrx_track_big_dukes_ext[VRX_TRACK_BIG_DUKES_COUNT];
extern const vrx_track_feature
    vrx_track_big_dukes_features[VRX_TRACK_BIG_DUKES_FEATURES];

#endif /* VRX_WORLD_TRACK_BIG_DUKES_H */
