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

static uint32_t math_errors(fx32 a, fx32 b)
{
    return (uint32_t)(fx32_add(a, b) != fx32_add_ref(a, b)) +
           (uint32_t)(fx32_sub(a, b) != fx32_sub_ref(a, b)) +
           (uint32_t)(fx32_mul(a, b) != fx32_mul_ref(a, b)) +
           (uint32_t)(fx32_div(a, b) != fx32_div_ref(a, b));
}

uint32_t vrx_determinism_math_errors(uint32_t pairs)
{
    static const fx32 edge[] = {
        0, 1, 2, 3, 0x7FFF, 0x8000, 0x8001, 0xFFFF, VRX_ONE, 0x10001,
        0x18000, 0x7FFF0000, 0x7FFF8000, 0x7FFFFFFE, VRX_INT32_MAX_FX
    };
    const int n = (int)(sizeof edge / sizeof edge[0]);
    uint32_t errors = 0, r = 2463534242u;
    int i, j;

    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++) {
            /* -x - 1 covers INT32_MIN and the negative side. */
            errors += math_errors(edge[i], edge[j]);
            errors += math_errors(-edge[i], edge[j]);
            errors += math_errors(edge[i], -edge[j] - 1);
            errors += math_errors(-edge[i] - 1, -edge[j]);
        }
    }
    while (pairs-- > 0) {
        fx32 v[2];
        for (i = 0; i < 2; i++) {
            r ^= r << 13; /* xorshift32 */
            r ^= r >> 17;
            r ^= r << 5;
            /* Random size as well as value: small numbers matter most. */
            v[i] = (fx32)r >> (r >> 7 & 31u);
        }
        errors += math_errors(v[0], v[1]);
    }
    vrx_fx32_clear_flag();
    return errors;
}
