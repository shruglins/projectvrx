# S1a - Conventions + fixed-point core - Task list

Goal: document numeric conventions and implement/test the fx32 foundation.
Reference: spec sections 6 and 16. Depends on S0.

## A. Conventions (docs first, code after)
- [x] docs/coordinate_system.md
      - World axes + handedness (proposed: X right, Y up, Z forward, left-handed
        or right-handed - DECIDE and document; keep consistent everywhere).
      - Units: position metres, velocity m/s, acceleration m/s^2, angular
        velocity rad/s.
      - Angle convention: which axis yaw/pitch/roll act about; positive
        direction of each; 16-bit wrapping turn units (1 turn = 65536).
      - Vehicle state coordinate frame (chassis-relative vs world) - decide now
        to avoid rework in S2.
- [x] docs/fixed_point.md
      - Q16.16 definition, rounding rules, saturation policy, error budget for
        racing ranges (e.g. position +/-2000 m, speed 0..150 m/s, angles full turn).

## B. fx32 core (engine/math/fx32.h, fx32.c)
- [x] typedef fx32 (signed 32-bit).
- [x] Conversions: fx32_from_float, fx32_to_float, fx32_from_int; documented
      rounding (round-to-nearest).
- [x] Safe arithmetic: add/sub with overflow saturation or detection;
      mul/div via 64-bit intermediates; div-by-zero policy.
- [x] Optional debug mode: VRX_FP_CHECK_OVERFLOW builds that trap/assert.
- [x] Constants: VRX_ONE, VRX_PI, etc.

## C. Tests (tests/test_fixed.c)
- [x] Round-trip float->fx32->float within 1/65536 for representative values.
- [x] Multiply: precision over racing ranges (speed x dt, force x time),
      saturation at extremes, sign handling.
- [x] Divide: rounding, zero divisor, large/small operand combinations.
- [x] Overflow boundary cases near INT32_MIN/INT32_MAX.
- [x] Documented error-vs-floating-point comparison (tolerance from fixed_point.md).

Exit criterion: all tests pass; conventions documented and referenced from
docs/fixed_point.md; overflow cases explicitly covered.

## Completion note (2026-12-06)

Done. 11 test cases / 1082 checks pass (ctest 1/1); a VRX_FP_CHECK_OVERFLOW=1
build was verified to abort() on saturation and div-by-zero. Decisions made:

- Left-handed world frame, +X right / +Y up / +Z forward; yaw about +Y
  (positive = turn right), pitch about +X (nose up), roll about +Z (right
  side down); angles in 16-bit wrapping turn units (1 turn = 65536). See
  docs/coordinate_system.md.
- Vehicle state stored in the world frame (position, heading, velocity,
  acceleration); chassis-relative quantities derived on demand in S2.
- Q16.16, round-to-nearest (ties away from zero), saturating arithmetic with
  a sticky detection flag; div-by-zero returns the saturated extreme with
  the numerator's sign. Error budget: 0.5 unit per op; 2 unit tolerance for
  composed S1b ops (docs/fixed_point.md).
- Deviation: none from the task list; fx32_add/sub also use 64-bit
  intermediates for detection (spec only mandates this for mul/div, but it
  is free here).
