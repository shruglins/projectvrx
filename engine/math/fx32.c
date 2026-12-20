#include "fx32.h"

#include <stdlib.h>

/* Internal: flag handling + debug trap. */
static int vrx_fx32_flag = 0;

#if VRX_FP_CHECK_OVERFLOW
static void vrx_fx32_trap(const char *what)
{
    vrx_fx32_flag = 1;
    abort(); /* debug builds: trap at the exact offending operation */
    (void)what;
}
#define VRX_FP_TRAP() vrx_fx32_trap(__func__)
#else
#define VRX_FP_TRAP() ((void)0)
#endif

static fx32 vrx_fx32_report(fx32 v)
{
    vrx_fx32_flag = 1;
    return v;
}

fx32 fx32_from_int(int32_t i)
{
    /* Range-check: |i| <= 32767 fits; larger saturates. */
    if (i > 32767 || i < -32768)
        return vrx_fx32_report(i > 0 ? VRX_INT32_MAX_FX : VRX_INT32_MIN_FX);
    return (fx32)((int64_t)i * 65536);
}

fx32 fx32_from_float(float f)
{
    double d = (double)f * 65536.0;
    /* Saturate only when the rounded result would leave int32 range; the
     * exact endpoints (+-2^31 boundary) stay representable and unflagged. */
    if (d >= 2147483647.5)
        return vrx_fx32_report(VRX_INT32_MAX_FX);
    if (d <= -2147483648.5)
        return vrx_fx32_report(VRX_INT32_MIN_FX);
    {
        double r = (d >= 0.0) ? (d + 0.5) : (d - 0.5); /* half away from 0 */
        /* r is now in (-2^31, 2^31): truncating cast is in range. */
        return (fx32)r;
    }
}

float fx32_to_float(fx32 x)
{
    return (float)((double)x / 65536.0);
}

fx32 fx32_clamp_int64(int64_t v)
{
    if (v > (int64_t)VRX_INT32_MAX_FX)
        return vrx_fx32_report(VRX_INT32_MAX_FX);
    if (v < (int64_t)VRX_INT32_MIN_FX)
        return vrx_fx32_report(VRX_INT32_MIN_FX);
    return (fx32)v;
}

fx32 fx32_add_ref(fx32 a, fx32 b)
{
    int64_t s = (int64_t)a + (int64_t)b;
    if (s > (int64_t)VRX_INT32_MAX_FX || s < (int64_t)VRX_INT32_MIN_FX) {
        VRX_FP_TRAP();
        return vrx_fx32_report(s > 0 ? VRX_INT32_MAX_FX : VRX_INT32_MIN_FX);
    }
    return (fx32)s;
}

fx32 fx32_sub_ref(fx32 a, fx32 b)
{
    int64_t s = (int64_t)a - (int64_t)b;
    if (s > (int64_t)VRX_INT32_MAX_FX || s < (int64_t)VRX_INT32_MIN_FX) {
        VRX_FP_TRAP();
        return vrx_fx32_report(s > 0 ? VRX_INT32_MAX_FX : VRX_INT32_MIN_FX);
    }
    return (fx32)s;
}

fx32 fx32_mul_ref(fx32 a, fx32 b)
{
    int64_t p = (int64_t)a * (int64_t)b;
    int64_t r;
    int64_t half = 0x8000;

    if (p >= 0)
        r = (p + half) >> 16;
    else
        r = -(((-p) + half) >> 16);

    if (r > (int64_t)VRX_INT32_MAX_FX || r < (int64_t)VRX_INT32_MIN_FX) {
        VRX_FP_TRAP();
        return vrx_fx32_report(r > 0 ? VRX_INT32_MAX_FX : VRX_INT32_MIN_FX);
    }
    return (fx32)r;
}

fx32 fx32_div_ref(fx32 a, fx32 b)
{
    int64_t n, d, q, rem, den;

    if (b == 0) {
        VRX_FP_TRAP();
        return vrx_fx32_report(a < 0 ? VRX_INT32_MIN_FX : VRX_INT32_MAX_FX);
    }

    n = (int64_t)a * 65536;
    d = b;
    q = n / d;
    rem = n - q * d; /* truncating division: |rem| < |d| */
    den = (d < 0) ? -d : d;
    if (2 * (rem < 0 ? -rem : rem) >= den) {
        /* round half away from zero */
        if ((rem < 0) == (d < 0))
            q += 1;
        else
            q -= 1;
    }

    if (q > (int64_t)VRX_INT32_MAX_FX || q < (int64_t)VRX_INT32_MIN_FX) {
        VRX_FP_TRAP();
        return vrx_fx32_report(q > 0 ? VRX_INT32_MAX_FX : VRX_INT32_MIN_FX);
    }
    return (fx32)q;
}

fx32 fx32_from_q32(int64_t q32)
{
    int64_t r;

    if (q32 >= 0)
        r = (q32 + 0x8000) >> 16;
    else
        r = -(((-q32) + 0x8000) >> 16);

    if (r > (int64_t)VRX_INT32_MAX_FX || r < (int64_t)VRX_INT32_MIN_FX) {
        VRX_FP_TRAP();
        return vrx_fx32_report(r > 0 ? VRX_INT32_MAX_FX : VRX_INT32_MIN_FX);
    }
    return (fx32)r;
}

/* Saturating int64 addition. Signed overflow is detected with unsigned
 * wrap-around arithmetic (always well-defined), so no overflowing signed
 * op is ever performed; on overflow both operands share a sign and the
 * clamped extreme carries the sign of the true sum. INT64_MIN/MAX cannot
 * be true partial sums p0+p1 of Q32.32 products (|p0+p1| <= 2*(2^31-1)^2
 * < INT64_MAX), which keeps the sentinels unambiguous. */
static int64_t vrx_i64_sat_add(int64_t x, int64_t y)
{
    uint64_t ux = (uint64_t)x;
    uint64_t uy = (uint64_t)y;
    uint64_t ur = ux + uy; /* wraps mod 2^64: always defined */

    if (((ux ^ ur) & (uy ^ ur)) >> 63)
        return x < 0 ? INT64_MIN : INT64_MAX;
    return (int64_t)ur;
}

fx32 fx32_from_q64_sum3(int64_t p0, int64_t p1, int64_t p2)
{
    int64_t s = vrx_i64_sat_add(p0, p1);
    int neg;

    if (s == INT64_MIN || s == INT64_MAX) {
        neg = (s == INT64_MIN); /* p0 + p1 left int64 range */
    } else {
        int64_t s2 = vrx_i64_sat_add(s, p2);
        if (s2 == INT64_MIN || s2 == INT64_MAX) {
            neg = (s2 == INT64_MIN); /* s + p2 left int64 range */
        } else if (s2 >= ((int64_t)1 << 48) || s2 <= -((int64_t)1 << 48)) {
            neg = (s2 < 0); /* far outside Q16.16; skip fx32_from_q32 */
        } else {
            return fx32_from_q32(s2); /* single rounding, in range */
        }
    }
    /* True sum is now >= 2^48 in magnitude (>= 2^62 whenever an
     * intermediate left int64 range): not representable in Q16.16, so
     * saturate through the same reporting path as the other ops. */
    VRX_FP_TRAP();
    return vrx_fx32_report(neg ? VRX_INT32_MIN_FX : VRX_INT32_MAX_FX);
}

int vrx_fx32_saturated(void)
{
    return vrx_fx32_flag;
}

void vrx_fx32_clear_flag(void)
{
    vrx_fx32_flag = 0;
}
