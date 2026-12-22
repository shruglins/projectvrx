/* Close top-down follow camera (D-TOP-1). See vrx_camera_top.h. */

#include "graphics/vrx_camera_top.h"

#include <math.h>
#include <string.h>

#define TOP_PI 3.14159265f
#define TOP_DT (1.0f / (float)VRX_SIM_HZ)

/* Feel constants (picked from PC pictures, D-TOP-1). */
#define TOP_DIST          34.0f /* m from the camera to the focus point */
#define TOP_PITCH_DEG     58.0f /* degrees below the horizon */
#define TOP_LEAD_TIME     0.45f /* s: the view leads the car by its speed */
#define TOP_LEAD_MAX      14.0f /* m, cap of that lead */
#define TOP_FOCUS_RATE    4.0f  /* 1/s, how fast the focus catches up */
#define TOP_HEIGHT_RATE   3.0f  /* 1/s */
#define TOP_HEADING_OMEGA 3.0f  /* rad/s, critically damped (ROTATE) */

/* Snap instead of smoothing across a reset or teleport (as vrx_camera.c). */
#define TOP_MAX_TICKS     30u
#define TOP_JUMP_BASE     2.0f
#define TOP_JUMP_PER_TICK 1.5f

static float wrap_pi(float a)
{
    while (a > TOP_PI) {
        a -= 2.0f * TOP_PI;
    }
    while (a < -TOP_PI) {
        a += 2.0f * TOP_PI;
    }
    return a;
}

static fx32 to_fx(float meters)
{
    return (fx32)(meters * 65536.0f);
}

static fx_turn rad_to_turn(float rad)
{
    return (fx_turn)(int32_t)lroundf(rad * (65536.0f / (2.0f * TOP_PI)));
}

void vrx_top_camera_reset(vrx_top_camera *cam)
{
    memset(cam, 0, sizeof *cam);
}

void vrx_top_camera_update(vrx_top_camera *cam, const vrx_sim_state *sim,
                           vrx_top_turn turn, vrx_render_scene *scene)
{
    const vrx_vehicle_state *v = &sim->vehicle;
    float yaw = wrap_pi((float)v->rotation[0] * (2.0f * TOP_PI / 65536.0f));
    float car_x = fx32_to_float(v->position[0]);
    float car_y = fx32_to_float(v->position[1]);
    float car_z = fx32_to_float(v->position[2]);
    float vx = fx32_to_float(v->velocity[0]);
    float vz = fx32_to_float(v->velocity[2]);
    float lead_x = vx * TOP_LEAD_TIME, lead_z = vz * TOP_LEAD_TIME;
    float lead = sqrtf(lead_x * lead_x + lead_z * lead_z);
    uint32_t ticks = sim->tick - cam->tick;
    int snap = !cam->valid || sim->tick < cam->tick || ticks > TOP_MAX_TICKS;
    float pitch = TOP_PITCH_DEG * (TOP_PI / 180.0f);
    float back, up, view_yaw;

    if (lead > TOP_LEAD_MAX) {
        lead_x *= TOP_LEAD_MAX / lead;
        lead_z *= TOP_LEAD_MAX / lead;
    }
    if (!snap) {
        float dx = car_x - fx32_to_float(cam->car[0]);
        float dz = car_z - fx32_to_float(cam->car[2]);
        float jump = TOP_JUMP_BASE + TOP_JUMP_PER_TICK * (float)ticks;
        snap = dx * dx + dz * dz > jump * jump;
    }
    if (snap) {
        cam->focus[0] = car_x + lead_x;
        cam->focus[1] = car_z + lead_z;
        cam->height = car_y;
        cam->heading = yaw;
        cam->heading_rate = 0.0f;
        cam->valid = 1;
    } else {
        for (; ticks > 0; ticks--) {
            float err = wrap_pi(yaw - cam->heading);
            cam->focus[0] += (car_x + lead_x - cam->focus[0]) *
                             TOP_FOCUS_RATE * TOP_DT;
            cam->focus[1] += (car_z + lead_z - cam->focus[1]) *
                             TOP_FOCUS_RATE * TOP_DT;
            cam->height += (car_y - cam->height) * TOP_HEIGHT_RATE * TOP_DT;
            cam->heading_rate +=
                (TOP_HEADING_OMEGA * TOP_HEADING_OMEGA * err -
                 2.0f * TOP_HEADING_OMEGA * cam->heading_rate) * TOP_DT;
            cam->heading = wrap_pi(cam->heading +
                                   cam->heading_rate * TOP_DT);
        }
    }
    cam->tick = sim->tick;
    memcpy(cam->car, v->position, sizeof cam->car);

    view_yaw = turn == VRX_TOP_ROTATE ? cam->heading : 0.0f;
    back = cosf(pitch) * TOP_DIST;
    up = sinf(pitch) * TOP_DIST;

    scene->camera_follow = 0;
    scene->camera_zoom = 0;
    scene->camera_look_at = 0;
    scene->camera_yaw = rad_to_turn(view_yaw);
    scene->camera_pitch = rad_to_turn(-pitch);
    scene->camera_position[0] = to_fx(cam->focus[0] - sinf(view_yaw) * back);
    scene->camera_position[1] = to_fx(cam->height + up);
    scene->camera_position[2] = to_fx(cam->focus[1] - cosf(view_yaw) * back);
    /* Kept for anyone printing it: the point the view centres on. */
    scene->camera_target[0] = to_fx(cam->focus[0]);
    scene->camera_target[1] = to_fx(cam->height);
    scene->camera_target[2] = to_fx(cam->focus[1]);
}
