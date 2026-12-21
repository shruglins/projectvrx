#include "physics/vrx_physics.h"
#include "math/fx_trig.h"   /* fx_atan2 (S2c slip angle, D-S2c-3) */
#include "physics/vrx_car_params.h"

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

    /* The moment and angular_velocity are about WORLD axes; the pitch/roll
     * inertias belong to the car's lateral/forward axes. Resolve the world
     * X/Z moment into the heading frame, divide by the matching inertia,
     * and rotate the result back (yaw-only: small pitch/roll). */
    {
        fx32 c = fx_cos(v->rotation[0]);
        fx32 sn = fx_sin(v->rotation[0]);
        fx32 m_pitch = fx32_sub(fx32_mul(c, moment.x), fx32_mul(sn, moment.z));
        fx32 m_roll = fx32_add(fx32_mul(sn, moment.x), fx32_mul(c, moment.z));
        fx32 d_pitch = fx32_mul(fx32_div(m_pitch, v->pitch_inertia), dt);
        fx32 d_roll = fx32_mul(fx32_div(m_roll, v->roll_inertia), dt);
        v->angular_velocity[0] = fx32_add(v->angular_velocity[0],
            fx32_add(fx32_mul(c, d_pitch), fx32_mul(sn, d_roll)));
        v->angular_velocity[1] = fx32_add(v->angular_velocity[1],
            fx32_mul(fx32_div(moment.y, v->yaw_inertia), dt));
        v->angular_velocity[2] = fx32_add(v->angular_velocity[2],
            fx32_sub(fx32_mul(c, d_roll), fx32_mul(sn, d_pitch)));
    }
}

