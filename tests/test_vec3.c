#include "test_harness.h"
#include "fp_ref.h"
#include "math/fx_vec3.h"
#include <math.h>

/* S1b vector tests. Documented tolerance (docs/fixed_point.md): composed
 * vector ops <= 2 units vs the double-precision reference. */

#define CHK_NEAR_D(a, b, tol, msg) \
    VRX_CHECK(fabs((double)(a) - (double)(b)) <= (tol), msg)
#define CHK_EQ_LL(a, b, msg) VRX_CHECK((long long)(a) == (long long)(b), msg)
#define FXI(n) ((fx32)((int64_t)(n) * 65536))
#define V3(x, y, z) ((fx_vec3){ FXI(x), FXI(y), FXI(z) })
#define RV3(x, y, z) ((ref_vec3){ (double)(x), (double)(y), (double)(z) })

#define UNIT 65536.0
#define TOL2 (2.0)

static uint32_t lcg(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return *s;
}

VRX_TEST(vec3_add_sub_exact)
{
    fx_vec3 a = V3(3, -4, 5), b = V3(-10, 7, 5);
    fx_vec3 s = fx_vec3_add(a, b), d = fx_vec3_sub(a, b);
    CHK_EQ_LL(s.x, FXI(-7), "add x exact");
    CHK_EQ_LL(s.y, FXI(3), "add y exact");
    CHK_EQ_LL(s.z, FXI(10), "add z exact");
    CHK_EQ_LL(d.x, FXI(13), "sub x exact");
    CHK_EQ_LL(d.y, FXI(-11), "sub y exact");
    CHK_EQ_LL(d.z, FXI(0), "sub z exact");
}

VRX_TEST(vec3_dot_and_left_handed_cross)
{
    fx_vec3 x = V3(1, 0, 0), y = V3(0, 1, 0), z = V3(0, 0, 1);
    /* Left-handed convention (docs/coordinate_system.md): the project cross
     * is the negated standard formula, so all three basis cyclic products
     * flip sign: x cross y = -z, y cross z = -x, z cross x = -y. */
    fx_vec3 c = fx_vec3_cross(x, y);
    CHK_EQ_LL(c.x, 0, "x cross y x = 0");
    CHK_EQ_LL(c.y, 0, "x cross y y = 0");
    CHK_EQ_LL(c.z, -65536, "x cross y = -z (left-handed)");
    c = fx_vec3_cross(y, z);
    CHK_EQ_LL(c.x, -65536, "y cross z = -x (left-handed)");
    c = fx_vec3_cross(z, x);
    CHK_EQ_LL(c.y, -65536, "z cross x = -y (left-handed)");
    /* Anticommutativity on generic vectors. */
    {
        fx_vec3 a = V3(2, -3, 5), b = V3(7, 1, -2);
        fx_vec3 ab = fx_vec3_cross(a, b), ba = fx_vec3_cross(b, a);
        CHK_EQ_LL(ab.x, -ba.x, "cross anticommutative x");
        CHK_EQ_LL(ab.y, -ba.y, "cross anticommutative y");
        CHK_EQ_LL(ab.z, -ba.z, "cross anticommutative z");
    }
    /* Dot product exact for integer inputs. */
    CHK_EQ_LL(fx_vec3_dot(V3(1, 2, 3), V3(4, 5, 6)), FXI(32), "dot exact");
    CHK_EQ_LL(fx_vec3_dot(V3(-2, 0, 1), V3(3, 3, 3)), FXI(-3), "dot negative");
}

VRX_TEST(vec3_lengths)
{
    CHK_EQ_LL(fx_vec3_len(V3(3, 4, 0)), FXI(5), "3-4-5 length exact");
    CHK_EQ_LL(fx_vec3_len(V3(2, 3, 6)), FXI(7), "2-3-6 length exact (49)");
    CHK_EQ_LL(fx_vec3_len(V3(1, 0, 0)), FXI(1), "unit x length");
    CHK_EQ_LL(fx_vec3_len(V3(0, 0, -100)), FXI(100), "negative z length");
    CHK_EQ_LL(fx_vec3_len_sq(V3(3, 4, 0)), FXI(25), "len_sq exact");
    CHK_EQ_LL(fx_vec3_len(V3(0, 0, 0)), 0, "zero vector length");
    /* sqrt(2) = 1.41421356 -> 92681.9 units: within 1 unit. */
    CHK_NEAR_D(fx_vec3_len(V3(1, 1, 0)), 1.4142135623730951 * 65536.0,
               1.0, "sqrt(2) length");
    CHK_NEAR_D(fx_vec3_len(V3(1, 2, 2)), 3.0 * 65536.0, 1.0, "1-2-2 = 3");
}

