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

/* ---- S2b: wheel contact points + simplified suspension (spec 8.3) ----
 *
 * Geometry: each wheel hangs from a body-frame mount point (track_half,
 * -mount_drop, +/-wheelbase) on a suspension axis that points along the
 * body -Y ("down_axis").  The contact point is where that axis meets the
 * ground plane; its distance from the mount is the suspension length.  The
 * spring/damper load is F = k*compression + c*compression_rate along the
 * body up axis, clamped to [0, LOAD_MAX] in int64 before the Q16.16
 * conversion so the path never saturates (task: no fx32 saturation). */

void vrx_phys_wheel_mount_body(int wheel, fx_vec3 *out)
{
    /* wheel 0 = front-left, 1 = front-right, 2 = rear-left, 3 = rear-right. */
    fx32 x = (wheel & 1) ? VRX_PHYS_TRACK_HALF : -VRX_PHYS_TRACK_HALF;
    fx32 z = (wheel < 2) ? VRX_PHYS_WB_FRONT : -VRX_PHYS_WB_REAR;
    out->x = x;
    out->y = -VRX_PHYS_MOUNT_DROP;
    out->z = z;
}

fx_vec3 vrx_phys_point_velocity(fx_vec3 v, fx_vec3 omega, fx_vec3 r)
{
    /* vp = v + omega x r, expanded from the same rotation generators
     * (G_x/G_y/G_z) that drive vrx_phys_integrate_positions, so a body-fixed
     * point's velocity is consistent with the Euler-angle update.  Each
     * omega*r term is a Q32.32 product; the velocity component is lifted to
     * Q32.32 by *65536 (a multiply, not a <<16 shift: a velocity component
     * may be negative, and left-shifting a negative value is UB) so all
     * three terms sum with a single rounding in fx32_from_q64_sum3
     * (docs/physics.md).  |omega*r| <= ~2^37 and the sum stays far inside
     * int64. */
    fx_vec3 vp;
    vp.x = fx32_from_q64_sum3((int64_t)omega.y * (int64_t)r.z,
                              (int64_t)omega.z * (int64_t)r.y,
                              (int64_t)v.x * 65536);
    vp.y = fx32_from_q64_sum3((int64_t)omega.x * (int64_t)r.z,
                             -(int64_t)omega.z * (int64_t)r.x,
                             (int64_t)v.y * 65536);
    vp.z = fx32_from_q64_sum3(-(int64_t)omega.y * (int64_t)r.x,
                             -(int64_t)omega.x * (int64_t)r.y,
                             (int64_t)v.z * 65536);
    return vp;
}

vrx_wheel_contact vrx_phys_wheel_solve(const vrx_vehicle_state *v,
                                       fx_mat3 R, int wheel, fx32 ground_y)
{
    vrx_wheel_contact c;
    fx_vec3 mount_body, mount, down_axis, v_com, omega, v_mount, r_contact;
    fx_vec3 body_down = { VRX_ZERO, -VRX_ONE, VRX_ZERO };
    fx32 dy, L_raw, compression, comp_rate;
    int64_t spring_q, damper_q, load_q, load_max_q;
    fx32 L_i;
    int down_ok;

    vrx_phys_wheel_mount_body(wheel, &mount_body);
    mount = fx_mat3_xform(R, mount_body);
    down_axis = fx_mat3_xform(R, body_down);

    c.r_contact = mount;            /* default; replaced below */
    c.length    = VRX_PHYS_SUS_MAX;
    c.load      = VRX_ZERO;
    c.in_contact = 0;

    /* The axis must point downward (down_axis.y <= -0.1) for the wheel to
     * reach the ground; this also keeps the division away from zero. */
    down_ok = (down_axis.y <= -6554);

    if (down_ok) {
        /* contact.y = mount.y + L*down_axis.y = ground_y  =>  L = dy/down.y */
        dy = fx32_sub(ground_y, fx32_add(v->position[1], mount.y));
        L_raw = fx32_div(dy, down_axis.y);
        L_i = L_raw;
        if (L_i > VRX_PHYS_SUS_MAX) {
            /* ground beyond full droop: airborne, wheel hangs at SUS_MAX */
            c.in_contact = 0;
            c.length = VRX_PHYS_SUS_MAX;
        } else if (L_i < VRX_ZERO) {
            /* mount below the ground plane (degenerate): no contact */
            c.in_contact = 0;
            c.length = VRX_PHYS_SUS_MIN;
        } else {
            c.in_contact = 1;
            c.length = (L_i < VRX_PHYS_SUS_MIN) ? VRX_PHYS_SUS_MIN : L_i;
        }
    } else {
        c.in_contact = 0;
        c.length = VRX_PHYS_SUS_MAX;
    }

    /* Contact point = mount + length * down_axis. */
    r_contact.x = fx32_add(mount.x, fx32_mul(c.length, down_axis.x));
    r_contact.y = fx32_add(mount.y, fx32_mul(c.length, down_axis.y));
    r_contact.z = fx32_add(mount.z, fx32_mul(c.length, down_axis.z));
    c.r_contact = r_contact;

    if (c.in_contact) {
        v_com.x = v->velocity[0]; v_com.y = v->velocity[1]; v_com.z = v->velocity[2];
        omega.x = v->angular_velocity[0];
        omega.y = v->angular_velocity[1];
        omega.z = v->angular_velocity[2];
        v_mount = vrx_phys_point_velocity(v_com, omega, mount);

        compression = fx32_sub(VRX_PHYS_SUS_FREE, c.length);
        /* damper rate = d(compression)/dt. On a static ground plane the
         * length depends only on the mount height (L = -M_y/axis_y), so the
         * rate is the mount velocity along the axis, normalised by axis_y:
         * comp_rate = v_mount.y / down_axis.y. The full dot v_mount .
         * down_axis would add v_z * sin(pitch): the ray contact point slides
         * along the ground as the car moves, and that sliding is not
         * suspension compression (D-S2b-8). The d(axis_y)/dt rotation term
         * is ~0.5 mm/s at S2b pitch rates and is dropped. */
        comp_rate = fx32_div(v_mount.y, down_axis.y);

        /* F = k*compression + c*comp_rate, kept in Q32.32 (int64) and clamped
         * to [0, LOAD_MAX] before the single conversion, so it cannot
         * saturate.  compression may be negative (drooped past free length);
         * the clamp then floors the tyre load at zero. */
        spring_q = (int64_t)VRX_PHYS_SPRING_RATE * (int64_t)compression;
        damper_q = (int64_t)VRX_PHYS_DAMPING    * (int64_t)comp_rate;
        load_q   = spring_q + damper_q;
        load_max_q = (int64_t)VRX_PHYS_LOAD_MAX << 16;
        if (load_q < 0)          load_q = 0;
        else if (load_q > load_max_q) load_q = load_max_q;
        c.load = fx32_from_q32(load_q);
    }
    return c;
}

