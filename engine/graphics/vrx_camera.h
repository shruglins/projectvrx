#ifndef VRX_GRAPHICS_VRX_CAMERA_H
#define VRX_GRAPHICS_VRX_CAMERA_H

/* Third-person chase camera (S3c, D-S3-37). Caller-owned state, advanced
 * in whole sim ticks: calling it again for the same tick returns the same
 * view. Reads sim state, never writes it. No SDL, no I/O.
 *
 * vrx_camera_fx.h is the same camera in fixed point: change both. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_scene.h"

typedef struct vrx_chase_camera {
    int valid;       /* 0 = snap behind the car on the next update */
    uint32_t tick;   /* sim tick of the last update */
    fx32 car[3];     /* car position at the last update (jump detection) */
    float heading;   /* rad, + = toward +X, in [-pi, pi] */
    float heading_rate; /* rad/s */
    float height;    /* m, smoothed car height */
    float speed;     /* m/s, smoothed ground speed */
    int calm;        /* ticks on the ground since the last air, 0..30
                      * (buggy-7, D-BUG-7: slower height follow in the
                      * air, back to normal over 0.5 s after landing) */
} vrx_chase_camera;

/* Forget the history; the next update snaps. */
void vrx_chase_camera_reset(vrx_chase_camera *cam);

/* Advance to sim->tick and write the camera fields of `scene`. */
void vrx_chase_camera_update(vrx_chase_camera *cam, const vrx_sim_state *sim,
                             vrx_render_scene *scene);

#endif /* VRX_GRAPHICS_VRX_CAMERA_H */
