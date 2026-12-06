#include "test_harness.h"
#include "math/fx32.h"
#include <math.h>

/* S1a fixed-point tests. Tolerances are the ones documented in
 * docs/fixed_point.md: individual ops <= 0.5 unit rounding error. */

#define UNIT (1.0f / 65536.0f)
#define TOL_05 (0.5f * UNIT + 1e-7f)
#define TEST_PI 3.14159265358979323846f

VRX_TEST(conversions_roundtrip_float)
{
    const float vals[] = { 0.0f, 1.0f, -1.0f, 0.5f, -0.5f, 0.25f,
                           150.0f, -2000.25f, 32767.0f, -32768.0f,
                           TEST_PI, 2.5f, -150.0f, 0.0001f };
    size_t i;
    for (i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) {
        float back = fx32_to_float(fx32_from_float(vals[i]));
        float err = fabsf(back - vals[i]);
        /* round-to-nearest => at most 0.5 unit; allow 1 unit margin */
        VRX_CHECK(err <= UNIT + 1e-7f, "round-trip within 1/65536");
    }
    vrx_fx32_clear_flag();
    VRX_CHECK(!vrx_fx32_saturated(), "no spurious saturation");
}

VRX_TEST(conversions_roundtrip_int)
{
    const int vals[] = { 0, 1, -1, 32767, -32768, 12345, -12345 };
    size_t i;
    for (i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) {
        fx32 x = fx32_from_int(vals[i]);
        VRX_CHECK((x & 0xFFFF) == 0, "int conversion low bits zero");
        VRX_CHECK(fx32_to_float(x) == (float)vals[i], "int round-trip exact");
    }
    /* out-of-range saturates */
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_from_int(32768) == VRX_INT32_MAX_FX, "from_int saturates high");
    VRX_CHECK(vrx_fx32_saturated(), "from_int sets flag");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_from_int(-32769) == VRX_INT32_MIN_FX, "from_int saturates low");
}

VRX_TEST(conversions_boundaries)
{
    vrx_fx32_clear_flag();
    /* 32768.0 is out of Q16.16 range: saturates. */
    VRX_CHECK(fx32_from_float(32768.0f) == VRX_INT32_MAX_FX, "32768 saturates");
    VRX_CHECK(vrx_fx32_saturated(), "32768 sets flag");
    vrx_fx32_clear_flag();
    /* Largest float below 32768 (float granularity near 2^15 is 1/256).
     * Rounds to the last representable unit, no saturation. */
    VRX_CHECK(fx32_from_float(32767.99609375f) == (fx32)2147483392,
              "32767.996 rounds to top unit, no wrap");
    VRX_CHECK(!vrx_fx32_saturated(), "in-range float does not set flag");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_from_float(-32768.0f) == VRX_INT32_MIN_FX, "-32768 exact min");
    VRX_CHECK(!vrx_fx32_saturated(), "-32768 does not set flag");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_from_float(-32768.5f) == VRX_INT32_MIN_FX, "-32768.5 saturates");
}

VRX_TEST(add_sub_basic)
{
    VRX_CHECK(fx32_add(VRX_ONE, VRX_ONE) == 2 * VRX_ONE, "1 + 1 = 2");
    VRX_CHECK(fx32_sub(VRX_ONE, VRX_ONE) == VRX_ZERO, "1 - 1 = 0");
    VRX_CHECK(fx32_add(VRX_HALF, VRX_HALF) == VRX_ONE, "0.5 + 0.5 = 1");
    VRX_CHECK(fx32_sub(VRX_ZERO, VRX_ONE) == -VRX_ONE, "0 - 1 = -1");
    VRX_CHECK(fabsf(fx32_to_float(fx32_add(fx32_from_float(0.1f),
                                           fx32_from_float(0.2f))) - 0.3f)
                  <= TOL_05,
              "0.1 + 0.2 within 0.5 unit of 0.3");
}

