#ifndef VRX_MATH_FX32_H
#define VRX_MATH_FX32_H

/* Q16.16 fixed-point core (spec section 6; conventions in docs/fixed_point.md).
 *
 * All arithmetic saturates to INT32_MIN/MAX on overflow and sets a sticky
 * flag (vrx_fx32_saturated()). Define VRX_FP_CHECK_OVERFLOW=1 to make any
 * saturating operation (or division by zero) abort() instead - use for
 * debug/CI builds. Rounding is round-to-nearest, ties away from zero. */

#include <stdint.h>

/* VRX_FP_CHECK_OVERFLOW may be supplied by the build system; default off. */
#ifndef VRX_FP_CHECK_OVERFLOW
#define VRX_FP_CHECK_OVERFLOW 0
#endif

typedef int32_t fx32;

#define VRX_INT32_MAX_FX ((fx32)0x7FFFFFFF)
#define VRX_INT32_MIN_FX ((fx32)0x80000000)

/* Value constants, rounded to nearest Q16.16 unit. */
#define VRX_ZERO      ((fx32)0)
#define VRX_ONE       ((fx32)65536)
#define VRX_HALF      ((fx32)32768)
#define VRX_PI        ((fx32)205887)   /* round(pi * 65536) = 205887.43... */
#define VRX_PI_DIV_2  ((fx32)102944)   /* round(pi/2 * 65536) = 102943.71... */
#define VRX_2PI       ((fx32)411775)   /* round(2pi * 65536) = 411774.87... */
#define VRX_E         ((fx32)178145)   /* round(e * 65536) = 178145.16... */

/* Angle storage per docs/coordinate_system.md: 16-bit wrapping turn units. */
typedef uint16_t fx_turn;
#define VRX_TURN_UNITS ((fx_turn)65536u) /* one full turn */

/* Conversions (round-to-nearest, ties away from zero). */
fx32 fx32_from_int(int32_t i);
fx32 fx32_from_float(float f);
float fx32_to_float(fx32 x);

/* Safe arithmetic. All saturate on overflow and set the sticky flag.
 * fx32_div with divisor 0 returns the saturated extreme with the sign of
 * the numerator and sets the sticky flag. */
static inline fx32 fx32_add(fx32 a, fx32 b);
static inline fx32 fx32_sub(fx32 a, fx32 b);
static inline fx32 fx32_mul(fx32 a, fx32 b);
static inline fx32 fx32_div(fx32 a, fx32 b);

/* Reference versions (fx32.c): the definition of the results, flag and trap
 * included. The inline versions below handle the in-range case and hand
 * everything else to these (S4-2, D-S4-4/D-S4-13). */
fx32 fx32_add_ref(fx32 a, fx32 b);
fx32 fx32_sub_ref(fx32 a, fx32 b);
fx32 fx32_mul_ref(fx32 a, fx32 b);
fx32 fx32_div_ref(fx32 a, fx32 b);

/* Saturating clamp helper (also sets the sticky flag on clamping). */
fx32 fx32_clamp_int64(int64_t v);

/* Convert a wide Q32.32-scale product (int64 intermediates used by the S1b
 * vector/matrix code) to Q16.16 with round-to-nearest; saturates, sets the
 * sticky flag and traps in VRX_FP_CHECK_OVERFLOW builds like the other ops.
 * Precondition: |q32| <= INT64_MAX - 2^15, so the rounding bias cannot
 * overflow. Cross-product differences satisfy this; three-product
 * accumulations (dot, mat3 mul/xform) must go through fx32_from_q64_sum3,
 * whose partial sums can leave int64 range for extreme components. */
fx32 fx32_from_q32(int64_t q32);

/* S1b extension: convert the sum of three Q32.32 products to Q16.16 with a
 * single round-to-nearest. Each product fits int64 (|p| <= (2^31-1)^2),
 * but their sum can leave int64 range for extreme components; the true sum
 * is then far outside Q16.16 range, so the result saturates, sets the
 * sticky flag and traps in VRX_FP_CHECK_OVERFLOW builds, like the other
 * ops. */
