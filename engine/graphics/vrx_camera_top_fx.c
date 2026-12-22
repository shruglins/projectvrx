/* Fixed-point close top-down follow camera (D-CAMSW-2). See
 * vrx_camera_top_fx.h; the feel constants and their meaning are in
 * vrx_camera_top.c. */

#include "graphics/vrx_camera_top_fx.h"

#include <string.h>

#include "math/fx_trig.h"
#include "math/fx_vec3.h"

#define TOP_BACK      ((fx32)1180779) /* 34 m * cos 58 deg */
#define TOP_UP        ((fx32)1889641) /* 34 m * sin 58 deg */
#define TOP_PITCH     ((fx_turn)10559) /* 58 degrees */
#define TOP_LEAD_TIME ((fx32)29491)   /* 0.45 s */
#define TOP_LEAD_MAX  ((fx32)(14 * 65536))
#define TOP_MAX_TICKS 30u

void vrx_top_camera_fx_reset(vrx_top_camera_fx *cam)
{
    memset(cam, 0, sizeof *cam);
}

/* Moved further than 2 m + 1.5 m per tick: a reset or teleport. */
static int jumped(const vrx_top_camera_fx *cam, const fx32 position[3],
                  uint32_t ticks)
{
    int64_t dx = (int64_t)position[0] - cam->car[0];
    int64_t dz = (int64_t)position[2] - cam->car[2];
    int64_t limit = 2 * VRX_ONE + (int64_t)ticks * (VRX_ONE + VRX_HALF);

    return dx * dx + dz * dz > limit * limit;
}

void vrx_top_camera_fx_update(vrx_top_camera_fx *cam,
                              const vrx_sim_state *sim, vrx_top_turn turn,
                              vrx_render_scene *scene)
{
    const vrx_vehicle_state *v = &sim->vehicle;
    fx_turn yaw = v->rotation[0];
    fx32 lead_x = fx32_mul(v->velocity[0], TOP_LEAD_TIME);
    fx32 lead_z = fx32_mul(v->velocity[2], TOP_LEAD_TIME);
    fx_vec3 lead_v = { lead_x, VRX_ZERO, lead_z };
    fx32 lead = fx_vec3_len(lead_v);
    uint32_t ticks = sim->tick - cam->tick;
    fx_turn view_yaw;
    fx32 want_x, want_z;

    if (lead > TOP_LEAD_MAX) {
        fx32 k = fx32_div(TOP_LEAD_MAX, lead);

        lead_x = fx32_mul(lead_x, k);
        lead_z = fx32_mul(lead_z, k);
    }
    want_x = v->position[0] + lead_x;
    want_z = v->position[2] + lead_z;
    if (!cam->valid || sim->tick < cam->tick || ticks > TOP_MAX_TICKS ||
        jumped(cam, v->position, ticks)) {
        cam->focus[0] = want_x;
        cam->focus[1] = want_z;
        cam->height = v->position[1];
        cam->heading = (uint32_t)yaw << 16;
        cam->heading_rate = 0;
        cam->valid = 1;
    } else {
        for (; ticks > 0; ticks--) {
            /* Heading error, 2^24 = one turn, the short way round. */
            int32_t err =
                (int32_t)(((uint32_t)yaw << 16) - cam->heading) / 256;

            cam->focus[0] += (want_x - cam->focus[0]) / 15; /* 4 / 60 */
            cam->focus[1] += (want_z - cam->focus[1]) / 15;
            cam->height += (v->position[1] - cam->height) / 20; /* 3 / 60 */
            /* rate += (3^2 err - 2 * 3 rate) / 60; heading += rate / 60 */
            cam->heading_rate += (3 * err - 2 * cam->heading_rate) / 20;
            cam->heading += (uint32_t)(cam->heading_rate * 32 / 15) * 2u;
        }
    }
    cam->tick = sim->tick;
    memcpy(cam->car, v->position, sizeof cam->car);

    view_yaw = turn == VRX_TOP_ROTATE
                   ? (fx_turn)((cam->heading + 0x8000u) >> 16)
                   : (fx_turn)0;
    scene->camera_follow = 0;
    scene->camera_zoom = 0;
    scene->camera_look_at = 0;
    scene->camera_yaw = view_yaw;
    scene->camera_pitch = (fx_turn)-TOP_PITCH;
    scene->camera_position[0] =
        cam->focus[0] - fx32_mul(fx_sin(view_yaw), TOP_BACK);
    scene->camera_position[1] = cam->height + TOP_UP;
    scene->camera_position[2] =
        cam->focus[1] - fx32_mul(fx_cos(view_yaw), TOP_BACK);
    scene->camera_target[0] = cam->focus[0];
    scene->camera_target[1] = cam->height;
    scene->camera_target[2] = cam->focus[1];
}
