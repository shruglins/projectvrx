/* Track boundary collision response (S3b-5). See vrx_barrier.h. */

#include "physics/vrx_barrier.h"

#include "core/vrx_prof.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "world/vrx_track.h"

static const fx32 g_points[VRX_BARRIER_POINT_COUNT][2] = { /* body x, z */
    { 0, VRX_BARRIER_NOSE_Z },
    { -VRX_BARRIER_HALF_WIDTH, VRX_BARRIER_BODY_Z },
    { VRX_BARRIER_HALF_WIDTH, VRX_BARRIER_BODY_Z },
    { -VRX_BARRIER_HALF_WIDTH, -VRX_BARRIER_BODY_Z },
    { VRX_BARRIER_HALF_WIDTH, -VRX_BARRIER_BODY_Z }
};

/* CoM -> point i in the world XZ plane (yaw only). */
static void point_offset(const vrx_vehicle_state *v, int i,
                         fx32 *rx, fx32 *rz)
{
    fx32 c = fx_cos(v->rotation[0]);
    fx32 s = fx_sin(v->rotation[0]);
    fx32 x = g_points[i][0];
    fx32 z = g_points[i][1];

    *rx = fx32_add(fx32_mul(x, c), fx32_mul(z, s));
    *rz = fx32_sub(fx32_mul(z, c), fx32_mul(x, s));
}

void vrx_barrier_point(const vrx_vehicle_state *v, int i, fx32 out[3])
{
    fx32 rx, rz;

    point_offset(v, i, &rx, &rz);
    out[0] = fx32_add(v->position[0], rx);
    out[1] = v->position[1];
    out[2] = fx32_add(v->position[2], rz);
}

/* Yaw lever arm of a unit force (dx, dz) at offset (rx, rz): the y
 * component of vrx_phys_moment. */
static fx32 yaw_arm(fx32 dx, fx32 dz, fx32 rx, fx32 rz)
{
    return fx32_sub(fx32_mul(dx, rz), fx32_mul(dz, rx));
}

/* Speed of the point at (rx, rz) along (dx, dz). The rotational part is
 * omega_y * arm: the dual of yaw_arm (see vrx_phys_point_velocity). */
static fx32 point_speed(const vrx_vehicle_state *v, fx32 dx, fx32 dz, fx32 arm)
{
    return fx32_add(fx32_add(fx32_mul(v->velocity[0], dx),
                             fx32_mul(v->velocity[2], dz)),
                    fx32_mul(v->angular_velocity[1], arm));
}

/* Impulse per unit mass (m/s) that changes the point speed by dv. Working
 * per unit mass avoids 1/m, which is only 55 raw units in Q16.16. */
static fx32 impulse_for(fx32 dv, fx32 arm, fx32 m_over_i)
{
    return fx32_div(dv, fx32_add(VRX_ONE,
                    fx32_mul(fx32_mul(arm, arm), m_over_i)));
}

static void apply_impulse(vrx_vehicle_state *v, fx32 dx, fx32 dz, fx32 arm,
                          fx32 j, fx32 m_over_i)
{
    v->velocity[0] = fx32_add(v->velocity[0], fx32_mul(dx, j));
    v->velocity[2] = fx32_add(v->velocity[2], fx32_mul(dz, j));
    v->angular_velocity[1] = fx32_add(v->angular_velocity[1],
        fx32_mul(fx32_mul(arm, j), m_over_i));
}

/* See VRX_BARRIER_ASSIST_YAW. Only ever raises the yaw rate towards the
 * steered side. */
static void drive_away_assist(vrx_vehicle_state *v)
{
    fx_vec3 ground = { v->velocity[0], VRX_ZERO, v->velocity[2] };
    fx32 *wy = &v->angular_velocity[1];

    if (v->throttle <= VRX_ZERO || v->brake > VRX_ZERO || v->gear < 0 ||
        fx_vec3_len(ground) > VRX_BARRIER_ASSIST_SPEED) {
        return;
    }
    if (v->steering_angle > VRX_ZERO && *wy < VRX_BARRIER_ASSIST_YAW) {
        *wy = VRX_BARRIER_ASSIST_YAW;
    } else if (v->steering_angle < VRX_ZERO && *wy > -VRX_BARRIER_ASSIST_YAW) {
        *wy = -VRX_BARRIER_ASSIST_YAW;
    }
}

static int solve(vrx_vehicle_state *v, int hint)
{
    vrx_track_barrier_hit hit;
    fx32 m_over_i;
    int i, touched = 0, nose = 0;

    /* Cheap reject: one query for the CoM. The outline only needs testing
     * when some point could reach the line. */
    if (!vrx_track_barrier(v->position, hint, &hit) ||
        hit.penetration <= -VRX_BARRIER_REACH) {
        return 0;
    }
    m_over_i = fx32_div(v->mass, v->yaw_inertia);

    for (i = 0; i < VRX_BARRIER_POINT_COUNT; i++) {
        fx32 p[3], rx, rz, nx, nz, arm, vn;

        vrx_barrier_point(v, i, p);
        if (!vrx_track_barrier(p, hit.segment, &hit) ||
            hit.penetration <= VRX_ZERO) {
            continue;
        }
        touched = 1;
        nose |= i == 0;
        point_offset(v, i, &rx, &rz);
        nx = hit.normal[0]; /* outward: centreline -> barrier */
        nz = hit.normal[1];

        /* Push the whole car back so this point sits on the line. */
        v->position[0] = fx32_sub(v->position[0],
                                  fx32_mul(nx, hit.penetration));
        v->position[2] = fx32_sub(v->position[2],
                                  fx32_mul(nz, hit.penetration));

        arm = yaw_arm(nx, nz, rx, rz);
        vn = point_speed(v, nx, nz, arm);
        if (vn > VRX_ZERO) { /* moving into the wall */
            fx32 e = vn > VRX_BARRIER_REST_SPEED ? VRX_BARRIER_RESTITUTION
                                                 : VRX_ZERO;
            fx32 dv = fx32_add(vn, fx32_mul(vn, e));
            fx32 jn = impulse_for(dv, arm, m_over_i);
            fx32 tx = nz, tz = fx32_sub(VRX_ZERO, nx); /* along the wall */
            fx32 tarm = yaw_arm(tx, tz, rx, rz);
            fx32 jt, jmax = fx32_mul(jn, VRX_BARRIER_FRICTION);

            apply_impulse(v, nx, nz, arm, fx32_sub(VRX_ZERO, jn), m_over_i);

            /* Scrape friction, capped by the normal impulse. */
            jt = impulse_for(fx32_sub(VRX_ZERO, point_speed(v, tx, tz, tarm)),
                             tarm, m_over_i);
            if (jt > jmax) {
                jt = jmax;
            } else if (jt < -jmax) {
                jt = -jmax;
            }
            apply_impulse(v, tx, tz, tarm, jt, m_over_i);
        }
    }
    if (nose) {
        drive_away_assist(v);
    }
    return touched;
}

int vrx_barrier_solve(vrx_vehicle_state *v, int hint)
{
    int prof = vrx_prof_enter(VRX_PROF_BARRIER);
    int touched = solve(v, hint);

    vrx_prof_leave(prof);
    return touched;
}