void vrx_phys_suspension_solve(const vrx_vehicle_state *v, fx32 ground_y,
                               vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT])
{
    fx_mat3 R = fx_mat3_from_euler(v->rotation[0], v->rotation[1],
                                   v->rotation[2]);
    int i;
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        out[i] = vrx_phys_wheel_solve(v, R, i, ground_y);
    }
}

void vrx_phys_suspension_forces(fx_mat3 R,
                                const vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT],
                                fx_vec3 *force, fx_vec3 *moment)
{
    /* Each in-contact wheel pushes the chassis up along the body up axis with
     * magnitude = load, reacted at the contact offset.  Because r_contact -
     * mount is parallel to up_axis, applying the force at the contact gives
     * the same pitch moment as at the mount; the contact point is the standard
     * tyre-force location.  Accumulates into *force / *moment. */
    fx_vec3 body_up = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    fx_vec3 up_axis = fx_mat3_xform(R, body_up);
    int i;
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        fx_vec3 F, M;
        if (!out[i].in_contact || out[i].load == VRX_ZERO) continue;
        F.x = fx32_mul(out[i].load, up_axis.x);
        F.y = fx32_mul(out[i].load, up_axis.y);
        F.z = fx32_mul(out[i].load, up_axis.z);
        force->x = fx32_add(force->x, F.x);
        force->y = fx32_add(force->y, F.y);
        force->z = fx32_add(force->z, F.z);
        M = vrx_phys_moment(F, out[i].r_contact);
        moment->x = fx32_add(moment->x, M.x);
        moment->y = fx32_add(moment->y, M.y);
        moment->z = fx32_add(moment->z, M.z);
    }
}

void vrx_phys_suspension_static(const vrx_vehicle_state *v,
                                fx32 lengths[VRX_PHYS_WHEEL_COUNT],
                                fx32 loads[VRX_PHYS_WHEEL_COUNT])
{
    /* Lever rule: front axle carries mg*wb_rear/wheelbase, rear axle
     * mg*wb_front/wheelbase (CoM is wb_front ahead of the front axle,
     * wb_rear behind the rear axle).  Per-wheel load = axle load / 2;
     * equilibrium compression = load / k; length = SUS_FREE - compression.
     * All divisors are non-zero constants. */
    fx32 wb   = fx32_add(VRX_PHYS_WB_FRONT, VRX_PHYS_WB_REAR);
    fx32 two_wb = fx32_add(wb, wb);
    fx32 mg   = fx32_mul(v->mass, VRX_PHYS_GRAVITY);
    fx32 load_f = fx32_mul(mg, fx32_div(VRX_PHYS_WB_REAR, two_wb));
    fx32 load_r = fx32_mul(mg, fx32_div(VRX_PHYS_WB_FRONT, two_wb));
    fx32 comp_f = fx32_div(load_f, VRX_PHYS_SPRING_RATE);
    fx32 comp_r = fx32_div(load_r, VRX_PHYS_SPRING_RATE);
    fx32 len_f  = fx32_sub(VRX_PHYS_SUS_FREE, comp_f);
    fx32 len_r  = fx32_sub(VRX_PHYS_SUS_FREE, comp_r);
    loads[0] = loads[1] = load_f;
    loads[2] = loads[3] = load_r;
    lengths[0] = lengths[1] = len_f;
    lengths[2] = lengths[3] = len_r;
}
