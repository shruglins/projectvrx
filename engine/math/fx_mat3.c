#include "math/fx_mat3.h"
#include "math/fx_trig.h"

fx_mat3 fx_mat3_identity(void)
{
    fx_mat3 r;
    int i;
    for (i = 0; i < 3; i++) {
        r.m[i][0] = (i == 0) ? VRX_ONE : VRX_ZERO;
        r.m[i][1] = (i == 1) ? VRX_ONE : VRX_ZERO;
        r.m[i][2] = (i == 2) ? VRX_ONE : VRX_ZERO;
    }
    return r;
}

fx_mat3 fx_mat3_mul(fx_mat3 a, fx_mat3 b)
{
    fx_mat3 r;
    int i, j;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            /* Wide intermediate: three Q32.32 products with one rounding
             * step. Partial sums can leave int64 range for extreme
             * components; fx32_from_q64_sum3 turns that into saturation
             * (tested in mat3_wide_products_and_saturation). */
            r.m[i][j] = fx32_from_q64_sum3(
                (int64_t)a.m[i][0] * (int64_t)b.m[0][j],
                (int64_t)a.m[i][1] * (int64_t)b.m[1][j],
                (int64_t)a.m[i][2] * (int64_t)b.m[2][j]);
        }
    }
    return r;
}

fx_mat3 fx_mat3_transpose(fx_mat3 a)
{
    fx_mat3 r;
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            r.m[i][j] = a.m[j][i];
    return r;
}

fx_vec3 fx_mat3_xform(fx_mat3 a, fx_vec3 v)
{
    fx_vec3 r;
    int i;
    for (i = 0; i < 3; i++) {
        int64_t px = (int64_t)a.m[i][0] * (int64_t)v.x;
        int64_t py = (int64_t)a.m[i][1] * (int64_t)v.y;
        int64_t pz = (int64_t)a.m[i][2] * (int64_t)v.z;
        (&r.x)[i] = fx32_from_q64_sum3(px, py, pz);
    }
    return r;
}

fx_mat3 fx_mat3_rot_x(fx_turn a)
{
    fx32 c = fx_cos(a), s = fx_sin(a);
    fx_mat3 r;
    r.m[0][0] = VRX_ONE; r.m[0][1] = VRX_ZERO;  r.m[0][2] = VRX_ZERO;
    r.m[1][0] = VRX_ZERO; r.m[1][1] = c;        r.m[1][2] = s;
    r.m[2][0] = VRX_ZERO; r.m[2][1] = -s;       r.m[2][2] = c;
    return r;
}

fx_mat3 fx_mat3_rot_y(fx_turn a)
{
    fx32 c = fx_cos(a), s = fx_sin(a);
    fx_mat3 r;
    r.m[0][0] = c;  r.m[0][1] = VRX_ZERO; r.m[0][2] = s;
    r.m[1][0] = VRX_ZERO; r.m[1][1] = VRX_ONE; r.m[1][2] = VRX_ZERO;
    r.m[2][0] = -s; r.m[2][1] = VRX_ZERO; r.m[2][2] = c;
    return r;
}

fx_mat3 fx_mat3_rot_z(fx_turn a)
{
    fx32 c = fx_cos(a), s = fx_sin(a);
    fx_mat3 r;
    r.m[0][0] = c;  r.m[0][1] = s;  r.m[0][2] = VRX_ZERO;
    r.m[1][0] = -s; r.m[1][1] = c;  r.m[1][2] = VRX_ZERO;
    r.m[2][0] = VRX_ZERO; r.m[2][1] = VRX_ZERO; r.m[2][2] = VRX_ONE;
    return r;
}

fx_mat3 fx_mat3_from_euler(fx_turn yaw, fx_turn pitch, fx_turn roll)
{
    /* Intrinsic body-axis sequence yaw -> pitch -> roll:
     * R = Ry(yaw) * Rx(pitch) * Rz(roll). */
    fx_mat3 rx = fx_mat3_rot_x(pitch);
    fx_mat3 rz = fx_mat3_rot_z(roll);
    fx_mat3 ry = fx_mat3_rot_y(yaw);
    return fx_mat3_mul(ry, fx_mat3_mul(rx, rz));
}

fx_mat3 fx_mat3_orthonormalise(fx_mat3 a)
{
    fx_mat3 r;
    fx_vec3 r0, r1, r2;
    fx32 len, d0, d1, inv;

    r0.x = a.m[0][0]; r0.y = a.m[0][1]; r0.z = a.m[0][2];
    r1.x = a.m[1][0]; r1.y = a.m[1][1]; r1.z = a.m[1][2];
    r2.x = a.m[2][0]; r2.y = a.m[2][1]; r2.z = a.m[2][2];

    /* Row 0: normalise. */
    len = fx_vec3_len(r0);
    if (len == 0)
        return a;
    inv = fx32_div(VRX_ONE, len);
    r0 = fx_vec3_scale(r0, inv);

    /* Row 1: project out row 0, then normalise. */
    d0 = fx_vec3_dot(r1, r0);
    r1 = fx_vec3_sub(r1, fx_vec3_scale(r0, d0));
    len = fx_vec3_len(r1);
    if (len == 0)
        return a; /* rank-deficient: leave input unchanged */
    inv = fx32_div(VRX_ONE, len);
    r1 = fx_vec3_scale(r1, inv);

    /* Row 2: project out rows 0 and 1, then normalise. */
    d0 = fx_vec3_dot(r2, r0);
    d1 = fx_vec3_dot(r2, r1);
    r2 = fx_vec3_sub(fx_vec3_sub(r2, fx_vec3_scale(r0, d0)),
                     fx_vec3_scale(r1, d1));
    len = fx_vec3_len(r2);
    if (len == 0)
        return a;
    inv = fx32_div(VRX_ONE, len);
    r2 = fx_vec3_scale(r2, inv);

    r.m[0][0] = r0.x; r.m[0][1] = r0.y; r.m[0][2] = r0.z;
    r.m[1][0] = r1.x; r.m[1][1] = r1.y; r.m[1][2] = r1.z;
    r.m[2][0] = r2.x; r.m[2][1] = r2.y; r.m[2][2] = r2.z;
    return r;
}
