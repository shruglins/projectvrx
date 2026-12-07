#include "core/vrx_sim.h"

#include <stdio.h>
#include <string.h>

#include "math/fx_vec3.h"

static fx32 clamp01(fx32 x)
{
    if (x < VRX_ZERO) return VRX_ZERO;
    if (x > VRX_ONE)  return VRX_ONE;
    return x;
}

void vrx_sim_reset(vrx_sim_state *s)
{
    memset(s, 0, sizeof *s);
    s->vehicle.mass = VRX_SIM_MASS;
}

void vrx_sim_step(vrx_sim_state *s, const vrx_sim_input *input)
{
    vrx_vehicle_state *v = &s->vehicle;
    fx32 throttle = clamp01(input->throttle);
    fx32 brake = clamp01(input->brake);
    fx32 vz = v->velocity[2];
    fx32 force;
    fx32 acc;
    fx32 dv;
    fx32 vz_new;

    /* Record the applied inputs. Straight-line placeholder: steering is
     * passed through to the state but applies no force until S2. */
    v->throttle = throttle;
    v->brake = brake;
    v->steering_angle = input->steering;

    /* Longitudinal force along +Z (forward), spec S1c task B. All
     * products stay in Q16.16 range by construction (see header). */
    force = fx32_mul(throttle, VRX_SIM_MAX_THRUST);
    if (vz > VRX_ZERO) {
        /* Brake opposes motion; the vz >= 0 clamp below prevents reverse. */
        force = fx32_sub(force, fx32_mul(brake, VRX_SIM_MAX_BRAKE));
        /* Quadratic drag: -c * v * |v| (v >= 0 in this branch). */
        force = fx32_sub(force, fx32_mul(VRX_SIM_DRAG_C, fx32_mul(vz, vz)));
    }

    /* a = F / m (mass is a fixed non-zero constant), v += a * dt. */
    acc = fx32_div(force, v->mass);
    dv = fx32_mul(acc, VRX_SIM_DT);
    vz_new = fx32_add(vz, dv);
    if (vz_new < VRX_ZERO) {
        vz_new = VRX_ZERO; /* no reverse until S2 */
    }
    v->velocity[2] = vz_new;

    /* p += v * dt (straight line along +Z; x/y untouched). */
    v->position[2] = fx32_add(v->position[2],
                              fx32_mul(v->velocity[2], VRX_SIM_DT));

    s->tick++;
}

int vrx_sim_telemetry_format(const vrx_sim_state *s, char *buf, int cap)
{
    const vrx_vehicle_state *v = &s->vehicle;
    fx_vec3 vel = { v->velocity[0], v->velocity[1], v->velocity[2] };
    float speed = fx32_to_float(fx_vec3_len(vel));
    int64_t time_ms = (int64_t)s->tick * 1000 / VRX_SIM_HZ;

    return snprintf(buf, (size_t)cap,
                    "tick=%u time_ms=%lld "
                    "pos_x=%.3f pos_y=%.3f pos_z=%.3f "
                    "speed=%.3f",
                    s->tick, (long long)time_ms,
                    fx32_to_float(v->position[0]),
                    fx32_to_float(v->position[1]),
                    fx32_to_float(v->position[2]),
                    speed);
}
