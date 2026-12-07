#include "test_harness.h"
#include "fp_ref.h"
#include "math/fx_mat3.h"
#include <math.h>

/* S1b matrix tests. Documented tolerance (docs/fixed_point.md): composed
 * matrix ops <= 2 units vs the double-precision reference. */

#define CHK_NEAR_D(a, b, tol, msg) \
    VRX_CHECK(fabs((double)(a) - (double)(b)) <= (tol), msg)
#define CHK_EQ_LL(a, b, msg) VRX_CHECK((long long)(a) == (long long)(b), msg)
#define FXI(n) ((fx32)((int64_t)(n) * 65536))
#define TOL2 2.0

static uint32_t lcg(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return *s;
}

static int mat_eq_eye(fx_mat3 m, double tol, const char *msg)
{
    int i, j, ok = 1;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) {
            double want = (i == j) ? 1.0 : 0.0;
            if (fabs(ref_from_fx(m.m[i][j]) - want) > tol) ok = 0;
        }
    VRX_CHECK(ok, msg);
    return ok;
}

VRX_TEST(mat3_identity_xform_exact)
{
    fx_mat3 eye = fx_mat3_identity();
    fx_vec3 v = { FXI(3), FXI(-7), FXI(12) };
    fx_vec3 r = fx_mat3_xform(eye, v);
    CHK_EQ_LL(r.x, FXI(3), "identity xform x");
    CHK_EQ_LL(r.y, FXI(-7), "identity xform y");
    CHK_EQ_LL(r.z, FXI(12), "identity xform z");
    mat_eq_eye(eye, 0.0, "identity matrix exact");
}

VRX_TEST(mat3_quarter_turn_exact)
{
    fx_vec3 fwd = { 0, 0, 65536 }, right = { 65536, 0, 0 };
    fx_vec3 r;
    /* Yaw +90deg (nose right): forward -> +X. */
    r = fx_mat3_xform(fx_mat3_rot_y(16384), fwd);
    CHK_EQ_LL(r.x, 65536, "yaw+90: fwd -> +X");
    CHK_EQ_LL(r.y, 0, "yaw+90: fwd y = 0");
    CHK_EQ_LL(r.z, 0, "yaw+90: fwd z = 0");
    /* Pitch +90deg (nose up): forward -> +Y. */
    r = fx_mat3_xform(fx_mat3_rot_x(16384), fwd);
    CHK_EQ_LL(r.y, 65536, "pitch+90: fwd -> +Y");
    /* Roll +90deg (right side dips): right -> -Y. */
    r = fx_mat3_xform(fx_mat3_rot_z(16384), right);
    CHK_EQ_LL(r.y, -65536, "roll+90: right -> -Y");
    /* 180deg checks. */
    r = fx_mat3_xform(fx_mat3_rot_y(32768), fwd);
    CHK_EQ_LL(r.z, -65536, "yaw+180: fwd -> -Z");
    r = fx_mat3_xform(fx_mat3_rot_x(49152), fwd);
    CHK_EQ_LL(r.y, -65536, "pitch-90: fwd -> -Y");
}

VRX_TEST(mat3_orthonormality)
{
    const fx_turn angles[] = { 0, 4096, 8192, 16384, 32768, 50000 };
    size_t i;
    for (i = 0; i < sizeof(angles) / sizeof(angles[0]); i++) {
        fx_mat3 m = fx_mat3_rot_y(angles[i]);
        int r, c;
        for (r = 0; r < 3; r++) {
            fx_vec3 row = { m.m[r][0], m.m[r][1], m.m[r][2] };
            double l2 = ref_from_fx(fx_vec3_len_sq(row));
            CHK_NEAR_D(l2, 1.0, TOL2 / 65536.0, "row unit length");
            for (c = r + 1; c < 3; c++) {
                fx_vec3 row2 = { m.m[c][0], m.m[c][1], m.m[c][2] };
                CHK_NEAR_D(ref_from_fx(fx_vec3_dot(row, row2)), 0.0,
                           TOL2 / 65536.0, "rows orthogonal");
            }
        }
    }
}

