#ifndef VRX_MATH_FX_MAT3_H
#define VRX_MATH_FX_MAT3_H

/* Fixed-point 3x3 matrices (S1b, spec section 6).
 *
 * Row-major storage: m[row][col]; fx_mat3_xform computes M * v (column
 * vector). Products use wide Q32.32 intermediates with a single rounding
 * per element (fx32_from_q32), so each mat3_mul/xform element is within
 * 0.5 unit of the exact result; composed operations stay inside the
 * documented 2-unit budget (docs/fixed_point.md).
 *
 * Rotation sign conventions (docs/coordinate_system.md, left-handed frame
 * +X right / +Y up / +Z forward, positive rotation clockwise looking along
 * the positive axis toward the origin):
 *   rot_y(+): yaw right,   nose (0,0,1) moves toward +X
 *   rot_x(+): pitch up,    nose (0,0,1) moves toward +Y
 *   rot_z(+): roll right-side-down, right (1,0,0) moves toward -Y
 *
 * fx_mat3_from_euler applies the documented intrinsic sequence yaw ->
 * pitch -> roll about body axes: R = Ry(yaw) * Rx(pitch) * Rz(roll).
 * Its columns are the vehicle right/up/forward axes in the world frame. */

#include "math/fx32.h"
#include "math/fx_vec3.h"

typedef struct {
    fx32 m[3][3];
} fx_mat3;

fx_mat3 fx_mat3_identity(void);
fx_mat3 fx_mat3_mul(fx_mat3 a, fx_mat3 b);
fx_mat3 fx_mat3_transpose(fx_mat3 a);
fx_vec3 fx_mat3_xform(fx_mat3 a, fx_vec3 v);

/* Gram-Schmidt orthonormalisation of the rows. If any row (or its
 * intermediate projection) has zero length the input is returned
 * unchanged - callers must not feed rank-deficient matrices here. */
fx_mat3 fx_mat3_orthonormalise(fx_mat3 a);

fx_mat3 fx_mat3_rot_x(fx_turn a);
fx_mat3 fx_mat3_rot_y(fx_turn a);
fx_mat3 fx_mat3_rot_z(fx_turn a);

/* Intrinsic yaw -> pitch -> roll (docs/coordinate_system.md). */
fx_mat3 fx_mat3_from_euler(fx_turn yaw, fx_turn pitch, fx_turn roll);

#endif /* VRX_MATH_FX_MAT3_H */
