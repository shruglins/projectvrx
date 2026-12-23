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

/* How the cars of every following picture look (D-SFT-2, D-SFT-4); car 0 is
 * the scene's, car k opponent k - 1. The caller's; NULL = as said above. */
#define VRX_CAR_NO_SHADOW (-1)
typedef struct vrx_car_looks {
    uint16_t color[VRX_SCENE_MAX_OPPONENTS + 1];  /* vrx_color; and
                                                   * VRX_COLOR_MESH */
    int16_t segment[VRX_SCENE_MAX_OPPONENTS + 1]; /* of the road its shadow
                                                   * is on; VRX_CAR_NO_SHADOW */
} vrx_car_looks;
void vrx_object_quads_set_looks(const vrx_car_looks *looks);

/* The cars of one picture drawn on their own, so that another CPU can do it
 * while this one draws the rest (D-SFD-2). In this order:
 *   vrx_cars_apart_begin  which cars show; after set_opponents
 *   vrx_cars_apart_draw   their quads, into `list`. May run beside the next
 *                         call: it only reads the cars, the view and what
 *                         begin has worked out
 *   vrx_object_quads_add  without the cars, noting in `gap` where each one
 *                         belongs
 * The whole picture is then the quads of vrx_object_quads_add with, before
 * number gap[i].at, those of car gap[i].car: first[car] .. first[car + 1] - 1
 * of `list`. Car 0 is the player's, car k opponent k - 1. A car without a gap
 * does not show. */
#define VRX_CARS_APART_MAX (VRX_SCENE_MAX_OPPONENTS + 1)

typedef struct vrx_cars_apart {
    vrx_quad_list list; /* set up by the caller, empty */
    uint16_t first[VRX_CARS_APART_MAX + 1];
    int gaps;
    struct {
        uint16_t at, car;
    } gap[VRX_CARS_APART_MAX];
} vrx_cars_apart;

/* Until the end of the next vrx_object_quads_add. */
void vrx_cars_apart_begin(vrx_cars_apart *apart, const vrx_view *view,
                          int near_segment);
void vrx_cars_apart_draw(vrx_cars_apart *apart, const vrx_view *view,
                         const vrx_render_scene *scene,
                         const vrx_car_spin *spin);

/* The car and the placed scenery (vrx_scenery_get), far to near.
 * near_segment: where the car is (vrx_sim_state track_hint). */
void vrx_object_quads_add(vrx_quad_list *list, const vrx_view *view,
                          const vrx_render_scene *scene,
                          const vrx_car_spin *spin, int near_segment);

#endif /* VRX_GRAPHICS_VRX_OBJECT_QUADS_H */
