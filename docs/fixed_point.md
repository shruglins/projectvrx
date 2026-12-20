# Fixed-point conventions

STATUS: agreed in subproject S1a (2026-12-06), extended by S1b (2026-12-07).
Implementation: `engine/math/fx32.h` and `engine/math/fx32.c`. Coordinate/axis
conventions: `docs/coordinate_system.md`.

## Definition

- Type: `fx32` = `int32_t`, **Q16.16**: `real_value = fixed_value / 65536`.
- Valid range: -32768.0 .. +32767.99998 (resolution 1/65536 ≈ 1.526e-5).
- Constants live in `fx32.h`: `VRX_ONE`, `VRX_HALF`, `VRX_PI`, `VRX_PI_DIV_2`,
  `VRX_2PI`, `VRX_E` (rounded to nearest unit), plus
  `VRX_TURN_UNITS` (65536 turn units per full turn, from
  `docs/coordinate_system.md`).

## Rounding

- Conversions and mul/div use **round-to-nearest, ties away from zero**.
  `fx32_from_float` uses a double intermediate, so a float input can never
  land on a tie unless it is exactly representable.
- Division by zero: `fx32_div` returns the saturated extreme with the sign of
  the numerator (`x > 0 / 0 -> INT32_MAX`, `x < 0 / 0 -> INT32_MIN`), and traps
  in debug builds (see
  below). Callers must not rely on a 0 result; division is reserved for
  quantities that can never be zero (e.g. fixed dt), enforced by tests and,
  later, by review.

## Saturation and overflow detection

- All arithmetic (`fx32_add`, `fx32_sub`, `fx32_mul`, `fx32_div`) **saturates**
  to `VRX_INT32_MIN` / `VRX_INT32_MAX` on overflow. Saturating (rather than
  wrapping) keeps transient spikes bounded and debuggable.
- mul/div use **64-bit intermediates**, as required by spec section 6.
- Saturating operations also set the sticky flag readable via
  `vrx_fx32_saturated()`; clearing is manual (`vrx_fx32_clear_flag()`).
  This gives cheap runtime detection in release builds without changing the
  returned value.
- Building with `-DVRX_FP_CHECK_OVERFLOW=1` makes every saturating operation
  `abort()` immediately (plus div-by-zero), so test/CI builds catch out-of-range
  values at the exact instruction instead of downstream. Regular release
  builds keep the sticky flag behaviour.

The four operations are inline in `fx32.h`; results that do not fit go to the
reference versions (`fx32_*_ref` in `fx32.c`), which also own the flag and the
trap. A platform can supply its own divider (`VRX_FX32_DIV_HEADER`); it must
match the reference exactly (checked by `vrx_determinism_math_errors`).

## Intended ranges / error budget

Racing-world quantities (see also `docs/coordinate_system.md`):

| Quantity        | Range                | Q16.16 notes                        |
|-----------------|----------------------|-------------------------------------|
| Track position  | ±2000 m              | far inside ±32768; 1 unit ≈ 15 µm   |
| Speed           | 0 .. 150 m/s         | well inside range                   |
| Acceleration    | 0 .. ~30 m/s²        | inside range                        |
| Angular velocity| up to ~10 rad/s      | inside range                        |
| Angles          | full turn            | 16-bit wrapping turn units (S1b)    |
| dt              | 1/60 s ≈ 1092 units  | speed×dt ≤ ~150×1092 units, exact   |

Error budget:

- One rounding step is at most **0.5 unit** (≈ 7.6 µm of position).
- `speed × dt`: 150 m/s × 1/60 s = 2.5 m; the Q16.16 product of the exact
  inputs is exact in 64 bits and rounds to ≤ 0.5 unit, so per-tick position
  error ≤ 0.5 unit and does not accumulate systematically (addition of
  rounded increments introduces at most 0.5 unit per tick).
- `force × time` (impulse, S2): ≤ 0.5 unit per operation.
- Documented tolerance for the S1b float-comparison harness: **2 units
  (≈ 3.05e-5)** of accumulated error for composed vector/matrix operations;
  individual S1a operations meet 0.5 unit (verified in tests/test_fixed.c).

## S1b: vectors, matrices, trig (2026-12-07)

Implementation: `engine/math/fx_vec3.h/.c`, `engine/math/fx_mat3.h/.c`,
`engine/math/fx_trig.h/.c`. Float reference `tests/fp_ref.h/.c` (test builds
only, never linked into the engine library).

