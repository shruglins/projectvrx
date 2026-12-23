#ifndef VRX_GRAPHICS_VRX_ROAD_QUADS_H
#define VRX_GRAPHICS_VRX_ROAD_QUADS_H

/* The road as screen quads (S4-5, D-S4-16): the whole circuit, from the
 * segments furthest along the road to the nearest, one quad per segment near
 * the car and one per 2 or 4 segments further away. */

#include "graphics/vrx_quads.h"

/* Segments from the car (either way) drawn one by one, then in pairs; the
 * rest goes in fours. Multiples of 4. A pair bends 8 cm and a group of four
 * 32 cm away from the true edge in the tightest corner of circuit v1, less
 * than a pixel at those distances. */
#define VRX_ROAD_SINGLE 24
#define VRX_ROAD_PAIRS  64

/* Compute the road edges of the current track singleton. Call after every
 * vrx_track_init and vrx_scenery_init. Returns 1 on success, 0 (and no road)
 * without a track. */
int vrx_road_quads_init(void);

/* Append the road. near_segment: where the car is (vrx_sim_state
 * track_hint). */
void vrx_road_quads_add(vrx_quad_list *list, const vrx_view *view,
                        int near_segment);

/* Append segments first .. first + VRX_RAISED_SEGMENTS - 1 as one quad, with
 * grass from each edge out to the barrier: barrier[side][0] is its foot at
 * the first segment, [1] at the other end, side 0 = left. The raised stretch (vrx_raised.h) is left out above: vrx_object_quads_add puts
 * it between the things in front of it and behind it. Call after
 * vrx_scenery_init. */
void vrx_road_quads_block(vrx_quad_list *list, const vrx_view *view,
                          int first,
                          const vrx_view_vertex *const barrier[2][2]);

/* One byte for each VRX_ROAD_CHUNK segments of the circuit, from segment 0:
 * 0 = the road and its barriers there are certainly outside this view. */
#define VRX_ROAD_CHUNK 16
const uint8_t *vrx_road_quads_seen(const vrx_view *view);

#endif /* VRX_GRAPHICS_VRX_ROAD_QUADS_H */
