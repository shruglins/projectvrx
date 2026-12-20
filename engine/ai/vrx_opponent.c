/* Opponent car (S5-1, D-S5-14). See vrx_opponent.h. */

#include "ai/vrx_opponent.h"

#include <string.h>

#include "world/vrx_track.h"

void vrx_opponent_reset(vrx_opponent *o)
{
    vrx_sim_state s;

    memset(o, 0, sizeof *o);
    vrx_sim_reset(&s); /* static attitude and suspension of the frozen car */
    o->body = s.vehicle;
    o->held = 1;
}

void vrx_opponent_place(vrx_opponent *o, fx32 x, fx32 z, fx_turn yaw)
{
    vrx_vehicle_state *v = &o->body;
    vrx_track_hit hit;
    int i;

    v->position[0] = x;
    v->position[2] = z;
    v->rotation[0] = yaw;
    for (i = 0; i < 3; i++) {
        v->velocity[i] = VRX_ZERO;
        v->angular_velocity[i] = VRX_ZERO;
    }
    for (i = 0; i < 4; i++) {
        v->wheel_speed[i] = VRX_ZERO;
    }
    v->steering_angle = VRX_ZERO;
    o->track_hint = 0;
    o->surface = VRX_SURFACE_DRY_ASPHALT;
    if (vrx_track_detect(v->position, -1, &hit)) {
        o->track_hint = (int16_t)hit.segment;
        o->surface = hit.surface_type;
    }
}

void vrx_opponent_step(vrx_opponent *o)
{
    if (o->held) {
        return;
    }
}
