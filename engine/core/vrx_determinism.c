/* Determinism check (S4-1). See vrx_determinism.h. */

#include "core/vrx_determinism.h"

#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "world/vrx_track.h"

/* Measured 2026-12-20 on the PC (zig cc) and the Saturn (GCC 14.2, Ymir),
 * D-S4-2. */
const uint32_t vrx_determinism_expected[VRX_DETERMINISM_HASHES] = {
    0x7a020679u, 0x69da0e14u, 0x18309a5au
};

/* Measured 2026-12-20 on the PC (D-S4-14). */
const uint32_t vrx_determinism_lap_ticks[VRX_DETERMINISM_LAPS] = {
    2704u
};
const uint32_t vrx_determinism_laps_hash = 0x3e1a6a03u;
/* VRX_DETERMINISM_RACE_TICKS of the race, every car. */
const uint32_t vrx_determinism_race_hash = 0x873d4c00u;
const uint32_t vrx_determinism_offroad_race_hash = 0x1c42bca2u; /* countersteer room, D-CST-1 */
const uint32_t vrx_determinism_sidewinder_race_hash = 0x5d9597c8u; /* six buggies, buggy-6 (D-BUG-6); flying opponents, buggy-9 (D-BUG-8) */
const uint32_t vrx_determinism_maple_race_hash = 0xfcf9f676u;
const uint32_t vrx_determinism_trial_race_hash = 0xe322a80fu;
const uint32_t vrx_determinism_big_dukes_race_hash = 0xd943dc69u; /* six buggies, D-BD-1; countersteer room, D-CST-1 */
const vrx_determinism_lap_race
    vrx_determinism_offroad_lap[VRX_DETERMINISM_OFFROAD_LAPS] = {
    { 1, 3778u, 0x2f8b7392u },
    { 6, 3921u, 0xebafbf59u },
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

void vrx_determinism_drive(const vrx_sim_state *sim, vrx_sim_input *out)
{
    const vrx_vehicle_state *v = &sim->vehicle;
    const vrx_track_segment *aim =
        &vrx_track_segments()[(sim->track_hint + 5) %
                              vrx_track_get()->header.segment_count];
    fx_vec3 vel = { v->velocity[0], VRX_ZERO, v->velocity[2] };
    fx32 speed = fx_vec3_len(vel);
    fx_turn want = fx_atan2(fx32_sub(aim->center[0], v->position[0]),
                            fx32_sub(aim->center[2], v->position[2]));
    int32_t err = (int16_t)(uint16_t)(want - v->rotation[0]);

    if (err > 2048) {
        err = 2048;
    } else if (err < -2048) {
        err = -2048;
    }
    out->steering = (fx32)err;
    out->throttle = speed < fx32_from_int(11) ? VRX_ONE : VRX_ZERO;
    out->brake = speed > fx32_from_int(13) ? VRX_ONE : VRX_ZERO;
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
