/* Determinism check (S4-1). See vrx_determinism.h. */

#include "core/vrx_determinism.h"

/* Measured 2026-12-20 on the PC (zig cc) and the Saturn (GCC 14.2, Ymir),
 * D-S4-2. */
const uint32_t vrx_determinism_expected[VRX_DETERMINISM_HASHES] = {
    0x7a020679u, 0x69da0e14u, 0x18309a5au
};

void vrx_determinism_input(uint32_t tick, vrx_sim_input *out)
{
    uint32_t t = tick % 600u;

    out->throttle = t < 420u ? VRX_ONE : VRX_HALF;
    out->brake = (t >= 420u && t < 470u) ? VRX_ONE : VRX_ZERO;
    if (tick % 300u < 180u) {
        out->steering = VRX_ZERO;
    } else {
        out->steering = t < 300u ? (fx32)-900 : (fx32)1200; /* turn units */
    }
}

static uint32_t mix(uint32_t h, uint32_t v)
{
    return (h ^ v) * 16777619u;
}

uint32_t vrx_state_hash(const vrx_sim_state *s)
{
    const vrx_vehicle_state *v = &s->vehicle;
    uint32_t h = 2166136261u;
    int i;

    h = mix(h, s->tick);
    for (i = 0; i < 3; i++) {
        h = mix(h, (uint32_t)v->position[i]);
        h = mix(h, (uint32_t)v->velocity[i]);
        h = mix(h, v->rotation[i]);
        h = mix(h, (uint32_t)v->angular_velocity[i]);
    }
    for (i = 0; i < 4; i++) {
        h = mix(h, (uint32_t)v->wheel_speed[i]);
        h = mix(h, (uint32_t)v->suspension_length[i]);
    }
    h = mix(h, (uint32_t)v->engine_rpm);
    h = mix(h, (uint32_t)v->gear);
    h = mix(h, s->surface);
    h = mix(h, s->barrier_contact);
    return h;
}
