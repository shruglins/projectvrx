#ifndef VRX_GRAPHICS_VRX_SCENE_H
#define VRX_GRAPHICS_VRX_SCENE_H

/* What to draw, the same for every backend (spec principle 2, D-S4-5). How it
 * reaches the screen is the backend's business: vrx_render.h on the PC,
 * vrx_quads.h and platforms/saturn on the Saturn. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "math/fx32.h"

/* Opponent cars a backend can draw beside the player's (S5-1). */
#define VRX_SCENE_MAX_OPPONENTS 5

/* Scene input for one frame: everything the renderer needs. S3a scope
 * is car + ground; S3b-3 adds the track road mesh (D-S3-18): the render
 * core reads the v1 track singleton (read-only) when draw_track is set. */
typedef struct vrx_render_scene {
    fx32 car_position[3]; /* m, world frame: +X right, +Y up, +Z fwd.
                           * The CoM: the car mesh is built in body space
                           * around it (D-S3-26). */
    fx_turn car_yaw;      /* turn units; + = right (nose toward +X) */
    fx_turn car_pitch;    /* turn units; + = nose up */
    fx_turn car_roll;     /* turn units; + = right side down */

    /* Car physical elements (D-S3-28, owner task 2026-12-19): read-only
     * sim-state snapshot the wheel/strut mesh is built from. Wheel order
     * 0=FL, 1=FR, 2=RL, 3=RR (vrx_physics.h). Zero-filled scenes render
     * the wheels clamped to full bump (defensive, never crash). */
    fx32 car_steer;           /* turn units, + = right (front wheels);
                               * same type/units as the sim's steering */
    fx32 wheel_suspension[4]; /* m per wheel (suspension length) */
    fx32 wheel_speed[4];      /* m/s per wheel: drives the visual spin
                               * phase (render-core float accumulator) */
    uint32_t sim_tick;        /* sim tick of this snapshot (spin dt) */
    int car_braking;          /* 1 = brake lights on (D-BRK-1) */

    /* Looks only, never physics (owner task 2026-12-20). Not touched by
     * vrx_scene_set_car / set_body: the platform picks them. */
    int car_model;    /* vrx_car_model_id; 0 (BMW 323Ci) by default */
    int flat_shading; /* 1 = car faces lit by vrx_light_dir, one shade per
                       * polygon; 0 = plain palette colours */

    int draw_ground; /* 1 = draw the ground plane (tests may disable) */
    int draw_track;  /* 1 = draw the road mesh from the initialized v1
                      * track singleton (S3b-3, D-S3-18); 0 keeps S3a
                      * behaviour. No-op when no track is initialized. */

    int draw_scenery; /* 1 = draw the vrx_scenery singleton over a sky
                       * background (S3d, D-S3-47); 0 = neither. Without
                       * placed scenery only the sky is drawn. */

    int camera_follow; /* 1 = follow camera behind the car (S3a default) */
    fx32 camera_position[3]; /* m; used when camera_follow == 0 */
    fx_turn camera_yaw;      /* turn units; used when camera_follow == 0 */
    fx_turn camera_pitch;    /* turn units; used when camera_follow == 0 */
    int camera_look_at;      /* 1 = aim at camera_target instead of using
                              * yaw/pitch; camera_follow == 0 only (D-S3-38) */
    fx32 camera_target[3];   /* m; used when camera_look_at == 1 */
    fx32 camera_zoom;        /* 0 = none: 90 degrees across; 2 = twice as
                              * large, and so on (D-CRR-13) */
} vrx_render_scene;

/* Copy the car fields and the tick from the simulation (D-S3-28: its state is
 * the single source). The camera fields and switches are left alone. */
void vrx_scene_set_car(vrx_render_scene *scene, const vrx_sim_state *sim);

/* The same from any car body (S5-1: opponents), with the tick given.
 * car_braking comes from the body's brake; for a race car set it from
 * vrx_race_braking afterwards (an opponent's brake flickers). */
void vrx_scene_set_body(vrx_render_scene *scene, const vrx_vehicle_state *v,
                        uint32_t tick);

#endif /* VRX_GRAPHICS_VRX_SCENE_H */
