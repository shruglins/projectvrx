/* Fixed-point chase camera (S4-4). See vrx_camera_fx.h; the feel constants
 * and their meaning are in vrx_camera.c. */

#include "graphics/vrx_camera_fx.h"

#include <string.h>

#include "math/fx_trig.h"
#include "math/fx_vec3.h"

#define CAM_DIST          ((fx32)288358)  /* 4.4 m, + 0.02 m per m/s */
#define CAM_HEIGHT        ((fx32)95027)   /* 1.45 m */
#define CAM_AHEAD         ((fx32)393216)  /* 6.0 m, + 0.1 m per m/s */
#define CAM_TARGET_HEIGHT ((fx32)58982)   /* 0.9 m */
#define CAM_MAX_TICKS     30u
/* Jumps (buggy-7, D-BUG-7), as vrx_camera.c: height follow 2/s in the air
 * (per tick, Q16: 2/60), back to 5/s (the /12 below) over CAM_CALM_TICKS,
 * never more than 1 m below the car meanwhile. */
#define CAM_AIR_RATE      ((fx32)2185)    /* 2 / 60 */
#define CAM_GROUND_RATE   ((fx32)5461)    /* 5 / 60 */
#define CAM_CALM_TICKS    30
#define CAM_AIR_LAG       VRX_ONE         /* 1 m */

void vrx_chase_camera_fx_reset(vrx_chase_camera_fx *cam)
{
    memset(cam, 0, sizeof *cam);
}

/* Moved further than 2 m + 1.5 m per tick: a reset or teleport. */
static int jumped(const vrx_chase_camera_fx *cam, const fx32 position[3],
                  uint32_t ticks)
{
    int64_t dx = (int64_t)position[0] - cam->car[0];
    int64_t dz = (int64_t)position[2] - cam->car[2];
    int64_t limit = 2 * VRX_ONE + (int64_t)ticks * (VRX_ONE + VRX_HALF);

    return dx * dx + dz * dz > limit * limit;
}

void vrx_chase_camera_fx_update(vrx_chase_camera_fx *cam,
                                const vrx_sim_state *sim,
                                vrx_render_scene *scene)
{
    const vrx_vehicle_state *v = &sim->vehicle;
    fx_turn yaw = v->rotation[0];
    fx_turn heading;
    fx_vec3 ground = { v->velocity[0], VRX_ZERO, v->velocity[2] };
    fx32 speed = fx_vec3_len(ground);
    uint32_t ticks = sim->tick - cam->tick;
    fx32 dist, ahead;

    if (!cam->valid || sim->tick < cam->tick || ticks > CAM_MAX_TICKS ||
        jumped(cam, v->position, ticks)) {
        cam->heading = (uint32_t)yaw << 16;
        cam->heading_rate = 0;
        cam->height = v->position[1];
        cam->speed = speed;
        cam->calm = CAM_CALM_TICKS;
        cam->valid = 1;
    } else {
        int air = vrx_sim_airborne(v);

        for (; ticks > 0; ticks--) {
            /* Heading error, 2^24 = one turn, the short way round. */
            int32_t err =
                (int32_t)(((uint32_t)yaw << 16) - cam->heading) / 256;
            /* rate += (6^2 err - 2 * 6 rate) / 60; heading += rate / 60 */
            cam->heading_rate += (3 * err - cam->heading_rate) / 5;
            cam->heading += (uint32_t)(cam->heading_rate * 32 / 15) * 2u;
            if (air) {
                cam->calm = 0;
            } else if (cam->calm < CAM_CALM_TICKS) {
                cam->calm++;
            }
            if (cam->calm >= CAM_CALM_TICKS) {
                cam->height += (v->position[1] - cam->height) / 12; /* 5/60 */
            } else {
                fx32 rate = CAM_AIR_RATE + (CAM_GROUND_RATE - CAM_AIR_RATE) *
                                               cam->calm / CAM_CALM_TICKS;
                fx32 low = v->position[1] - CAM_AIR_LAG;

                cam->height += fx32_mul(v->position[1] - cam->height, rate);
                if (cam->height < low) {
                    cam->height = low;
                }
            }
            cam->speed += (speed - cam->speed) / 30;            /* 2 / 60 */
        }
    }
    cam->tick = sim->tick;
    memcpy(cam->car, v->position, sizeof cam->car);

    heading = (fx_turn)((cam->heading + 0x8000u) >> 16);
    dist = CAM_DIST + cam->speed / 50;
    ahead = CAM_AHEAD + cam->speed / 10;

    scene->camera_follow = 0;
    scene->camera_zoom = 0;
    scene->camera_look_at = 1;
    scene->camera_position[0] =
        v->position[0] - fx32_mul(fx_sin(heading), dist);
    scene->camera_position[1] = cam->height + CAM_HEIGHT;
    scene->camera_position[2] =
        v->position[2] - fx32_mul(fx_cos(heading), dist);
    scene->camera_target[0] = v->position[0] + fx32_mul(fx_sin(yaw), ahead);
    scene->camera_target[1] = cam->height + CAM_TARGET_HEIGHT;
    scene->camera_target[2] = v->position[2] + fx32_mul(fx_cos(yaw), ahead);
}

void vrx_camera_look_back(vrx_render_scene *scene)
{
    const fx32 *car = scene->car_position;
    fx_vec3 d = { car[0] - scene->camera_position[0], VRX_ZERO,
                  car[2] - scene->camera_position[2] };
    fx32 dist = fx_vec3_len(d);
    fx32 sn = fx_sin(scene->car_yaw), cs = fx_cos(scene->car_yaw);

    scene->camera_position[0] = car[0] + fx32_mul(sn, dist);
    scene->camera_position[2] = car[2] + fx32_mul(cs, dist);
    scene->camera_target[0] = car[0] - fx32_mul(sn, CAM_AHEAD);
    scene->camera_target[2] = car[2] - fx32_mul(cs, CAM_AHEAD);
}
