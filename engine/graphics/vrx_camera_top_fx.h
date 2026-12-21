#ifndef VRX_GRAPHICS_VRX_CAMERA_TOP_FX_H
#define VRX_GRAPHICS_VRX_CAMERA_TOP_FX_H

/* The close top-down follow camera of vrx_camera_top.h in fixed point
 * (D-CAMSW-2), for the Saturn. Same constants and rules; a test keeps the
 * two together. Change the feel in both files. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_camera_top.h" /* vrx_top_turn */
#include "graphics/vrx_scene.h"

typedef struct vrx_top_camera_fx {
    int valid;            /* 0 = snap onto the car on the next update */
    uint32_t tick;        /* sim tick of the last update */
    fx32 car[3];          /* car position at the last update */
    fx32 focus[2];        /* m, smoothed point the view centres on (x, z) */
    fx32 height;          /* m, smoothed car height */
    uint32_t heading;     /* 2^32 = one turn, smoothed view heading */
    int32_t heading_rate; /* 2^24 = one turn per second */
} vrx_top_camera_fx;

void vrx_top_camera_fx_reset(vrx_top_camera_fx *cam);

/* Advance to sim->tick and write the camera fields of `scene`
 * (camera_follow = 0, camera_look_at = 0, position, yaw and pitch). */
void vrx_top_camera_fx_update(vrx_top_camera_fx *cam,
                              const vrx_sim_state *sim, vrx_top_turn turn,
                              vrx_render_scene *scene);

#endif /* VRX_GRAPHICS_VRX_CAMERA_TOP_FX_H */
