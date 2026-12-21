#ifndef VRX_GRAPHICS_VRX_CAMERA_TOP_H
#define VRX_GRAPHICS_VRX_CAMERA_TOP_H

/* Close top-down follow camera (PC experiment, D-TOP-1), like Super Woden
 * GP: high above and a little behind the car, looking steeply down, so the
 * car and the road around it fill the picture, not the whole circuit.
 * Two ways to turn:
 *   VRX_TOP_FIXED   - the view never turns (north up, +Z at the top);
 *   VRX_TOP_ROTATE  - the view turns with the car, its nose points up.
 * Caller-owned state, advanced in whole sim ticks like the chase camera
 * (vrx_camera.h): calling it again for the same tick gives the same view.
 * Reads sim state, never writes it. Float; the Saturn uses vrx_camera_top_fx.h
 * (D-CAMSW-2). */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_scene.h"

typedef enum vrx_top_turn {
    VRX_TOP_FIXED = 0,
    VRX_TOP_ROTATE = 1
} vrx_top_turn;

typedef struct vrx_top_camera {
    int valid;          /* 0 = snap onto the car on the next update */
    uint32_t tick;      /* sim tick of the last update */
    fx32 car[3];        /* car position at the last update (jump check) */
    float focus[2];     /* m, smoothed point the view centres on (x, z) */
    float height;       /* m, smoothed car height */
    float heading;      /* rad, smoothed view heading (ROTATE only) */
    float heading_rate; /* rad/s */
} vrx_top_camera;

void vrx_top_camera_reset(vrx_top_camera *cam);

/* Advance to sim->tick and write the camera fields of `scene`
 * (camera_follow = 0, camera_look_at = 0, position, yaw and pitch). */
void vrx_top_camera_update(vrx_top_camera *cam, const vrx_sim_state *sim,
                           vrx_top_turn turn, vrx_render_scene *scene);

#endif /* VRX_GRAPHICS_VRX_CAMERA_TOP_H */
