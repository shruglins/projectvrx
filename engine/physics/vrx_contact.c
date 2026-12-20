/* Car-to-car contact (S5-4, D-S5-17). See vrx_contact.h. */

#include "physics/vrx_contact.h"

#include "math/fx_trig.h"
#include "math/fx_vec3.h"

static const fx32 g_circle_z[VRX_CONTACT_CIRCLES] = {
    VRX_CONTACT_FRONT_Z, VRX_CONTACT_MIDDLE_Z, VRX_CONTACT_REAR_Z
};

/* Circle centres of a car, all of them: one sine and cosine. */
static void circles(const vrx_vehicle_state *v,
                    fx32 out[VRX_CONTACT_CIRCLES][2])
{
    fx32 s = fx_sin(v->rotation[0]), c = fx_cos(v->rotation[0]);
    int i;

    for (i = 0; i < VRX_CONTACT_CIRCLES; i++) {
        out[i][0] = fx32_add(v->position[0], fx32_mul(g_circle_z[i], s));
        out[i][1] = fx32_add(v->position[2], fx32_mul(g_circle_z[i], c));
    }
}

void vrx_contact_circle(const vrx_vehicle_state *v, int i, fx32 out[2])
{
    fx32 all[VRX_CONTACT_CIRCLES][2];

    circles(v, all);
    out[0] = all[i][0];
    out[1] = all[i][1];
}

/* Farther apart than `limit` (m, with room for rounding)? Squares only. */
static int apart(fx32 dx, fx32 dz, fx32 limit)
{
    return (int64_t)dx * dx + (int64_t)dz * dz > (int64_t)limit * limit;
}

/* A millimetre more than the distance at which two circles touch, and the
 * same for the CoMs of two cars end to end: beyond these the rounded length
 * cannot come out as a touch, so the square root can be skipped. */
#define TOUCH_LIMIT (2 * VRX_CONTACT_RADIUS + 66)
#define CAR_LIMIT   (2 * VRX_CONTACT_FRONT_Z + TOUCH_LIMIT)

/* Yaw lever arm of a unit force (dx, dz) at offset (rx, rz), and the speed
 * of that point along (dx, dz): as in vrx_barrier.c. */
static fx32 yaw_arm(fx32 dx, fx32 dz, fx32 rx, fx32 rz)
{
    return fx32_sub(fx32_mul(dx, rz), fx32_mul(dz, rx));
}

static fx32 point_speed(const vrx_vehicle_state *v, fx32 dx, fx32 dz,
                        fx32 arm)
{
    return fx32_add(fx32_add(fx32_mul(v->velocity[0], dx),
                             fx32_mul(v->velocity[2], dz)),
                    fx32_mul(v->angular_velocity[1], arm));
}

static void apply_impulse(vrx_vehicle_state *v, fx32 dx, fx32 dz, fx32 arm,
                          fx32 j, fx32 m_over_i)
{
    v->velocity[0] = fx32_add(v->velocity[0], fx32_mul(dx, j));
    v->velocity[2] = fx32_add(v->velocity[2], fx32_mul(dz, j));
    v->angular_velocity[1] = fx32_add(v->angular_velocity[1],
        fx32_mul(fx32_mul(arm, j), m_over_i));
}

