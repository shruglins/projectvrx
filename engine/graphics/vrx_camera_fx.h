#ifndef VRX_GRAPHICS_VRX_CAMERA_FX_H
#define VRX_GRAPHICS_VRX_CAMERA_FX_H

/* The chase camera of vrx_camera.h in fixed point (S4-4, D-S4-5), for
 * platforms without a float unit. Same constants and rules; a test keeps the
 * two together. Change the feel in both files. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_scene.h"

typedef struct vrx_chase_camera_fx {
    int valid;            /* 0 = snap behind the car on the next update */
    uint32_t tick;        /* sim tick of the last update */
    fx32 car[3];          /* car position at the last update */
    uint32_t heading;     /* 2^32 = one turn, + = toward +X */
    int32_t heading_rate; /* 2^24 = one turn per second */
    fx32 height;          /* m, smoothed car height */
    fx32 speed;           /* m/s, smoothed ground speed */
    int calm;             /* ticks on the ground since the last air, 0..30
                           * (buggy-7, D-BUG-7) */
} vrx_chase_camera_fx;

/* Forget the history; the next update snaps. */
void vrx_chase_camera_fx_reset(vrx_chase_camera_fx *cam);

/* Advance to sim->tick and write the camera fields of `scene`. */
void vrx_chase_camera_fx_update(vrx_chase_camera_fx *cam,
                                const vrx_sim_state *sim,
                                vrx_render_scene *scene);

/* Look back (D-CRR-11), both backends: after the chase camera of either kind
 * has filled the scene, put its camera the same distance ahead of the car,
 * looking back past it. The height stays. */
void vrx_camera_look_back(vrx_render_scene *scene);

#endif /* VRX_GRAPHICS_VRX_CAMERA_FX_H */