VRX_TEST(mat3_mul_transpose_inverse)
{
    fx_mat3 a = fx_mat3_rot_y(8192);
    fx_mat3 at = fx_mat3_transpose(a);
    mat_eq_eye(fx_mat3_mul(a, at), TOL2, "R * R^T = I");
    mat_eq_eye(fx_mat3_mul(at, a), TOL2, "R^T * R = I");
    {
        fx_mat3 b = fx_mat3_rot_x(50000);
        fx_mat3 bt = fx_mat3_transpose(b);
        int r, c, exact = 1;
        for (r = 0; r < 3; r++)
            for (c = 0; c < 3; c++)
                if (bt.m[r][c] != b.m[c][r]) exact = 0;
        VRX_CHECK(exact, "transpose swaps elements exactly");
        VRX_CHECK(fx_mat3_transpose(bt).m[2][2] == b.m[2][2],
                  "transpose(transpose) exact");
    }
}

VRX_TEST(mat3_euler_matches_fp)
{
    uint32_t seed = 0xE1E70123u;
    int i;
    for (i = 0; i < 256; i++) {
        fx_turn yaw = (fx_turn)(lcg(&seed) >> 16);
        fx_turn pitch = (fx_turn)(lcg(&seed) >> 16);
        fx_turn roll = (fx_turn)(lcg(&seed) >> 16);
        fx_mat3 m = fx_mat3_from_euler(yaw, pitch, roll);
        ref_mat3 rm = ref_mat3_from_euler(yaw / 65536.0, pitch / 65536.0,
                                          roll / 65536.0);
        int r, c;
        for (r = 0; r < 3; r++)
            for (c = 0; c < 3; c++)
                CHK_NEAR_D(ref_from_fx(m.m[r][c]) - rm.m[r][c], 0.0, TOL2,
                           "euler rotation vs FP reference");
    }
}

VRX_TEST(mat3_euler_sign_conventions)
{
    /* docs/coordinate_system.md: yaw+ turns nose toward +X, pitch+ raises
     * the nose, roll+ dips the right side. Small-angle sign checks. */
    fx_mat3 m;
    fx_vec3 fwd = { 0, 0, 65536 }, right = { 65536, 0, 0 };
    fx_vec3 r;

    m = fx_mat3_from_euler(1000, 0, 0);
    r = fx_mat3_xform(m, fwd);
    VRX_CHECK(r.x > 0, "yaw+: forward moves toward +X");

    m = fx_mat3_from_euler(0, 1000, 0);
    r = fx_mat3_xform(m, fwd);
    VRX_CHECK(r.y > 0, "pitch+: nose moves toward +Y");

    m = fx_mat3_from_euler(0, 0, 1000);
    r = fx_mat3_xform(m, right);
    VRX_CHECK(r.y < 0, "roll+: right side moves toward -Y");

    /* Columns of a body rotation are the body axes in world frame:
     * col 2 = forward, col 1 = up, col 0 = right (left-handed basis).
     * Yaw 45deg + pitch 45deg is strictly inside the first octant, so the
     * forward column must point +X (yaw right), +Y (pitch up) and still
     * +Z (not turned past 90deg). At yaw = exactly 90deg the z component
     * is exactly zero, so interior angles are required for strict signs. */
    m = fx_mat3_from_euler(8192, 8192, 0);
    r.x = m.m[0][2]; r.y = m.m[1][2]; r.z = m.m[2][2];
    VRX_CHECK(r.x > 0 && r.z > 0 && r.y > 0,
              "yaw+pitch: forward column has +X, +Y, +Z");
}