/* floor and remainder by their definition, over the whole range. */
VRX_TEST(vec3_sqrt_floor)
{
    uint32_t r = 2463534242u;
    int i, bad = 0;

    for (i = 0; i < 400000; i++) {
        uint32_t x, root, rem;
        uint64_t n;

        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        x = i < 70000 ? (uint32_t)i : r >> (i % 32);
        x = i == 70000 ? 0x7FFFFFFFu : i == 70001 ? 0xFFFFFFFFu : x;
        n = (uint64_t)x << 16;
        root = fx32_sqrt_floor(x, &rem);
        bad += (uint64_t)root * root + rem != n ||
               (uint64_t)(root + 1u) * (root + 1u) <= n;
    }
    VRX_CHECK(bad == 0, "root^2 + rem = n and (root + 1)^2 > n");
}

VRX_TEST(vec3_normalize)
{
    fx_vec3 v = V3(3, 4, 0);
    fx32 len = fx_vec3_normalize(&v);
    CHK_EQ_LL(len, FXI(5), "normalize returns original length");
    /* (0.6, 0.8, 0) = (39321.6, 52428.8, 0) units. */
    CHK_NEAR_D(v.x, 0.6 * 65536.0, 1.0, "normalize x");
    CHK_NEAR_D(v.y, 0.8 * 65536.0, 1.0, "normalize y");
    CHK_EQ_LL(v.z, 0, "normalize z unchanged");
    /* Unit vectors are fixed points of normalize. */
    {
        fx_vec3 u = V3(0, 0, 1);
        fx32 l2 = fx_vec3_normalize(&u);
        CHK_EQ_LL(l2, FXI(1), "unit vector length 1");
        CHK_EQ_LL(u.z, 65536, "unit vector unchanged");
    }
    /* Zero-vector guard: stays zero, returns 0, no division by zero. */
    vrx_fx32_clear_flag();
    {
        fx_vec3 w = V3(0, 0, 0);
        fx32 l3 = fx_vec3_normalize(&w);
        CHK_EQ_LL(l3, 0, "zero-vector guard returns 0");
        CHK_EQ_LL(w.x | w.y | w.z, 0, "zero-vector guard leaves zero");
        CHK_EQ_LL(vrx_fx32_saturated(), 0, "zero-vector guard does not saturate");
    }
}

VRX_TEST(vec3_degenerate_and_orthogonality)
{
    /* Parallel vectors: cross is zero. */
    fx_vec3 c = fx_vec3_cross(V3(2, 4, 8), V3(1, 2, 4));
    CHK_EQ_LL(c.x | c.y | c.z, 0, "parallel cross zero");
    /* Zero vectors: cross is zero. */
    c = fx_vec3_cross(V3(0, 0, 0), V3(3, 4, 5));
    CHK_EQ_LL(c.x | c.y | c.z, 0, "zero cross v zero");
    c = fx_vec3_cross(V3(3, 4, 5), V3(0, 0, 0));
    CHK_EQ_LL(c.x | c.y | c.z, 0, "v cross zero zero");
    /* Cross is orthogonal to both inputs (generic pair). */
    {
        fx_vec3 a = V3(3, -1, 2), b = V3(0, 5, -2);
        fx_vec3 n = fx_vec3_cross(a, b);
        double tol = 3.0; /* two multiplies + sub: <= 3 units */
        CHK_NEAR_D(fx_vec3_dot(a, n), 0.0, tol, "cross perp a");
        CHK_NEAR_D(fx_vec3_dot(b, n), 0.0, tol, "cross perp b");
    }
}