VRX_TEST(add_sub_overflow_boundaries)
{
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_add(VRX_INT32_MAX_FX, 1) == VRX_INT32_MAX_FX,
              "INT32_MAX + 1 saturates");
    VRX_CHECK(vrx_fx32_saturated(), "add overflow sets flag");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_add(VRX_INT32_MIN_FX, -1) == VRX_INT32_MIN_FX,
              "INT32_MIN - 1 saturates");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_sub(VRX_INT32_MIN_FX, VRX_ONE) == VRX_INT32_MIN_FX,
              "sub underflow saturates");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_sub(VRX_INT32_MAX_FX, -VRX_ONE) == VRX_INT32_MAX_FX,
              "sub overflow saturates");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_add(VRX_INT32_MAX_FX, VRX_INT32_MIN_FX) == -1,
              "MAX + MIN = -1 exact, no flag");
    VRX_CHECK(!vrx_fx32_saturated(), "no flag for in-range result");
}

VRX_TEST(mul_precision_and_signs)
{
    VRX_CHECK(fx32_mul(VRX_ONE, VRX_ONE) == VRX_ONE, "1 * 1 = 1");
    VRX_CHECK(fx32_mul(VRX_ONE, fx32_from_int(-3)) == fx32_from_int(-3), "1 * -3");
    VRX_CHECK(fx32_mul(fx32_from_int(-3), fx32_from_int(-7)) == fx32_from_int(21),
              "negative * negative");
    VRX_CHECK(fx32_mul(fx32_from_int(3), fx32_from_int(-7)) == fx32_from_int(-21),
              "positive * negative");

    /* speed x dt over racing range: 150 m/s * 1/60 s = 2.5 m.
     * dt as fx32 is 1092 units (1/60 rounds), so compare against the FP
     * reference of the same fx32 inputs, tolerance 0.5 unit. */
    {
        fx32 speed = fx32_from_float(150.0f);
        fx32 dt = fx32_div(VRX_ONE, fx32_from_int(60));
        fx32 dist = fx32_mul(speed, dt);
        float ref = fx32_to_float(speed) * fx32_to_float(dt);
        VRX_CHECK(fabsf(fx32_to_float(dist) - ref) <= TOL_05,
                  "150 m/s * dt within 0.5 unit of FP reference");
        VRX_CHECK(fabsf(fx32_to_float(dist) - 2.5f) < 1e-3f,
                  "150 m/s * (1/60) ~ 2.5 m");
    }

    /* force x time impulse: 5000 N * 0.25 s = 1250 (unitless impulse units) */
    VRX_CHECK(fx32_mul(fx32_from_int(5000), fx32_from_float(0.25f)) ==
              fx32_from_int(1250), "5000 * 0.25 = 1250 exact");
}

VRX_TEST(mul_saturation_extremes)
{
    vrx_fx32_clear_flag();
    /* 300 * 300 = 90000 > 32768 => saturates, no wrap. */
    VRX_CHECK(fx32_mul(fx32_from_int(300), fx32_from_int(300)) == VRX_INT32_MAX_FX,
              "300 * 300 saturates high");
    VRX_CHECK(vrx_fx32_saturated(), "mul saturation sets flag");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_mul(fx32_from_int(300), fx32_from_int(-300)) == VRX_INT32_MIN_FX,
              "300 * -300 saturates low");
    vrx_fx32_clear_flag();
    /* -32768.0 * -1.0 = +32768.0: out of range, must saturate (the int32
     * product MIN * -1 wraps in two's complement; 64-bit path must not). */
    VRX_CHECK(fx32_mul(VRX_INT32_MIN_FX, -VRX_ONE) == VRX_INT32_MAX_FX,
              "(-32768.0) * (-1.0) saturates (no wrap)");
    /* 1 unit * 1 unit = 1/65536 -> rounds to 0 (subunit product). */
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_mul(1, 1) == 0, "subunit product rounds to zero");
    VRX_CHECK(!vrx_fx32_saturated(), "subunit product does not set flag");
}

