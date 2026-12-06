# S1c - Deterministic simulation harness - Task list

Goal: prove the shared core runs a deterministic 60 Hz simulation on PC.
Depends on S1a/S1b. Spec sections 7 and 18.

## A. Harness (engine/core/, platforms/pc/)
- [ ] VRX_SimState / tick interface: fixed dt = 1/60 s expressed in fixed-point
      (decide representation: integer tick counter + integer ms-per-tick, NOT
      double - spec section 7).
- [ ] Accumulator-based fixed timestep loop for the PC platform layer.
- [ ] Vehicle state struct per spec section 8.1 using fx32 (coordinate frame
      per docs/coordinate_system.md).
- [ ] Deterministic input struct (throttle/brake/steering as fixed-point).

## B. Minimal physics placeholder (until S2)
- [ ] Straight-line integration: apply constant force from throttle, quadratic
      or simple drag, integrate velocity/position in fx32. Enough to exercise
      the pipeline, not a tyre model.

## C. Telemetry + tests
- [ ] Telemetry text dump (speed, position, tick) to file/stdout (spec 18.7).
- [ ] tests/test_vehicle.c: straight-line acceleration then braking scenario;
      assert monotonic speed up, monotonic down under brake, sane ranges.
- [ ] Determinism check: run same input sequence twice, assert bit-identical
      final state; also assert no dependence on wall-clock time.

Exit criterion: identical inputs produce bit-identical simulation; straight-line
accel/brake test passes automatically; telemetry output produced.
This completes spec Milestone 1. Then proceed to S2 (vehicle simulation).
