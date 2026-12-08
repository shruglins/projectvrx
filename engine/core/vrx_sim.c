#include "core/vrx_sim.h"

#include <stdio.h>
#include <string.h>

#include "math/fx_vec3.h"
#include "physics/vrx_physics.h"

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
    /* Diagonal placeholder inertias, guaranteed non-zero (docs/physics.md);
     * also clears any external test force stored in the state. */
    s->vehicle.yaw_inertia = VRX_PHYS_YAW_INERTIA_DEFAULT;
    s->vehicle.pitch_inertia = VRX_PHYS_PITCH_INERTIA_DEFAULT;
    s->vehicle.roll_inertia = VRX_PHYS_ROLL_INERTIA_DEFAULT;
}

void vrx_sim_set_external_force(vrx_sim_state *s, fx_vec3 force_world,
                                fx_vec3 offset_body)
{
    s->ext_force_world = force_world;
    s->ext_offset_body = offset_body;
}

void vrx_sim_step(vrx_sim_state *s, const vrx_sim_input *input)
{
    vrx_vehicle_state *v = &s->vehicle;
    fx32 throttle = clamp01(input->throttle);
    fx32 brake = clamp01(input->brake);
    fx32 vz = v->velocity[2];
    fx32 force_z;
    fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };

    /* Record the applied inputs. Straight-line placeholder: steering is
     * passed through to the state but applies no force until S2. */
    v->throttle = throttle;
    v->brake = brake;
    v->steering_angle = input->steering;

    /* Longitudinal force along world +Z (forward) at the CoM, spec S1c task
     * B; S2d replaces it with the drivetrain. Zero offset -> no moment in
     * S2a. All products stay in Q16.16 range by construction (see header). */
    force_z = fx32_mul(throttle, VRX_SIM_MAX_THRUST);
    if (vz > VRX_ZERO) {
        /* Brake opposes motion; the vz >= 0 clamp below prevents reverse. */
        force_z = fx32_sub(force_z, fx32_mul(brake, VRX_SIM_MAX_BRAKE));
        /* Quadratic drag: -c * v * |v| (v >= 0 in this branch). */
        force_z = fx32_sub(force_z, fx32_mul(VRX_SIM_DRAG_C, fx32_mul(vz, vz)));
    }
    force.z = force_z;

    /* S2a external test force: a world-space force applied at a body-space
     * offset. The offset is transformed to world on demand (fx_mat3/fx_trig)
     * and the offset moment is folded in via the power-consistent generators
     * (docs/physics.md). Zero unless a test set it, so the straight-line
     * placeholder path is untouched when no external force is applied. */
    if (s->ext_force_world.x != VRX_ZERO ||
        s->ext_force_world.y != VRX_ZERO ||
        s->ext_force_world.z != VRX_ZERO) {
        fx_vec3 r_world = vrx_phys_body_to_world(v->rotation[0],
                        v->rotation[1], v->rotation[2], s->ext_offset_body);
        force = fx_vec3_add(force, s->ext_force_world);
        moment = fx_vec3_add(moment,
                   vrx_phys_moment(s->ext_force_world, r_world));
    }

    /* Rigid-body integration (S2a): velocities first, then positions and
     * rotations. Semi-implicit Euler; see docs/physics.md for the order. */
    vrx_phys_integrate_velocities(v, force, moment, VRX_SIM_DT);

    /* Placeholder no-reverse clamp, retained from S1c until S2d replaces the
     * brake with a tyre-based model (ROADMAP decision log). Applied between
     * the two integration phases so position uses the clamped velocity,
     * exactly as the S1c integrator did. */
    if (v->velocity[2] < VRX_ZERO) {
        v->velocity[2] = VRX_ZERO;
    }

    vrx_phys_integrate_positions(v, VRX_SIM_DT);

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