VRX_TEST(div_rounding)
{
    fx32 third = fx32_div(VRX_ONE, fx32_from_int(3));
    float ref = 1.0f / 3.0f;
    VRX_CHECK(fabsf(fx32_to_float(third) - ref) <= TOL_05,
              "1/3 within 0.5 unit of FP reference");
    VRX_CHECK(fx32_mul(third, fx32_from_int(3)) == VRX_ONE ||
              fx32_mul(third, fx32_from_int(3)) == VRX_ONE - 1,
              "(1/3) * 3 is 1 or 1 unit below");

    /* -1/3 rounds away from zero: check sign and magnitude. */
    VRX_CHECK(fx32_div(-VRX_ONE, fx32_from_int(3)) == -third,
              "negation symmetry");

    /* large / small */
    VRX_CHECK(fx32_div(fx32_from_int(30000), VRX_ONE) == fx32_from_int(30000),
              "30000 / 1.0 exact");
    /* small / large */
    VRX_CHECK(fx32_div(1, VRX_ONE) == 1, "1 unit / 1.0 = 1 unit");
    VRX_CHECK(fabsf(fx32_to_float(fx32_div(VRX_ONE, fx32_from_int(1000)))
                    - 0.001f) <= TOL_05,
              "1 / 1000 within 0.5 unit");
}

VRX_TEST(div_zero_and_extremes)
{
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_div(VRX_ONE, 0) == VRX_INT32_MAX_FX, "positive / 0 saturates high");
    VRX_CHECK(vrx_fx32_saturated(), "div-by-zero sets flag");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_div(-VRX_ONE, 0) == VRX_INT32_MIN_FX, "negative / 0 saturates low");
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_div(0, 0) == VRX_INT32_MAX_FX, "0 / 0 saturates high (numerator sign)");

    /* INT32_MIN / -1 overflows: saturates rather than wrapping to MIN. */
    vrx_fx32_clear_flag();
    VRX_CHECK(fx32_div(VRX_INT32_MIN_FX, -1) == VRX_INT32_MAX_FX,
              "MIN / -1 saturates");

    /* exact division (operands must fit fx32_from_int's +-32767 range) */
    VRX_CHECK(fx32_div(fx32_from_int(30000), fx32_from_int(3)) ==
              fx32_from_int(10000), "30000 / 3 = 10000 exact");
}

VRX_TEST(fp_reference_comparison)
{
    /* Documented error budget (docs/fixed_point.md): single ops <= 0.5 unit.
     * Sweep the racing ranges against a float reference. */
    int i;
    for (i = 0; i < 1000; i++) {
        float v = 0.01f * (float)i;              /* 0 .. 10 m/s */
        fx32 vfx = fx32_from_float(v);
        fx32 dtfx = fx32_div(VRX_ONE, fx32_from_int(60)); /* same inputs both sides */
        fx32 dv = fx32_mul(vfx, dtfx);
        float ref = fx32_to_float(vfx) * fx32_to_float(dtfx);
        VRX_CHECK(fabsf(fx32_to_float(dv) - ref) <= TOL_05,
                  "v*dt sweep within 0.5 unit of FP reference");
        if (vrx_failures > 0)
            break;
    }
    vrx_fx32_clear_flag();
}

VRX_TEST(sticky_flag_lifecycle)
{
    vrx_fx32_clear_flag();
    VRX_CHECK(!vrx_fx32_saturated(), "flag starts clear");
    (void)fx32_add(VRX_INT32_MAX_FX, VRX_ONE);
    VRX_CHECK(vrx_fx32_saturated(), "flag set by overflow");
    (void)fx32_add(VRX_ONE, VRX_ONE); /* in-range op does not clear it */
    VRX_CHECK(vrx_fx32_saturated(), "flag is sticky");
    vrx_fx32_clear_flag();
    VRX_CHECK(!vrx_fx32_saturated(), "manual clear works");
}

const vrx_test_case vrx_fixed_tests[] = {
    { "conversions_roundtrip_float",       conversions_roundtrip_float },
    { "conversions_roundtrip_int",         conversions_roundtrip_int },
    { "conversions_boundaries",            conversions_boundaries },
    { "add_sub_basic",                     add_sub_basic },
    { "add_sub_overflow_boundaries",       add_sub_overflow_boundaries },
    { "mul_precision_and_signs",           mul_precision_and_signs },
    { "mul_saturation_extremes",           mul_saturation_extremes },
    { "div_rounding",                      div_rounding },
    { "div_zero_and_extremes",             div_zero_and_extremes },
    { "fp_reference_comparison",           fp_reference_comparison },
    { "sticky_flag_lifecycle",             sticky_flag_lifecycle },
};
const int vrx_fixed_count =
    (int)(sizeof(vrx_fixed_tests) / sizeof(vrx_fixed_tests[0]));
