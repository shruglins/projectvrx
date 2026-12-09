# Checkpoint - 2026-12-09 22:16 - S2b - sim wiring + damper fix + system tests, all green

Status: the S2b follow-up action (sim-level wiring) is COMPLETE, plus one
probe-found engine fix. ctest 1/1; every suite green.

## Done
- Wiring (commit 525084c, earlier this session): vrx_sim_reset places the
  car at the static lever-rule equilibrium height/pitch (D-S2b-6);
  vrx_sim_step applies gravity + per-wheel suspension forces along the body
  up-axis + placeholder thrust/brake at ground level with the CG_HEIGHT
  lever arm + no-reverse clamp (D-S2b-7).
- Engine artifact found by probe and fixed (D-S2b-8): damper compression
  rate was v_mount . down_axis, adding v_z*sin(pitch) - contact-point
  sliding along the tilted axis is not suspension compression. At 63 m/s +
  0.25 deg pitch: ~745 N/wheel spurious; ride height drifted +28 mm under
  accel and settled 25 mm below static at terminal velocity. Now
  comp_rate = v_mount.y / down_axis.y in engine AND tests/fp_ref.c (the
  randomized ref loop pins both sides together; suite stayed green).
- Measured after fix (tools/probe_wire.c): ride height holds within ~3 mm
  through 6 s full-throttle accel; 60 s run returns to EXACT static
  equilibrium (dy = 0.05 mm, lengths/loads = static); idle creep unchanged
  (~0.044 m/s^2 forward, drag-capped ~5 m/s - tilted-axis force artifact
  until S2c tyre shear; now documented in physics.md + D-S2b-7).
- Test updates: brake monotonicity allows creep-scale exceptions (< 0.01
  m/s); idle test rewritten for creep semantics; three new system tests in
  tests/test_suspension.c: system_ground_tracking (900 ticks, contact +
  ride-height band per tick), system_weight_transfer (static 53/47 split,
  throttle crossover rear>front, brake crossover front>rear, sums ~ mg),
  system_determinism_mixed_inputs (4-phase mixed inputs x2, memcmp).
  Suite now 11 tests / 155124 checks / 0 failures.
- Docs: physics.md "Suspension (S2b)" section (force law, length-rate
  convention, creep); ROADMAP S2b status note follow-up completion; task
  doc status note + sub-items 1-2 checked.

## Verification (re-run)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  -> 1/1 passed, 0.07 s.

## Remaining / next
- S2b is done INCLUDING the sim-level wiring. Next roadmap task: S2c
  (tyres) - needs owner go-ahead; item 4 (suspension length into the spec
  8.1 wheel state) and the creep fix (tyre shear) ride with S2c.
- Open question for S2c: keep the up-axis force direction or switch to
  world-vertical (kills creep without shear); decide when the tyre model
  lands.