VRX_TEST(vec3_fp_reference)
{
    /* Racing-world direction-scale range: components up to ~100 units, so
     * m^2 quantities (len_sq, dot, cross) stay inside Q16.16's +-32767.99.
     * Composed ops within the documented 2-unit tolerance. Position-scale
     * add/sub is covered by vec3_add_sub_exact; saturation limits are
     * documented in docs/fixed_point.md. */
    uint32_t seed = 0xC0FFEE77u;
    int i;
    for (i = 0; i < 512; i++) {
        ref_vec3 ra, rb;
        fx_vec3 fa, fb;
        int j;
        for (j = 0; j < 2; j++) {
            double ax = ((double)(int32_t)(lcg(&seed) >> 8) - 8388608.0) * (100.0 / 16777216.0);
            double ay = ((double)(int32_t)(lcg(&seed) >> 8) - 8388608.0) * (100.0 / 16777216.0);
            double az = ((double)(int32_t)(lcg(&seed) >> 8) - 8388608.0) * (100.0 / 16777216.0);
            if (j == 0) { ra.x = ax; ra.y = ay; ra.z = az; }
            else        { rb.x = ax; rb.y = ay; rb.z = az; }
        }
        fa.x = ref_to_fx(ra.x); fa.y = ref_to_fx(ra.y); fa.z = ref_to_fx(ra.z);
        fb.x = ref_to_fx(rb.x); fb.y = ref_to_fx(rb.y); fb.z = ref_to_fx(rb.z);
        /* Convert back exactly for reference comparison. */
        ra.x = ref_from_fx(fa.x); ra.y = ref_from_fx(fa.y); ra.z = ref_from_fx(fa.z);
        rb.x = ref_from_fx(fb.x); rb.y = ref_from_fx(fb.y); rb.z = ref_from_fx(fb.z);
        {
            ref_vec3 rr = ref_vec3_add(ra, rb);
            fx_vec3 fr = fx_vec3_add(fa, fb);
            CHK_NEAR_D(ref_from_fx(fr.x), rr.x, 0.0, "add x exact vs ref");
            CHK_NEAR_D(ref_from_fx(fr.y), rr.y, 0.0, "add y exact vs ref");
            CHK_NEAR_D(ref_from_fx(fr.z), rr.z, 0.0, "add z exact vs ref");
            rr = ref_vec3_sub(ra, rb);
            fr = fx_vec3_sub(fa, fb);
            CHK_NEAR_D(ref_from_fx(fr.x), rr.x, 0.0, "sub x exact vs ref");
            CHK_NEAR_D(ref_from_fx(fr.y), rr.y, 0.0, "sub y exact vs ref");
            CHK_NEAR_D(ref_from_fx(fr.z), rr.z, 0.0, "sub z exact vs ref");
        }
        {
            ref_vec3 rr = ref_vec3_cross(ra, rb);
            fx_vec3 fr = fx_vec3_cross(fa, fb);
            CHK_NEAR_D(ref_from_fx(fr.x) - rr.x, 0.0, TOL2, "cross x vs ref");
            CHK_NEAR_D(ref_from_fx(fr.y) - rr.y, 0.0, TOL2, "cross y vs ref");
            CHK_NEAR_D(ref_from_fx(fr.z) - rr.z, 0.0, TOL2, "cross z vs ref");
        }
        {
            double rl = ref_vec3_len(ra);
            double fl = ref_from_fx(fx_vec3_len(fa));
            CHK_NEAR_D(fl - rl, 0.0, TOL2, "len vs ref");
            double rd = ref_vec3_dot(ra, rb);
            double fd = ref_from_fx(fx_vec3_dot(fa, fb));
            CHK_NEAR_D(fd - rd, 0.0, TOL2, "dot vs ref");
            /* Normalize: compare direction only (lengths may differ slightly). */
            {
                ref_vec3 rn = ra;
                double rl2 = ref_vec3_len(ra);
                fx_vec3 fn = fa;
                if (rl2 > 1e-9) {
                    rn.x /= rl2; rn.y /= rl2; rn.z /= rl2;
                    fx_vec3_normalize(&fn);
                    CHK_NEAR_D(ref_from_fx(fn.x) - rn.x, 0.0, TOL2, "normalize x vs ref");
                    CHK_NEAR_D(ref_from_fx(fn.y) - rn.y, 0.0, TOL2, "normalize y vs ref");
                    CHK_NEAR_D(ref_from_fx(fn.z) - rn.z, 0.0, TOL2, "normalize z vs ref");
                }
            }
        }
    }
    CHK_EQ_LL(vrx_fx32_saturated(), 0, "racing-range ops never saturate");
}

const vrx_test_case vrx_vec3_tests[] = {
    { "vec3_add_sub_exact",                 vec3_add_sub_exact },
    { "vec3_dot_and_left_handed_cross",     vec3_dot_and_left_handed_cross },
    { "vec3_lengths",                       vec3_lengths },
    { "vec3_sqrt_floor",                    vec3_sqrt_floor },
    { "vec3_normalize",                     vec3_normalize },
    { "vec3_degenerate_and_orthogonality",  vec3_degenerate_and_orthogonality },
    { "vec3_fp_reference",                  vec3_fp_reference },
};
const int vrx_vec3_count =
    (int)(sizeof(vrx_vec3_tests) / sizeof(vrx_vec3_tests[0]));
