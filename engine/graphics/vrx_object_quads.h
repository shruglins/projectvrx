#ifndef VRX_GRAPHICS_VRX_OBJECT_QUADS_H
#define VRX_GRAPHICS_VRX_OBJECT_QUADS_H

/* Everything that stands on the ground, as screen quads (S4-6, D-S4-17):
 * cars, barriers, trees and the start gantry, sorted by depth. Same shapes,
 * sizes and colours as the PC renderer. Add the road first: it is flat and
 * lies under all of this. Ramps and bridge, road included, are drawn here
 * (vrx_raised.h). */

#include "graphics/vrx_quads.h"

/* Wheel rotation of one car, for drawing only. Zero it to start. */
typedef struct vrx_car_spin {
    uint32_t phase[4]; /* 2^32 = one turn */
    uint32_t tick;
} vrx_car_spin;

/* Turn the wheels on to scene->sim_tick. */
void vrx_car_spin_update(vrx_car_spin *spin, const vrx_render_scene *scene);

/* One car alone (no sorting against anything else). */
void vrx_car_quads_add(vrx_quad_list *list, const vrx_view *view,
                       const vrx_render_scene *scene,
                       const vrx_car_spin *spin);

/* One car in the given body colour (S5-1: opponents). */
void vrx_car_quads_add_color(vrx_quad_list *list, const vrx_view *view,
                             const vrx_render_scene *scene,
                             const vrx_car_spin *spin, vrx_color color);

/* Opponent cars drawn by every following vrx_object_quads_add, depth-sorted
 * with the scenery (S5-1): car fields of `count` scenes and their wheel
 * spins, both owned by the caller. NULL or 0 = none (the default). Car k
 * is drawn in VRX_COLOR_OPPONENT + k. */
void vrx_object_quads_set_opponents(const vrx_render_scene *cars,
                                    const vrx_car_spin *spins, int count);

/* The car and the placed scenery (vrx_scenery_get), far to near.
 * near_segment: where the car is (vrx_sim_state track_hint). */
void vrx_object_quads_add(vrx_quad_list *list, const vrx_view *view,
                          const vrx_render_scene *scene,
                          const vrx_car_spin *spin, int near_segment);

#endif /* VRX_GRAPHICS_VRX_OBJECT_QUADS_H */