### Wide intermediates

- `fx32_from_q32(int64_t)` (S1a extension): Q32.32 -> Q16.16 with one
  round-to-nearest step, saturation, sticky flag and
  `VRX_FP_CHECK_OVERFLOW` trap like the other ops. Precondition:
  `|q32| <= INT64_MAX - 2^15` so the rounding bias cannot overflow.
- `fx32_from_q64_sum3(p0, p1, p2)`: converts the sum of three Q32.32
  products with a single rounding step. Each product fits int64
  (`|p| <= (2^31-1)^2`), but partial sums can leave int64 range for extreme
  components; saturating int64 addition (overflow detected with unsigned
  wrap-around arithmetic, so no signed overflow is ever performed) turns
  that into clean saturation. Used by `fx_vec3_dot`/`fx_vec3_len_sq`,
  `fx_mat3_mul` and `fx_mat3_xform`. Cross components are single differences
  of two products and always fit int64 (`|c| <= 2*(2^31-1)^2 <
  INT64_MAX - 2^15`), so they call `fx32_from_q32` directly.

### Trigonometry (fx_trig)

Angles are 16-bit wrapping turn units. The LUTs are indexed by turn units,
superseding the S1a parenthetical hint about fixed-point radians (see ROADMAP
decision log). No libm, no runtime table generation - fully deterministic.

- Sine: quarter-wave LUT, 1025 entries at 2^22 scale covering [0, pi/2] in
  16-turn-unit cells, linear interpolation, ONE rounding at the end. Storing
  above output scale keeps the max error at the unavoidable final-rounding
  level.
- atan2: fold to the first octant, ratio min/max via `fx32_div`, then a
  257-entry LUT of atan(rho) for rho in [0,1], stored in turn units at 2^22
  scale with linear interpolation. Returns turn units in [0, 65536), measured
  from +X toward +Y; `atan2(0, 0)` is defined as 0.

### Vectors / matrices (fx_vec3, fx_mat3)

- `fx_vec3_len`: square root of len_sq (Q16.16) via digit-by-digit integer
  sqrt of `len_sq << 16` (exact floor, then one round-to-nearest step).
- `fx_vec3_normalize`: zero-vector guard leaves the vector unchanged and
  returns 0.
- `fx_mat3_orthonormalise`: Gram-Schmidt on rows; a degenerate (zero) row
  after projection returns the input unchanged (rank-deficient guard).
- `fx_mat3_from_euler`: intrinsic `Ry * Rx * Rz` (yaw, then pitch, then
  roll), per docs/coordinate_system.md. Row-major storage; rotation signs
  verified against the docs (yaw+ nose right, pitch+ nose up, roll+ right
  dips).
- Cross product is the binding left-handed form (+X cross +Y = -Z, the
  negation of the standard right-handed algebraic formula), per
  docs/coordinate_system.md.

### Range caveats

len_sq, dot and cross are m^2-scale quantities held in Q16.16: they
saturate (and set the sticky flag) once the true value exceeds +/-32767.99,
i.e. lengths beyond ~181 m or extreme component pairs for dot/cross.
Racing-world vectors (unit directions, speeds up to 150 m/s, dt-sized
deltas) stay well inside; world-space positions of up to +/-2000 m are never
fed to len/dot directly - compare components or scale first. Where saturation
does occur, `fx32_from_q64_sum3` saturates cleanly instead of overflowing.

### Measured errors (S1b harness vs the tests/fp_ref double reference)

| Operation                       | Tolerance  | Measured max error         |
|---------------------------------|------------|----------------------------|
| fx_sin / fx_cos, full turn      | 1 unit     | 0.511 units (exhaustive)   |
| fx_atan2, LUT input domain      | 1 turn u.  | 0.513 turn u. (exhaustive) |
| fx_atan2, signed sweep+edges    | 1 turn u.  | 0.582 turn units           |
| fx_vec3_len, in-range vectors   | 0.5 unit   | 0.464 units                |
| composed vec3/mat3 ops          | 2 units    | within TOL2 = 2 units      |

sin/cos and the atan2 LUT domain were swept exhaustively (all 65536 turn
units; all 65537 quantised ratios); the signed atan2 sweep samples the fold
and ratio paths including magnitude extremes.
