#ifndef VRX_MATH_FX_VEC3_H
#define VRX_MATH_FX_VEC3_H

/* Fixed-point 3D vectors (S1b, spec section 6).
 *
 * Components are Q16.16 (docs/fixed_point.md). Products and sums use wide
 * (64-bit) intermediates via fx32_from_q32 so each operation rounds at most
 * once; all operations saturate like the fx32 core ops and honour the
 * VRX_FP_CHECK_OVERFLOW trap.
 *
 * Intended ranges (docs/fixed_point.md): positions up to +-2000 m, speeds
 * up to 150 m/s. fx_vec3_len_sq saturates for squared lengths near the
 * fx32 limit (~32768 m^2), far beyond racing needs. */

#include "math/fx32.h"

typedef struct {
    fx32 x, y, z;
} fx_vec3;

fx_vec3 fx_vec3_add(fx_vec3 a, fx_vec3 b);
fx_vec3 fx_vec3_sub(fx_vec3 a, fx_vec3 b);
fx_vec3 fx_vec3_scale(fx_vec3 v, fx32 s);
fx32 fx_vec3_dot(fx_vec3 a, fx_vec3 b);

/* Cross product with the standard algebraic formula; in the project's
 * left-handed frame (+X right, +Y up, +Z forward) this gives
 * +X cross +Y = -Z (docs/coordinate_system.md). */
fx_vec3 fx_vec3_cross(fx_vec3 a, fx_vec3 b);

/* Squared length and length (fixed-point-safe integer square root,
 * round-to-nearest; no libm). */
fx32 fx_vec3_len_sq(fx_vec3 v);
fx32 fx_vec3_len(fx_vec3 v);

/* floor(sqrt(x * 65536)), the Q16.16 square root of a Q16.16 number, and in
 * *rem what is left: x * 65536 - root * root. 32-bit steps only (D-S5-27). */
uint32_t fx32_sqrt_floor(uint32_t x, uint32_t *rem);

/* In-place normalisation. Returns the original length; for the zero vector
 * the vector is left unchanged (zero guard) and 0 is returned. */
fx32 fx_vec3_normalize(fx_vec3 *v);

#endif /* VRX_MATH_FX_VEC3_H */
