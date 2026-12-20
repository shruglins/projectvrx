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
 * vrx_track_init. Returns 1 on success, 0 (and no road) without a track. */
int vrx_road_quads_init(void);

/* Append the road. near_segment: where the car is (vrx_sim_state
 * track_hint). */
void vrx_road_quads_add(vrx_quad_list *list, const vrx_view *view,
                        int near_segment);

#endif /* VRX_GRAPHICS_VRX_ROAD_QUADS_H */
