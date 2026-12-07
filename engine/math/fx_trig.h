#ifndef VRX_MATH_FX_TRIG_H
#define VRX_MATH_FX_TRIG_H

/* Fixed-point trigonometry (S1b, spec section 6).
 *
 * Angles are 16-bit wrapping turn units (docs/coordinate_system.md):
 * 1 full turn = 65536 units. fx_sin/fx_cos return Q16.16 values in
 * [-1, +1]. fx_atan2 returns turn units in [0, 65536): the angle of
 * (y, x) measured from +X toward +Y; atan2(0, 0) is defined as 0.
 *
 * Implementation: quarter-wave sine LUT + atan-ratio LUT with linear
 * interpolation; measured maximum errors (full domain) are recorded in
 * docs/fixed_point.md. No libm dependency. */

#include "math/fx32.h"

fx32 fx_sin(fx_turn u);
fx32 fx_cos(fx_turn u);
fx_turn fx_atan2(fx32 y, fx32 x);

#endif /* VRX_MATH_FX_TRIG_H */
