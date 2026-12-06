# Fixed-point conventions

STATUS: agreed in subproject S1a (2026-12-06). Implementation: `engine/math/fx32.h`
and `engine/math/fx32.c`. Coordinate/axis conventions: `docs/coordinate_system.md`.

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