fx32 fx32_from_q64_sum3(int64_t p0, int64_t p1, int64_t p2);

/* Sticky overflow/flag access. */
int vrx_fx32_saturated(void);
void vrx_fx32_clear_flag(void);

/* ---- Inline versions (GCC/clang) -------------------------------------
 *
 * Arithmetic hook: a platform with a hardware divider and a multiply-and-add
 * instruction names a header in VRX_FX32_DIV_HEADER that defines the four
 * functions below, with the same contracts. */
#ifdef VRX_FX32_DIV_HEADER
#include VRX_FX32_DIV_HEADER
#else
/* (n * 65536) / d, truncated toward zero, with the remainder in *rem. Only
 * called with d != 0 and a quotient that fits int32. */
static inline int32_t vrx_fx32_divide(int32_t n, int32_t d, int32_t *rem)
{
    int64_t wide = (int64_t)n * 65536;
    int32_t q = (int32_t)(wide / d);
    *rem = (int32_t)(wide - (int64_t)q * d);
    return q;
}

/* The same quotient in two steps, for a divider that works beside the CPU:
 * start it, do something else, then ask for the result. No other division in
 * between. `started` is what vrx_fx32_divide_start returned. */
static inline int32_t vrx_fx32_divide_start(int32_t n, int32_t d)
{
    return (int32_t)((int64_t)n * 65536 / d);
}

static inline int32_t vrx_fx32_divide_end(int32_t started)
{
    return started;
}

/* Point p through a 3 x 4 matrix, rows one after the other, the fourth number
 * of a row added at the end. Rounds down, no range checks: for positions
 * within a few km and unit axes. */
static inline void vrx_fx32_transform(const fx32 m[12], const fx32 p[3],
                                      fx32 out[3])
{
    int i;

    for (i = 0; i < 3; i++, m += 4) {
        out[i] = (fx32)(((int64_t)m[0] * p[0] + (int64_t)m[1] * p[1] +
                         (int64_t)m[2] * p[2]) >> 16) + m[3];
    }
}
#endif

static inline fx32 fx32_add(fx32 a, fx32 b)
{
    fx32 r;
    if (__builtin_expect(__builtin_add_overflow(a, b, &r), 0))
        return fx32_add_ref(a, b);
    return r;
}

static inline fx32 fx32_sub(fx32 a, fx32 b)
{
    fx32 r;
    if (__builtin_expect(__builtin_sub_overflow(a, b, &r), 0))
        return fx32_sub_ref(a, b);
    return r;
}

static inline fx32 fx32_mul(fx32 a, fx32 b)
{
    int64_t p = (int64_t)a * (int64_t)b;
    int32_t hi;

    p += 0x8000 + (p >> 63); /* ties away from zero for both signs */
    hi = (int32_t)(p >> 32);
    if (__builtin_expect(hi != (int32_t)(int16_t)hi, 0))
        return fx32_mul_ref(a, b);
    return (fx32)(((uint32_t)hi << 16) | ((uint32_t)p >> 16));
}

static inline fx32 fx32_div(fx32 a, fx32 b)
{
    uint32_t ua = a < 0 ? 0u - (uint32_t)a : (uint32_t)a;
    uint32_t ub = b < 0 ? 0u - (uint32_t)b : (uint32_t)b;
    uint32_t ur;
    int32_t q, rem;

    /* Zero, INT32_MIN and quotients outside int32 (also covers b == 0). */
    if (__builtin_expect((ua >> 15) >= ub || ((ua | ub) >> 31) != 0, 0))
        return fx32_div_ref(a, b);
    q = vrx_fx32_divide(a, b, &rem);
    if (__builtin_expect(q == VRX_INT32_MAX_FX || q == -VRX_INT32_MAX_FX, 0))
        return fx32_div_ref(a, b); /* rounding could leave the range */
    ur = rem < 0 ? 0u - (uint32_t)rem : (uint32_t)rem;
    if (ur >= ub - ur) /* 2 * |rem| >= |b|: round half away from zero */
        q += (a ^ b) < 0 ? -1 : 1;
    return q;
}

#endif /* VRX_MATH_FX32_H */
