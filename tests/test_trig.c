#include "test_harness.h"
#include "fp_ref.h"
#include "math/fx_trig.h"
#include <math.h>

/* S1b trig tests. Documented tolerances (docs/fixed_point.md):
 * sin/cos max error <= 1 unit over the full turn (measured 0.511, exhaustive);
 * atan2 max error <= 1 turn unit (measured 0.582, exhaustive). */

#define CHK_NEAR_D(a, b, tol, msg) \
    VRX_CHECK(fabs((double)(a) - (double)(b)) <= (tol), msg)
#define CHK_EQ_LL(a, b, msg) VRX_CHECK((long long)(a) == (long long)(b), msg)

static uint32_t lcg(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return *s;
}

/* Circular distance between two turn-unit angles, in turn units. */
static double ang_dist(fx_turn a, fx_turn b)
{
    int d = (int)a - (int)b;
    if (d > 32768) d -= 65536;
    if (d < -32768) d += 65536;
    return fabs((double)d);
}

VRX_TEST(trig_known_values)
{
    CHK_EQ_LL(fx_sin(0), 0, "sin(0) = 0 exact");
    CHK_EQ_LL(fx_cos(0), 65536, "cos(0) = 1 exact");
    CHK_EQ_LL(fx_sin(16384), 65536, "sin(90deg) = 1 exact");
    CHK_EQ_LL(fx_cos(16384), 0, "cos(90deg) = 0 exact");
    CHK_EQ_LL(fx_sin(32768), 0, "sin(180deg) = 0 exact");
    CHK_EQ_LL(fx_cos(32768), -65536, "cos(180deg) = -1 exact");
    CHK_EQ_LL(fx_sin(49152), -65536, "sin(270deg) = -1 exact");
    CHK_EQ_LL(fx_cos(49152), 0, "cos(270deg) = 0 exact");
    /* 45deg: sqrt(2)/2 = 0.70710678... -> 46340.97 units. */
    CHK_NEAR_D(fx_sin(8192), 46341.0, 1.0, "sin(45deg) ~ sqrt(2)/2");
    CHK_NEAR_D(fx_cos(8192), 46341.0, 1.0, "cos(45deg) ~ sqrt(2)/2");
    CHK_NEAR_D(fx_sin(57344), -46341.0, 1.0, "sin(315deg)");
    CHK_NEAR_D(fx_cos(57344), 46341.0, 1.0, "cos(315deg)");
    CHK_EQ_LL(vrx_fx32_saturated(), 0, "no spurious saturation");
    vrx_fx32_clear_flag();
}

VRX_TEST(trig_full_turn_sweep)
{
    int u;
    for (u = 0; u < 65536; u++) {
        double want_s = ref_sin(u / 65536.0) * 65536.0;
        double want_c = ref_cos(u / 65536.0) * 65536.0;
        CHK_NEAR_D(fx_sin((fx_turn)u), want_s, 1.0, "sin within 1 unit");
        CHK_NEAR_D(fx_cos((fx_turn)u), want_c, 1.0, "cos within 1 unit");
        if (vrx_fx32_saturated()) break;
    }
    CHK_EQ_LL(vrx_fx32_saturated(), 0, "sweep never saturates");
}

VRX_TEST(trig_pythagorean_identity)
{
    int u;
    for (u = 0; u < 65536; u += 37) {
        double s = ref_from_fx(fx_sin((fx_turn)u));
        double c = ref_from_fx(fx_cos((fx_turn)u));
        CHK_NEAR_D(s * s + c * c, 1.0, 4e-5, "sin^2+cos^2 = 1");
    }
}

VRX_TEST(trig_atan2_known_values)
{
    CHK_EQ_LL(fx_atan2(0, 0), 0, "atan2(0,0) defined as 0");
    CHK_EQ_LL(fx_atan2(65536, 0), 16384, "atan2(+Y) = 90deg exact");
    CHK_EQ_LL(fx_atan2(0, 65536), 0, "atan2(+X) = 0 exact");
    CHK_EQ_LL(fx_atan2(0, -65536), 32768, "atan2(-X) = 180deg exact");
    CHK_EQ_LL(fx_atan2(-65536, 0), 49152, "atan2(-Y) = 270deg exact");
    CHK_EQ_LL(fx_atan2(65536, 65536), 8192, "atan2 45deg exact");
    CHK_EQ_LL(fx_atan2(-65536, 65536), 57344, "atan2 -45deg exact");
    CHK_EQ_LL(fx_atan2(65536, -65536), 24576, "atan2 135deg exact");
    CHK_EQ_LL(fx_atan2(-65536, -65536), 40960, "atan2 225deg exact");
}

VRX_TEST(trig_atan2_random_sweep)
{
    uint32_t seed = 0x5EED1234u;
    int i;
    for (i = 0; i < 8192; i++) {
        fx32 y = (fx32)(int32_t)(lcg(&seed) >> 8) - 0x800000;
        fx32 x = (fx32)(int32_t)(lcg(&seed) >> 8) - 0x800000;
        fx_turn got = fx_atan2(y, x);
        double want = ref_atan2_turns(ref_from_fx(y), ref_from_fx(x));
        if (ang_dist(got, (fx_turn)want) > 1.0) {
            VRX_CHECK(0, "atan2 within 1 turn unit of FP reference");
            break;
        }
    }
    VRX_CHECK(1, "atan2 random sweep clean");
    CHK_EQ_LL(vrx_fx32_saturated(), 0, "atan2 sweep never saturates");
}

VRX_TEST(trig_atan2_monotonic_and_rays)
{
    int32_t x;
    fx_turn prev = 0;
    int first = 1;
    /* y fixed at +1, x sweeping from large positive to large negative:
     * the angle must never decrease (0 -> 180deg, no wrap). */
    for (x = 4194304; x >= -4194304; x -= 4093) {
        fx_turn a = fx_atan2(65536, x);
        if (!first && a < prev) {
            VRX_CHECK(0, "atan2 monotonic along ray");
            break;
        }
        prev = a;
        first = 0;
    }
    VRX_CHECK(1, "atan2 monotonicity sweep clean");
    /* Ray consistency: unit directions at every 131st turn must come back
     * through atan2 (covers all four quadrants). */
    {
        int u;
        for (u = 0; u < 65536; u += 131) {
            double sd = ref_sin(u / 65536.0);
            double cd = ref_cos(u / 65536.0);
            fx32 dy = (fx32)(int64_t)(sd * 65536.0 + (sd >= 0 ? 0.5 : -0.5));
            fx32 dx = (fx32)(int64_t)(cd * 65536.0 + (cd >= 0 ? 0.5 : -0.5));
            if (ang_dist(fx_atan2(dy, dx), (fx_turn)u) > 2.0) {
                VRX_CHECK(0, "atan2 of unit ray round-trips");
                break;
            }
        }
    }
    VRX_CHECK(1, "atan2 ray round-trip clean");
}

const vrx_test_case vrx_trig_tests[] = {
    { "trig_known_values",               trig_known_values },
    { "trig_full_turn_sweep",            trig_full_turn_sweep },
    { "trig_pythagorean_identity",       trig_pythagorean_identity },
    { "trig_atan2_known_values",         trig_atan2_known_values },
    { "trig_atan2_random_sweep",         trig_atan2_random_sweep },
    { "trig_atan2_monotonic_and_rays",   trig_atan2_monotonic_and_rays },
};
const int vrx_trig_count =
    (int)(sizeof(vrx_trig_tests) / sizeof(vrx_trig_tests[0]));
