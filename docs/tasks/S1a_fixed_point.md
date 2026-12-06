# S1a - Conventions + fixed-point core - Task list

Goal: document numeric conventions and implement/test the fx32 foundation.
Reference: spec sections 6 and 16. Depends on S0.

## A. Conventions (docs first, code after)
- [ ] docs/coordinate_system.md
      - World axes + handedness (proposed: X right, Y up, Z forward, left-handed
        or right-handed - DECIDE and document; keep consistent everywhere).
      - Units: position metres, velocity m/s, acceleration m/s^2, angular
        velocity rad/s.
      - Angle convention: which axis yaw/pitch/roll act about; positive
        direction of each; 16-bit wrapping turn units (1 turn = 65536).
      - Vehicle state coordinate frame (chassis-relative vs world) - decide now
        to avoid rework in S2.
- [ ] docs/fixed_point.md
      - Q16.16 definition, rounding rules, saturation policy, error budget for
        racing ranges (e.g. position +/-2000 m, speed 0..150 m/s, angles full turn).

## B. fx32 core (engine/math/fx32.h, fx32.c)
- [ ] typedef fx32 (signed 32-bit).
- [ ] Conversions: fx32_from_float, fx32_to_float, fx32_from_int; documented
      rounding (round-to-nearest).
- [ ] Safe arithmetic: add/sub with overflow saturation or detection;
      mul/div via 64-bit intermediates; div-by-zero policy.
- [ ] Optional debug mode: VRX_FP_CHECK_OVERFLOW builds that trap/assert.
- [ ] Constants: VRX_ONE, VRX_PI, etc.

## C. Tests (tests/test_fixed.c)
- [ ] Round-trip float->fx32->float within 1/65536 for representative values.
- [ ] Multiply: precision over racing ranges (speed x dt, force x time),
      saturation at extremes, sign handling.
- [ ] Divide: rounding, zero divisor, large/small operand combinations.
- [ ] Overflow boundary cases near INT32_MIN/INT32_MAX.
- [ ] Documented error-vs-floating-point comparison (tolerance from fixed_point.md).

Exit criterion: all tests pass; conventions documented and referenced from
docs/fixed_point.md; overflow cases explicitly covered.