int vrx_contact_solve(vrx_vehicle_state *a, vrx_vehicle_state *b)
{
    fx32 ca[VRX_CONTACT_CIRCLES][2], cb[VRX_CONTACT_CIRCLES][2];
    fx32 best = 0, nx = 0, nz = 0, px = 0, pz = 0;
    fx32 ka, kb, rax, raz, rbx, rbz, arm_a, arm_b, vn, half;
    int i, j;

    /* Cheap reject on the CoMs. */
    {
        fx32 dx = fx32_sub(b->position[0], a->position[0]);
        fx32 dz = fx32_sub(b->position[2], a->position[2]);
        fx32 dy = fx32_sub(b->position[1], a->position[1]);

        /* S5-7: a car on a bridge and one in the tunnel below it are
         * never in contact (same height on a flat circuit). */
        if (dx >= VRX_CONTACT_REACH || dx <= -VRX_CONTACT_REACH ||
            dz >= VRX_CONTACT_REACH || dz <= -VRX_CONTACT_REACH ||
            dy >= VRX_CONTACT_HEIGHT || dy <= -VRX_CONTACT_HEIGHT ||
            apart(dx, dz, CAR_LIMIT)) {
            return 0;
        }
    }
    circles(a, ca);
    circles(b, cb);
    /* Every overlapping pair counts: the push uses the deepest overlap,
     * the normal and the contact point are the overlap-weighted means
     * (side by side, all three pairs touch). Fixed loop order. */
    {
        int64_t wx = 0, wz = 0, wpx = 0, wpz = 0, wsum = 0;

        for (i = 0; i < VRX_CONTACT_CIRCLES; i++) {
            for (j = 0; j < VRX_CONTACT_CIRCLES; j++) {
                fx_vec3 d = { fx32_sub(cb[j][0], ca[i][0]), VRX_ZERO,
                              fx32_sub(cb[j][1], ca[i][1]) };
                fx32 len, pen, ux, uz;

                if (apart(d.x, d.z, TOUCH_LIMIT)) {
                    continue;
                }
                len = fx_vec3_len(d);
                pen = fx32_sub(2 * VRX_CONTACT_RADIUS, len);
                if (pen <= 0) {
                    continue;
                }
                best = pen > best ? pen : best;
                if (len > 0) {
                    ux = fx32_div(d.x, len);
                    uz = fx32_div(d.z, len);
                } else {
                    /* Same centre: along the line between the CoMs, or +X
                     * if they coincide too. */
                    fx_vec3 c = { fx32_sub(b->position[0], a->position[0]),
                                  VRX_ZERO,
                                  fx32_sub(b->position[2], a->position[2]) };
                    if (fx_vec3_normalize(&c) > 0) {
                        ux = c.x;
                        uz = c.z;
                    } else {
                        ux = VRX_ONE;
                        uz = 0;
                    }
                }
                wx += (int64_t)ux * pen;
                wz += (int64_t)uz * pen;
                wpx += (int64_t)((ca[i][0] >> 1) + (cb[j][0] >> 1)) * pen;
                wpz += (int64_t)((ca[i][1] >> 1) + (cb[j][1] >> 1)) * pen;
                wsum += pen;
            }
        }
        if (wsum > 0) {
            fx_vec3 nn = { (fx32)(wx / wsum), VRX_ZERO, (fx32)(wz / wsum) };

            if (fx_vec3_normalize(&nn) == 0) {
                nn.x = VRX_ONE;
            }
            nx = nn.x;
            nz = nn.z;
            px = (fx32)(wpx / wsum);
            pz = (fx32)(wpz / wsum);
        }
    }
    if (best <= 0) {
        return 0;
    }

    /* Apart, half each, along the normal (a -> b). */
    half = best / 2;
    a->position[0] = fx32_sub(a->position[0], fx32_mul(nx, half));
    a->position[2] = fx32_sub(a->position[2], fx32_mul(nz, half));
    b->position[0] = fx32_add(b->position[0], fx32_mul(nx, best - half));
    b->position[2] = fx32_add(b->position[2], fx32_mul(nz, best - half));

    rax = fx32_sub(px, a->position[0]);
    raz = fx32_sub(pz, a->position[2]);
    rbx = fx32_sub(px, b->position[0]);
    rbz = fx32_sub(pz, b->position[2]);
    ka = fx32_div(a->mass, a->yaw_inertia);
    kb = fx32_div(b->mass, b->yaw_inertia);

    arm_a = yaw_arm(nx, nz, rax, raz);
    arm_b = yaw_arm(nx, nz, rbx, rbz);
    /* Closing speed of b's point toward a's along the normal. */
    vn = fx32_sub(point_speed(a, nx, nz, arm_a), point_speed(b, nx, nz, arm_b));
    if (vn > 0) {
        fx32 e = vn > VRX_CONTACT_REST_SPEED ? VRX_CONTACT_RESTITUTION : 0;
        fx32 denom = fx32_add(2 * VRX_ONE,
                              fx32_add(fx32_mul(fx32_mul(arm_a, arm_a), ka),
                                       fx32_mul(fx32_mul(arm_b, arm_b), kb)));
        fx32 jn = fx32_div(fx32_add(vn, fx32_mul(vn, e)), denom);
        fx32 tx = nz, tz = fx32_sub(VRX_ZERO, nx);
        fx32 ta = yaw_arm(tx, tz, rax, raz), tb = yaw_arm(tx, tz, rbx, rbz);
        fx32 vt, jt, jmax = fx32_mul(jn, VRX_CONTACT_FRICTION);

        apply_impulse(a, nx, nz, arm_a, fx32_sub(VRX_ZERO, jn), ka);
        apply_impulse(b, nx, nz, arm_b, jn, kb);

        /* Rubbing: friction along the contact, capped by the push. */
        vt = fx32_sub(point_speed(a, tx, tz, ta), point_speed(b, tx, tz, tb));
        denom = fx32_add(2 * VRX_ONE,
                         fx32_add(fx32_mul(fx32_mul(ta, ta), ka),
                                  fx32_mul(fx32_mul(tb, tb), kb)));
        jt = fx32_div(vt, denom);
        jt = jt > jmax ? jmax : jt < -jmax ? -jmax : jt;
        apply_impulse(a, tx, tz, ta, fx32_sub(VRX_ZERO, jt), ka);
        apply_impulse(b, tx, tz, tb, jt, kb);
    }
    return 1;
}