VRX_TEST(mat3_orthonormalise)
{
    fx_mat3 base = fx_mat3_from_euler(20000, 30000, 10000);
    int i;
    /* Scaling a rotation by 4 then orthonormalising recovers it. */
    {
        fx_mat3 scaled;
        for (i = 0; i < 9; i++) {
            int r = i / 3, c = i % 3;
            scaled.m[r][c] = fx32_mul(base.m[r][c], fx32_from_int(4));
        }
        fx_mat3 o = fx_mat3_orthonormalise(scaled);
        mat_eq_eye(fx_mat3_mul(o, fx_mat3_transpose(o)), TOL2,
                   "ortho(4R) stays orthonormal");
        for (i = 0; i < 3; i++) {
            int c;
            for (c = 0; c < 3; c++)
                CHK_NEAR_D(ref_from_fx(o.m[i][c]) - ref_from_fx(base.m[i][c]),
                           0.0, 3.0, "ortho(4R) recovers R");
        }
    }
    /* Degenerate input (zero matrix) is returned unchanged. */
    {
        fx_mat3 z = fx_mat3_identity();
        int r, c;
        for (r = 0; r < 3; r++)
            for (c = 0; c < 3; c++)
                z.m[r][c] = 0;
        fx_mat3 o = fx_mat3_orthonormalise(z);
        int same = 1;
        for (r = 0; r < 3; r++)
            for (c = 0; c < 3; c++)
                if (o.m[r][c] != 0) same = 0;
        VRX_CHECK(same, "zero matrix returned unchanged");
    }
    /* Tiny perturbation of a rotation stays close to it. */
    {
        uint32_t seed = 0xBEEF0001u;
        fx_mat3 p;
        int r, c;
        for (r = 0; r < 3; r++)
            for (c = 0; c < 3; c++) {
                int noise = (int)(lcg(&seed) % 9) - 4; /* -4..+4 units */
                p.m[r][c] = base.m[r][c] + (fx32)noise;
            }
        fx_mat3 o = fx_mat3_orthonormalise(p);
        for (r = 0; r < 3; r++)
            for (c = 0; c < 3; c++)
                CHK_NEAR_D(ref_from_fx(o.m[r][c]) - ref_from_fx(base.m[r][c]),
                           0.0, 0.001, "perturbed rotation re-orthonormalised");
    }
}

VRX_TEST(mat3_wide_products_and_saturation)
{
    /* Components ~1000 m with rotation: products reach 3 * 1000^2 = 3e6 m,
     * inside Q16.16; wide intermediates keep a single rounding. */
    fx_mat3 a, b, r;
    ref_mat3 ra, rb, rr;
    int i;
    for (i = 0; i < 9; i++) {
        int rr_i = i / 3, c = i % 3;
        a.m[rr_i][c] = fx32_from_int(1000);
        ra.m[rr_i][c] = 1000.0;
    }
    b = fx_mat3_rot_y(8192);
    rb = ref_mat3_rot_y(8192 / 65536.0);
    r = fx_mat3_mul(a, b);
    rr = ref_mat3_mul(ra, rb);
    for (i = 0; i < 9; i++) {
        int rr_i = i / 3, c = i % 3;
        CHK_NEAR_D(ref_from_fx(r.m[rr_i][c]) - rr.m[rr_i][c], 0.0, TOL2,
                   "wide-product mul vs FP");
    }
    CHK_EQ_LL(vrx_fx32_saturated(), 0, "wide products do not saturate in range");

    /* Extreme components: exact products fit int64 but the result does not
     * fit Q16.16 -> saturate, set flag (trap in VRX_FP_CHECK_OVERFLOW
     * builds; this test runs in the default build). */
    {
        fx_mat3 big;
        int k;
        for (k = 0; k < 9; k++) big.m[k / 3][k % 3] = VRX_INT32_MAX_FX;
        vrx_fx32_clear_flag();
        (void)fx_mat3_mul(big, big);
        VRX_CHECK(vrx_fx32_saturated(), "extreme mul saturates and flags");
        vrx_fx32_clear_flag();
    }
}

const vrx_test_case vrx_mat3_tests[] = {
    { "mat3_identity_xform_exact",        mat3_identity_xform_exact },
    { "mat3_quarter_turn_exact",          mat3_quarter_turn_exact },
    { "mat3_orthonormality",              mat3_orthonormality },
    { "mat3_mul_transpose_inverse",       mat3_mul_transpose_inverse },
    { "mat3_euler_matches_fp",            mat3_euler_matches_fp },
    { "mat3_euler_sign_conventions",      mat3_euler_sign_conventions },
    { "mat3_orthonormalise",              mat3_orthonormalise },
    { "mat3_wide_products_and_saturation", mat3_wide_products_and_saturation },
};
const int vrx_mat3_count =
    (int)(sizeof(vrx_mat3_tests) / sizeof(vrx_mat3_tests[0]));
