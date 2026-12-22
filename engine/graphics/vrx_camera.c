/* Chase camera (S3c, D-S3-37). See vrx_camera.h. */

#include "graphics/vrx_camera.h"

#include <math.h>
#include <string.h>

#define CAM_PI 3.14159265f
#define CAM_DT (1.0f / (float)VRX_SIM_HZ)

/* Feel constants. Close, low chase view (D-CAM-1): the car fills the
 * lower middle of the picture, the horizon sits a little above the middle.
 * Was 7.5 m back, 2.8 m up, looking 2 m ahead at 0.6 m (D-S3-37). */
#define CAM_DIST            4.4f  /* m behind the car at rest */
#define CAM_DIST_PER_SPEED  0.02f /* m per m/s */
#define CAM_HEIGHT          1.45f /* m above the car's CoM */
#define CAM_AHEAD           6.0f  /* m, look-at point ahead of the car */
#define CAM_AHEAD_PER_SPEED 0.1f  /* m per m/s */
#define CAM_TARGET_HEIGHT   0.9f  /* m above the car's CoM */
#define CAM_HEADING_OMEGA   6.0f  /* rad/s, critically damped */
#define CAM_HEIGHT_RATE     5.0f  /* 1/s */
#define CAM_SPEED_RATE      2.0f  /* 1/s */
/* On jumps (buggy-7, D-BUG-7): while all four wheels are off the ground the
 * height follows at 2/s, back to 5/s over CAM_CALM_TICKS after landing,
 * and never more than CAM_AIR_LAG below the car. */
#define CAM_HEIGHT_AIR_RATE 2.0f  /* 1/s */
#define CAM_CALM_TICKS      30
#define CAM_AIR_LAG         1.0f  /* m */

/* Snap instead of smoothing across a reset or teleport. */
#define CAM_MAX_TICKS       30u
#define CAM_JUMP_BASE       2.0f  /* m */
#define CAM_JUMP_PER_TICK   1.5f  /* m (90 m/s, above any reachable speed) */

static float wrap_pi(float a)
{
    while (a > CAM_PI) {
        a -= 2.0f * CAM_PI;
    }
    while (a < -CAM_PI) {
        a += 2.0f * CAM_PI;
    }
    return a;
}

static fx32 to_fx(float meters)
{
    return (fx32)(meters * 65536.0f);
}

void vrx_chase_camera_reset(vrx_chase_camera *cam)
{
    memset(cam, 0, sizeof *cam);
}

void vrx_chase_camera_update(vrx_chase_camera *cam, const vrx_sim_state *sim,
                             vrx_render_scene *scene)
{
    const vrx_vehicle_state *v = &sim->vehicle;
    float yaw = wrap_pi((float)v->rotation[0] * (2.0f * CAM_PI / 65536.0f));
    float car_y = fx32_to_float(v->position[1]);
    float vx = fx32_to_float(v->velocity[0]);
    float vz = fx32_to_float(v->velocity[2]);
    float speed = sqrtf(vx * vx + vz * vz);
    uint32_t ticks = sim->tick - cam->tick;
    int snap = !cam->valid || sim->tick < cam->tick || ticks > CAM_MAX_TICKS;
    float dist, ahead;

    if (!snap) {
        float dx = fx32_to_float(v->position[0]) - fx32_to_float(cam->car[0]);
        float dz = fx32_to_float(v->position[2]) - fx32_to_float(cam->car[2]);
        float jump = CAM_JUMP_BASE + CAM_JUMP_PER_TICK * (float)ticks;
        snap = dx * dx + dz * dz > jump * jump;
    }

    if (snap) {
        cam->heading = yaw;
        cam->heading_rate = 0.0f;
        cam->height = car_y;
        cam->speed = speed;
        cam->calm = CAM_CALM_TICKS;
        cam->valid = 1;
    } else {
        int air = vrx_sim_airborne(v);

        /* Semi-implicit Euler at the fixed sim step: stable because
         * omega * dt = 0.1. */
        for (; ticks > 0; ticks--) {
            float rate = CAM_HEIGHT_RATE;
            float err = wrap_pi(yaw - cam->heading);

            if (air) {
                cam->calm = 0;
            } else if (cam->calm < CAM_CALM_TICKS) {
                cam->calm++;
            }
            if (cam->calm < CAM_CALM_TICKS) {
                rate = CAM_HEIGHT_AIR_RATE +
                       (CAM_HEIGHT_RATE - CAM_HEIGHT_AIR_RATE) *
                           (float)cam->calm / (float)CAM_CALM_TICKS;
            }
            cam->heading_rate +=
                (CAM_HEADING_OMEGA * CAM_HEADING_OMEGA * err -
                 2.0f * CAM_HEADING_OMEGA * cam->heading_rate) * CAM_DT;
            cam->heading = wrap_pi(cam->heading + cam->heading_rate * CAM_DT);
            cam->height += (car_y - cam->height) * rate * CAM_DT;
            if (cam->calm < CAM_CALM_TICKS &&
                cam->height < car_y - CAM_AIR_LAG) {
                cam->height = car_y - CAM_AIR_LAG;
            }
            cam->speed += (speed - cam->speed) * CAM_SPEED_RATE * CAM_DT;
        }
    }
    cam->tick = sim->tick;
    memcpy(cam->car, v->position, sizeof cam->car);

    dist = CAM_DIST + CAM_DIST_PER_SPEED * cam->speed;
    ahead = CAM_AHEAD + CAM_AHEAD_PER_SPEED * cam->speed;

    scene->camera_follow = 0;
    scene->camera_zoom = 0;
    scene->camera_look_at = 1;
    scene->camera_position[0] =
        v->position[0] - to_fx(sinf(cam->heading) * dist);
    scene->camera_position[1] = to_fx(cam->height + CAM_HEIGHT);
    scene->camera_position[2] =
        v->position[2] - to_fx(cosf(cam->heading) * dist);
    scene->camera_target[0] = v->position[0] + to_fx(sinf(yaw) * ahead);
    scene->camera_target[1] = to_fx(cam->height + CAM_TARGET_HEIGHT);
    scene->camera_target[2] = v->position[2] + to_fx(cosf(yaw) * ahead);
}
