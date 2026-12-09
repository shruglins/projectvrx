#include "core/vrx_sim.h"

#include <stdio.h>
#include <string.h>

#include "math/fx_trig.h"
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
    fx32 lengths[VRX_PHYS_WHEEL_COUNT];
    fx32 loads[VRX_PHYS_WHEEL_COUNT];
    fx32 dlen, tan_p, pitch_f, c, sn, h;
    int i;

    memset(s, 0, sizeof *s);
    s->vehicle.mass = VRX_SIM_MASS;
    /* Diagonal placeholder inertias, guaranteed non-zero (docs/physics.md);
     * also clears any external test force stored in the state. */
    s->vehicle.yaw_inertia = VRX_PHYS_YAW_INERTIA_DEFAULT;
    s->vehicle.pitch_inertia = VRX_PHYS_PITCH_INERTIA_DEFAULT;
    s->vehicle.roll_inertia = VRX_PHYS_ROLL_INERTIA_DEFAULT;

    /* Static lever-rule equilibrium (D-S2b-4/D-S2b-6): place the car at the
     * attitude where the suspension loads balance gravity and the pitch
     * moment, so a fresh run starts with (near-)zero transient. The front
     * and rear static lengths differ because the front axle carries more
     * load; with the mount at -MOUNT_DROP on both axles the length
     * difference fixes the equilibrium pitch (wheel length = mount world y
     * / cos(pitch)):
     *     L_f - L_r = (WB_FRONT + WB_REAR) * tan(pitch)
     * and the CoM height follows from the front relation
     *     h = cos(pitch) * (L_f + MOUNT_DROP) - WB_FRONT * sin(pitch).
     * The angle uses tan(p) in place of p (|p| ~ 0.005 rad for this car,
     * cubic error ~3e-8 rad - far below turn quantisation). The static
     * lengths go into the spec 8.1 wheel state; the first step's solve
     * reproduces them to within rounding. Residual: the suspension axis is
     * not vertical at equilibrium (~53 N rearward force, ~11 N*m moment),
     * both absorbed by the placeholder clamp / first steps (docs/physics.md
     * known simplifications). */
    vrx_phys_suspension_static(&s->vehicle, lengths, loads);
    dlen = fx32_sub(lengths[0], lengths[2]);          /* L_f - L_r */
    tan_p = fx32_div(dlen, fx32_add(VRX_PHYS_WB_FRONT, VRX_PHYS_WB_REAR));
    pitch_f = fx32_div(tan_p, VRX_2PI);               /* rad -> turn units */
    c = fx_cos((fx_turn)pitch_f);
    sn = fx_sin((fx_turn)pitch_f);
    h = fx32_sub(fx32_mul(c, fx32_add(lengths[0], VRX_PHYS_MOUNT_DROP)),
                 fx32_mul(VRX_PHYS_WB_FRONT, sn));
    s->vehicle.position[1] = h;
    s->vehicle.rotation[1] = (fx_turn)(int)pitch_f;
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        s->vehicle.suspension_length[i] = lengths[i];
    }
    (void)loads; /* equilibrium loads are recomputed by the step solve */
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
    vrx_wheel_contact contacts[VRX_PHYS_WHEEL_COUNT];
    fx_mat3 R;
    fx_vec3 r_ground;
    fx_vec3 f_drive;
    fx32 throttle = clamp01(input->throttle);
    fx32 brake = clamp01(input->brake);
    fx32 vz = v->velocity[2];
    fx32 force_z;
    fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    int i;

    /* Record the applied inputs. Straight-line placeholder: steering is
     * passed through to the state but applies no force until S2. */
    v->throttle = throttle;
    v->brake = brake;
    v->steering_angle = input->steering;

    /* Gravity (S2b): pure world -Y force at the CoM, the reaction against
     * which the suspension loads push the chassis. */
    force.y = fx32_sub(VRX_ZERO, fx32_mul(v->mass, VRX_PHYS_GRAVITY));

    /* Suspension (S2b, spec 8.3): solve all four wheels against the ground
     * plane on the PRE-UPDATE state and sum the contact loads - each along
     * the body up axis at its contact offset (S2a generator moment form) -
     * into force + moment. The solved lengths land in the spec 8.1 wheel
     * state (D-S2b-7a); per-wheel loads stay local (S2c consumes the same
     * solve for tyre forces). */
    vrx_phys_suspension_solve(v, VRX_PHYS_GROUND_Y, contacts);
    R = fx_mat3_from_euler(v->rotation[0], v->rotation[1], v->rotation[2]);
    vrx_phys_suspension_forces(R, contacts, &force, &moment);
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        v->suspension_length[i] = contacts[i].length;
    }

    /* Longitudinal placeholder force along world +Z (forward), spec S1c
     * task B; S2d replaces it with the drivetrain. Applied at GROUND LEVEL
     * directly below the CoM (D-S2b-7c): the CG_HEIGHT lever arm pitches
     * the car (thrust -> nose-up, brake -> nose-down) so the suspension
     * sees weight transfer - the S2b exit demo. All products stay in
     * Q16.16 range by construction (see header + docs/physics.md range
     * table). */
    force_z = fx32_mul(throttle, VRX_SIM_MAX_THRUST);
    if (vz > VRX_ZERO) {
        /* Brake opposes motion; the vz >= 0 clamp below prevents reverse. */
        force_z = fx32_sub(force_z, fx32_mul(brake, VRX_SIM_MAX_BRAKE));
        /* Quadratic drag: -c * v * |v| (v >= 0 in this branch). */
        force_z = fx32_sub(force_z, fx32_mul(VRX_SIM_DRAG_C, fx32_mul(vz, vz)));
    }
    force.z = fx32_add(force.z, force_z);
    r_ground.x = VRX_ZERO;
    r_ground.y = fx32_sub(VRX_ZERO, VRX_PHYS_CG_HEIGHT);
    r_ground.z = VRX_ZERO;
    f_drive.x = VRX_ZERO;
    f_drive.y = VRX_ZERO;
    f_drive.z = force_z;
    moment = fx_vec3_add(moment, vrx_phys_moment(f_drive, r_ground));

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