void vrx_phys_integrate_positions(vrx_vehicle_state *v, fx32 dt)
{
    int i;
    for (i = 0; i < 3; i++) {
        v->position[i] = fx32_add(v->position[i],
                        fx32_mul(v->velocity[i], dt));
    }
    /* World angular velocity -> Euler rates (yaw-only, small pitch/roll). */
    {
        fx32 c = fx_cos(v->rotation[0]);
        fx32 sn = fx_sin(v->rotation[0]);
        fx32 wx = v->angular_velocity[0];
        fx32 wz = v->angular_velocity[2];
        fx32 w_pitch = fx32_sub(fx32_mul(c, wx), fx32_mul(sn, wz));
        fx32 w_roll = fx32_add(fx32_mul(sn, wx), fx32_mul(c, wz));
        v->rotation[0] = (fx_turn)(v->rotation[0]
                        + angle_delta_turns(v->angular_velocity[1], dt));
        v->rotation[1] = (fx_turn)(v->rotation[1]
                        + angle_delta_turns(w_pitch, dt));
        v->rotation[2] = (fx_turn)(v->rotation[2]
                        + angle_delta_turns(w_roll, dt));
    }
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

void vrx_phys_wheel_mount_car(const vrx_car_params *p, int wheel,
                              fx_vec3 *out)
{
    /* wheel 0 = front-left, 1 = front-right, 2 = rear-left, 3 = rear-right. */
    fx32 x = (wheel & 1) ? p->track_half : -p->track_half;
    fx32 z = (wheel < 2) ? p->wb_front : -p->wb_rear;
    out->x = x;
    out->y = -p->mount_drop;
    out->z = z;
}

void vrx_phys_wheel_mount_body(int wheel, fx_vec3 *out)
{
    vrx_phys_wheel_mount_car(vrx_car_params_get(0), wheel, out);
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
    vrx_phys_ground g;

    g.height = ground_y;
    g.slope[0] = g.slope[1] = VRX_ZERO;
    return vrx_phys_wheel_solve_ground(v, R, wheel, &g);
}

/* Unit ground normal for slope (dh/dx, dh/dz): (-sx, 1, -sz) / length.
 * Exactly +Y on level ground, so flat-ground loads stay bit-identical. */
static fx_vec3 ground_normal(const vrx_phys_ground *g)
{
    fx_vec3 n = { VRX_ZERO, VRX_ONE, VRX_ZERO };

    if (g->slope[0] != VRX_ZERO || g->slope[1] != VRX_ZERO) {
        n.x = fx32_sub(VRX_ZERO, g->slope[0]);
        n.z = fx32_sub(VRX_ZERO, g->slope[1]);
        fx_vec3_normalize(&n);
    }
    return n;
}

/* floor: the lowest raw length still in contact (0 = the mount must be
 * above the ground; D-SW-5 passes VRX_PHYS_BUMP_DEPTH_MIN). */
static vrx_wheel_contact wheel_solve(const vrx_vehicle_state *v, fx_mat3 R,
                                     int wheel, const vrx_phys_ground *g,
                                     fx32 floor)
{
    const vrx_car_params *p = vrx_car_params_get(v->car);
    fx32 ground_y = g->height;
    vrx_wheel_contact c;
    fx_vec3 mount_body, mount, down_axis, v_com, omega, v_mount, r_contact;
    fx_vec3 body_down = { VRX_ZERO, -VRX_ONE, VRX_ZERO };
    fx32 dy, L_raw, compression, comp_rate;
    int64_t spring_q, damper_q, load_q, load_max_q;
    fx32 L_i;
    int down_ok;

    vrx_phys_wheel_mount_car(p, wheel, &mount_body);
    mount = fx_mat3_xform(R, mount_body);
    down_axis = fx_mat3_xform(R, body_down);

    c.r_contact = mount;            /* default; replaced below */
    c.normal = ground_normal(g);
    c.length    = p->sus_max;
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
        if (L_i > p->sus_max) {
            /* ground beyond full droop: airborne, wheel hangs at SUS_MAX */
            c.in_contact = 0;
            c.length = p->sus_max;
        } else if (L_i < floor) {
            /* mount far below the ground (degenerate): no contact. A
             * mount just below it (a hard landing, D-SW-5) is on the bump
             * stop: in contact at SUS_MIN; vrx_sim lifts the car back. */
            c.in_contact = 0;
            c.length = p->sus_min;
        } else {
            c.in_contact = 1;
            c.length = (L_i < p->sus_min) ? p->sus_min : L_i;
        }
    } else {
        c.in_contact = 0;
        c.length = p->sus_max;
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

        compression = fx32_sub(p->sus_free, c.length);
        /* damper rate = d(compression)/dt. On a static ground plane the
         * length depends only on the mount height (L = -M_y/axis_y), so the
         * rate is the mount velocity along the axis, normalised by axis_y:
         * comp_rate = v_mount.y / down_axis.y. The full dot v_mount .
         * down_axis would add v_z * sin(pitch): the ray contact point slides
         * along the ground as the car moves, and that sliding is not
         * suspension compression (D-S2b-8). The d(axis_y)/dt rotation term
         * is ~0.5 mm/s at S2b pitch rates and is dropped. */
        /* S5-7 (D-S5-20): on a slope or a bump the ground under the wheel
         * moves up or down as the wheel travels over it; that is
         * compression too. Level ground: the rate is 0 and this is the
         * S2b formula exactly. */
        {
            fx32 ground_rate = fx32_add(fx32_mul(g->slope[0], v_mount.x),
                                        fx32_mul(g->slope[1], v_mount.z));
            comp_rate = fx32_div(fx32_sub(v_mount.y, ground_rate),
                                 down_axis.y);
        }

        /* F = k*compression + c*comp_rate, kept in Q32.32 (int64) and clamped
         * to [0, LOAD_MAX] before the single conversion, so it cannot
         * saturate.  compression may be negative (drooped past free length);
         * the clamp then floors the tyre load at zero. */
        spring_q = (int64_t)p->spring_rate * (int64_t)compression;
        /* buggy-2 (D-BUG-3): rebound (extending, rate < 0) damps with
         * its own rate; the saloon has the same rate both ways. */
        damper_q = (int64_t)(comp_rate < 0 ? p->damping_rebound
                                           : p->damping) *
                   (int64_t)comp_rate;
        load_q   = spring_q + damper_q;
        /* buggy-2 (D-BUG-3): cushioned bump stop, k x^2 / zone over the
         * last zone metres before sus_min (x <= zone since length >=
         * sus_min; products < 2^60). Off (zone 0) for the saloon. */
        if (p->bumpstop_zone > 0) {
            fx32 x = fx32_sub(fx32_add(p->sus_min, p->bumpstop_zone),
                              c.length);

            if (x > 0) {
                load_q += ((int64_t)p->bumpstop_rate * (int64_t)x *
                           (int64_t)fx32_div(x, p->bumpstop_zone)) >> 16;
            }
        }
        load_max_q = (int64_t)VRX_PHYS_LOAD_MAX << 16;
        if (load_q < 0)          load_q = 0;
        else if (load_q > load_max_q) load_q = load_max_q;
        c.load = fx32_from_q32(load_q);
    }
    return c;
}

