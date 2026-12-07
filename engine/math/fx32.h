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
fx32 fx32_add(fx32 a, fx32 b);
fx32 fx32_sub(fx32 a, fx32 b);
fx32 fx32_mul(fx32 a, fx32 b);
fx32 fx32_div(fx32 a, fx32 b);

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

#endif /* VRX_MATH_FX32_H */
