#include "physics/vrx_physics.h"

/* Advance one Euler angle by omega*dt radians, returning the delta in
 * 16-bit turn units.
 * theta_s = fx32_mul(omega_s, dt_s) is omega*dt in Q16.16 radians. The
 * turn-unit count is theta_rad * 65536/(2pi); fx32_div's internal <<16
 * cancels the <<16 baked into VRX_2PI, so
 *     fx32_div(theta_s, VRX_2PI) = round(theta_rad / 2pi * 65536).
 * In range (|omega| <= ~10 rad/s at dt = 1/60) the delta is <= ~1750 turn
 * units per tick, well inside fx32; see the range table in docs/physics.md.
 * A negative omega gives a negative delta; the caller adds it to the
 * uint16 angle, which wraps mod 65536 as intended for fx_turn. */
static fx32 angle_delta_turns(fx32 omega_s, fx32 dt_s)
{
    fx32 theta_s = fx32_mul(omega_s, dt_s);
    return fx32_div(theta_s, VRX_2PI);
}

fx_vec3 vrx_phys_moment(fx_vec3 F, fx_vec3 r)
{
    fx_vec3 M;
    /* Each term is a Q32.32 product; the difference stays in int64
     * (|a*b| <= (2^31-1)^2, so |mx|,|my|,|mz| < 2^63 - 2^15). */
    int64_t mx = (int64_t)F.y * (int64_t)r.z - (int64_t)F.z * (int64_t)r.y;
    int64_t my = (int64_t)F.x * (int64_t)r.z - (int64_t)F.z * (int64_t)r.x;
    int64_t mz = (int64_t)F.x * (int64_t)r.y - (int64_t)F.y * (int64_t)r.x;
    M.x = fx32_from_q32(mx);
    M.y = fx32_from_q32(my);
    M.z = fx32_from_q32(mz);
    return M;
}

fx_vec3 vrx_phys_body_to_world(fx_turn yaw, fx_turn pitch, fx_turn roll,
                               fx_vec3 v_body)
{
    fx_mat3 R = fx_mat3_from_euler(yaw, pitch, roll);
    return fx_mat3_xform(R, v_body);
}

void vrx_phys_integrate_velocities(vrx_vehicle_state *v,
                                   fx_vec3 force, fx_vec3 moment, fx32 dt)
{
    const fx32 mass = v->mass;

    /* a = F / mass (mass non-zero); v += a * dt. */
    v->velocity[0] = fx32_add(v->velocity[0],
                    fx32_mul(fx32_div(force.x, mass), dt));
    v->velocity[1] = fx32_add(v->velocity[1],
                    fx32_mul(fx32_div(force.y, mass), dt));
    v->velocity[2] = fx32_add(v->velocity[2],
                    fx32_mul(fx32_div(force.z, mass), dt));

    /* alpha = M / I per axis (diagonal inertia, all non-zero); omega += alpha*dt.
     * x -> pitch, y -> yaw, z -> roll. */
    v->angular_velocity[0] = fx32_add(v->angular_velocity[0],
                        fx32_mul(fx32_div(moment.x, v->pitch_inertia), dt));
    v->angular_velocity[1] = fx32_add(v->angular_velocity[1],
                        fx32_mul(fx32_div(moment.y, v->yaw_inertia), dt));
    v->angular_velocity[2] = fx32_add(v->angular_velocity[2],
                        fx32_mul(fx32_div(moment.z, v->roll_inertia), dt));
}

void vrx_phys_integrate_positions(vrx_vehicle_state *v, fx32 dt)
{
    int i;
    for (i = 0; i < 3; i++) {
        v->position[i] = fx32_add(v->position[i],
                        fx32_mul(v->velocity[i], dt));
    }
    /* Euler angles (turn units, 16-bit wrapping): yaw <- omega_y,
     * pitch <- omega_x, roll <- omega_z. */
    v->rotation[0] = (fx_turn)(v->rotation[0]
                    + angle_delta_turns(v->angular_velocity[1], dt));
    v->rotation[1] = (fx_turn)(v->rotation[1]
                    + angle_delta_turns(v->angular_velocity[0], dt));
    v->rotation[2] = (fx_turn)(v->rotation[2]
                    + angle_delta_turns(v->angular_velocity[2], dt));
}