vrx_wheel_contact vrx_phys_wheel_solve_ground(const vrx_vehicle_state *v,
                                              fx_mat3 R, int wheel,
                                              const vrx_phys_ground *g)
{
    return wheel_solve(v, R, wheel, g, VRX_ZERO);
}

void vrx_phys_suspension_solve_ground(const vrx_vehicle_state *v,
                                      fx_mat3 R,
                                      const vrx_phys_ground g[VRX_PHYS_WHEEL_COUNT],
                                      vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT])
{
    int i;
    int64_t sum = 0;

    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        out[i] = wheel_solve(v, R, i, &g[i], VRX_PHYS_BUMP_DEPTH_MIN);
        sum += out[i].load;
    }
    /* D-SW-5: on a hard landing the four loads together would pass the
     * Q16.16 range of the force and moment sums; scale them down to the
     * cap together (same balance). The bump stop does the rest. */
    if (sum > (int64_t)VRX_PHYS_LOAD_TOTAL_MAX) {
        for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
            out[i].load = (fx32)(((int64_t)out[i].load *
                                  VRX_PHYS_LOAD_TOTAL_MAX) / sum);
        }
    }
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

void vrx_phys_suspension_forces(const vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT],
                                fx_vec3 *force, fx_vec3 *moment)
{
    /* Each in-contact wheel pushes the chassis up along WORLD +Y with
     * magnitude = load, reacted at the contact offset. D-S2c-1: the load is
     * deliberately NOT along the (tilted) strut axis - that left a net
     * rearward residual (~53 N) that crept the car at idle, and a tilted
     * load cannot cancel a world-vertical gravity exactly. With the load
     * world-vertical, gravity and the contact forces cancel at equilibrium
     * and the lever-rule loads produce (near-)zero net moment (the static
     * split balances 1.20/1.35 lever arms by construction). Accumulates
     * into *force / *moment. */
    int i;
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        fx_vec3 F, M;
        if (!out[i].in_contact || out[i].load == VRX_ZERO) continue;
        /* S5-7 (D-S5-20): along the ground normal; exactly world +Y on
         * level ground (D-S2c-1 unchanged there). */
        F.x = fx32_mul(out[i].normal.x, out[i].load);
        F.y = fx32_mul(out[i].normal.y, out[i].load);
        F.z = fx32_mul(out[i].normal.z, out[i].load);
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
    const vrx_car_params *p = vrx_car_params_get(v->car);
    fx32 wb   = fx32_add(p->wb_front, p->wb_rear);
    fx32 two_wb = fx32_add(wb, wb);
    fx32 mg   = fx32_mul(v->mass, VRX_PHYS_GRAVITY);
    fx32 load_f = fx32_mul(mg, fx32_div(p->wb_rear, two_wb));
    fx32 load_r = fx32_mul(mg, fx32_div(p->wb_front, two_wb));
    fx32 comp_f = fx32_div(load_f, p->spring_rate);
    fx32 comp_r = fx32_div(load_r, p->spring_rate);
    fx32 len_f  = fx32_sub(p->sus_free, comp_f);
    fx32 len_r  = fx32_sub(p->sus_free, comp_r);
    loads[0] = loads[1] = load_f;
    loads[2] = loads[3] = load_r;
    lengths[0] = lengths[1] = len_f;
    lengths[2] = lengths[3] = len_r;
}

/* ---- S2c: tyres (spec 8.2, D-S2c-3) ----------------------------------
 * Integer sqrt for the friction-circle hypot: digit-by-digit, same shape as
 * fx_vec3.c's static isqrt but valid over the full int64 range the squared
 * friction budget can reach (hx <= 2*(2^31-1)^2 < 2^63). Only ever called on
 * the saturation branch, never on the hot path (task doc: "no sqrt on the
 * hot path if avoidable"). */
