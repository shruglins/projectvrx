# S1c - Deterministic simulation harness - Task list

Goal: prove the shared core runs a deterministic 60 Hz simulation on PC.
Depends on S1a/S1b. Spec sections 7 and 18.

## A. Harness (engine/core/, platforms/pc/)
- [x] VRX_SimState / tick interface: fixed dt = 1/60 s expressed in fixed-point
      (decide representation: integer tick counter + integer ms-per-tick, NOT
      double - spec section 7).
- [x] Accumulator-based fixed timestep loop for the PC platform layer.
- [x] Vehicle state struct per spec section 8.1 using fx32 (coordinate frame
      per docs/coordinate_system.md).
- [x] Deterministic input struct (throttle/brake/steering as fixed-point).

## B. Minimal physics placeholder (until S2)
- [x] Straight-line integration: apply constant force from throttle, quadratic
      or simple drag, integrate velocity/position in fx32. Enough to exercise
      the pipeline, not a tyre model.

## C. Telemetry + tests
- [x] Telemetry text dump (speed, position, tick) to file/stdout (spec 18.7).
- [x] tests/test_vehicle.c: straight-line acceleration then braking scenario;
      assert monotonic speed up, monotonic down under brake, sane ranges.
- [x] Determinism check: run same input sequence twice, assert bit-identical
      final state; also assert no dependence on wall-clock time.

Exit criterion: identical inputs produce bit-identical simulation; straight-line
accel/brake test passes automatically; telemetry output produced.
This completes spec Milestone 1. Then proceed to S2 (vehicle simulation).

## Completion note (2026-12-07)

Done. 8 new tests in tests/test_vehicle.c (full suite: 40 tests, ctest 1/1):
accel monotonic under throttle, brake monotonic to a full stop (clamped, no
reverse), sane ranges over a 60 s run, input clamping + steering passthrough,
idle state unchanged, bit-identical determinism (state memcmp + telemetry
byte-compare), truncation-safe telemetry, pure-integer tick scheduler. The PC
driver (platforms/pc/main.c) runs a 12 s throttle-then-brake demo with a
10 Hz stdout telemetry dump; two consecutive runs produce byte-identical
output. A -DVRX_FP_CHECK_OVERFLOW=1 build of the driver completes the whole
scenario without trapping. No doubles in the simulation path; the engine
library does no I/O (telemetry formats into a caller buffer).

Exit criteria all verified: identical inputs -> bit-identical simulation
(tests + double PC run); accel/brake test passes automatically; telemetry
produced. Conventions documented in docs/sim_harness.md; DECIDE items in the
ROADMAP decision log. **Milestone 1 complete.**