static int64_t tyre_isqrt(int64_t n)
{
    int64_t res = 0;
    int64_t bit = (int64_t)1 << 62;
    while (bit > n) bit >>= 2;
    while (bit != 0) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

void vrx_phys_tyre_solve(const vrx_vehicle_state *v, fx32 dt, fx32 mu,
                         const fx32 steer[VRX_PHYS_WHEEL_COUNT],
                         const fx32 fx_req[VRX_PHYS_WHEEL_COUNT],
                         const vrx_wheel_contact contacts[VRX_PHYS_WHEEL_COUNT],
                         vrx_wheel_tire out[VRX_PHYS_WHEEL_COUNT],
                         fx_vec3 *force, fx_vec3 *moment)
{
    const vrx_car_params *p = vrx_car_params_get(v->car);
    fx_mat3 R = fx_mat3_from_euler(v->rotation[0], v->rotation[1],
                                   v->rotation[2]);
    fx_vec3 v_com = { v->velocity[0], v->velocity[1], v->velocity[2] };
    fx_vec3 omega = { v->angular_velocity[0], v->angular_velocity[1],
                      v->angular_velocity[2] };
    fx_vec3 body_fwd = { VRX_ZERO, VRX_ZERO, VRX_ONE };
    fx_vec3 body_lat = { VRX_ONE, VRX_ZERO, VRX_ZERO };
    /* Backwards-Euler wheel dynamics (D-S2c-3): s' = (s + dt*K*Fx_req) /
     * (1 + dt*K*C_x), K = r_w^2 / I_w. Unconditionally stable for the stiff
     * tyre mode (explicit Euler at 60 Hz would need C_x < ~1200 N/(m/s)).
     * Per axle (buggy-1): [0] front, [1] rear; the saloon's are equal. */
    fx32 dtk_a[2], denom_a[2];
    int i;

    for (i = 0; i < 2; i++) {
        fx32 K = fx32_div(fx32_mul(p->wheel_radius[i], p->wheel_radius[i]),
                          p->wheel_inertia[i]);
        dtk_a[i] = fx32_mul(dt, K);
        denom_a[i] = fx32_add(VRX_ONE, fx32_mul(dtk_a[i], p->slip_stiff));
    }

    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        fx_mat3 Rw;
        fx_vec3 fwd, lat, vp;
        fx32 v_long, v_lat, a_u, s0, s1, fx_t, fy_t, budget;
        fx_vec3 F, M;
        fx32 dtk = dtk_a[i >> 1], denom = denom_a[i >> 1];

        out[i].fx = VRX_ZERO;
        out[i].fy = VRX_ZERO;
        out[i].alpha = VRX_ZERO;
        out[i].slip_vel = VRX_ZERO;
        out[i].wheel_speed = v->wheel_speed[i];
        if (!contacts[i].in_contact || contacts[i].load == VRX_ZERO) {
            continue; /* airborne: no tyre force, wheel speed unchanged */
        }

        /* Wheel heading (D-S2c-2): steer the front wheels about the body up
         * axis; flat ground so the ground normal is world +Y until S2e. */
        Rw = fx_mat3_mul(R, fx_mat3_rot_y(steer[i]));
        fwd = fx_mat3_xform(Rw, body_fwd);
        lat = fx_mat3_xform(Rw, body_lat);

        /* Patch velocity on the PRE-UPDATE state (S2a generator form). */
        vp = vrx_phys_point_velocity(v_com, omega, contacts[i].r_contact);
        v_long = fx_vec3_dot(vp, fwd);
        v_lat = fx_vec3_dot(vp, lat);

        /* Slip angle: alpha = atan2(v_lat, |v_long|), unwrapped to signed
         * turn units. Fy = -C_alpha * alpha opposes lateral slip. The
         * Q16.16 product needs no shift: CORNER_STIFF is stored as N per
         * turn unit, so raw*raw is already Q16.16 newtons. Clamp silently:
         * |Fy| beyond ~32.7 kN is friction-circle territory anyway (budget
         * <= mu * 30 kN load clamp), so the circle below dominates before
         * this can bite - and a reported saturation here would poison the
         * no-saturation exit criterion on legitimate hard-slip inputs. */
        a_u = (fx32)fx_atan2(v_lat, v_long >= VRX_ZERO ? v_long : -v_long);
        if (a_u >= (fx32)32768) a_u = (fx32)((int)a_u - 65536);
        out[i].alpha = a_u;
        {
            /* D-S2c-3: Fy = -C_alpha * alpha. The minus sign is the model:
             * a_u carries the sign of the lateral slip, and the force must
             * oppose it. (A positive product here is positive feedback -
             * the tyre amplifies the slide instead of resisting it.) */
            int64_t fy_q = -((int64_t)p->corner_stiff * (int64_t)a_u);
            if (fy_q > (int64_t)VRX_INT32_MAX_FX) {
                fy_t = VRX_INT32_MAX_FX;
            } else if (fy_q < -((int64_t)VRX_INT32_MAX_FX + 1)) {
                fy_t = VRX_INT32_MIN_FX;
            } else {
                fy_t = (fx32)fy_q;
            }
        }

        /* D-S2c-5: low-speed blend. Scale Fy by min(1, |v_p| / V_LOW) so
         * the noise-amplified alpha near zero patch speed cannot deliver
         * a friction-budget-scale kick in a noise-determined direction,
         * and the closed tyre/vehicle loop stays stable at low speed;
         * at |v_p| >= 2 m/s the factor is 1 and D-S2c-3 is unchanged.
         * alpha itself stays the raw atan2 value in the state. Applied
         * before the friction circle (the tyre simply makes less force;
         * the circle never has to absorb the blend). */
        {
            fx32 vlen = fx_vec3_len(vp);
            fx32 blend;
            if (vlen >= VRX_PHYS_TYRE_V_LOW) {
                blend = VRX_ONE; /* full D-S2c-3 model at speed */
            } else {
                blend = fx32_div(vlen, VRX_PHYS_TYRE_V_LOW);
            }
            fy_t = fx32_mul(fy_t, blend);
        }

        /* Longitudinal: slip velocity s = u - v_long, backwards-Euler
         * update, Fx = C_x * s'. */
        s0 = fx32_sub(v->wheel_speed[i], v_long);
        s1 = fx32_div(fx32_add(s0, fx32_mul(dtk, fx_req[i])), denom);
        out[i].slip_vel = s1;
        out[i].wheel_speed = fx32_add(v_long, s1);
        fx_t = fx32_from_q32((int64_t)p->slip_stiff * (int64_t)s1);

        /* Friction circle: squared int64 comparison in Q16.16 (each force
         * is an fx32, so the sum of squares cannot overflow int64); scale
         * both forces proportionally only when over budget. */
        budget = fx32_mul(mu, contacts[i].load);
        {
            int64_t hx = (int64_t)fx_t * fx_t + (int64_t)fy_t * fy_t;
            int64_t b2 = (int64_t)budget * budget;
            if (hx > b2) {
                int64_t h = tyre_isqrt(hx);            /* hypot, Q16.16 */
                fx32 scale = (fx32)(((int64_t)budget << 16) / h);
                fx_t = fx32_mul(fx_t, scale);
                fy_t = fx32_mul(fy_t, scale);
            }
        }
        out[i].fx = fx_t;
        out[i].fy = fy_t;

        /* Apply at the contact patch along the wheel axes; offset moment via
         * the S2a power-consistent generator form. */
        F.x = fx32_add(fx32_mul(fwd.x, fx_t), fx32_mul(lat.x, fy_t));
        F.y = fx32_add(fx32_mul(fwd.y, fx_t), fx32_mul(lat.y, fy_t));
        F.z = fx32_add(fx32_mul(fwd.z, fx_t), fx32_mul(lat.z, fy_t));
        M = vrx_phys_moment(F, contacts[i].r_contact);
        force->x = fx32_add(force->x, F.x);
        force->y = fx32_add(force->y, F.y);
        force->z = fx32_add(force->z, F.z);
        moment->x = fx32_add(moment->x, M.x);
        moment->y = fx32_add(moment->y, M.y);
        moment->z = fx32_add(moment->z, M.z);
    }
}
