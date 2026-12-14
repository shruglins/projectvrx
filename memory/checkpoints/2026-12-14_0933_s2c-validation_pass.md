# Checkpoint - 2026-12-14 09:33 - S2c validation pass - complete

Status: S2c validation pass COMPLETE - all 4 items answered, no retune, no
engine change; tree green (ctest 1/1, physics suite 11 tests); D-S2c-6
recorded; next stage S2d.

## Done
- Item 1 skidpad (C_alpha plausibility): measured via throwaway probes
  (probe_val3 coasting skidpad, probe_val4 full-throttle skidpad steer=740
  tu). Linear region ay matches the analytical bicycle model within
  0.3-8.6% (ratios 0.997/1.005/1.028/1.061/1.086 at t=0.5-2.5 s, radius
  steady 35-36 m, friction usage 0.05-0.15). Beyond t >= 3 s the friction
  circle dominates and the car spins at the limit - correct envelope
  behaviour. Verdict: C_alpha = 40 kN/rad plausible; NO retune; the 5
  bands pinned in 664c574 stay.
- Item 2 blend reproducing test: tests/test_physics.c
  tyre_low_speed_blend_scales_fy added + registered (commit 7e9991d),
  green ([ OK ], physics suite 11 tests, full suite RESULT: PASS). Closes
  the D-S2c-5 OPEN.
- Item 3 idle creep: 600 ticks (10 s) zero input -> pos_z drift
  0.000000 m, vy = 0.000183 m/s constant. RESOLVED by D-S2c-1
  world-vertical suspension forces; keep, no further action.
- Item 4 tyre-force direction: DECIDED keep wheel-axis application
  (D-S2c-2); pitch-coupled vertical leak bounded (|vy| peak 0.0134 m/s at
  tick 13, decaying, saturated = 0, 33% margin to the 0.02 bound);
  ground-plane constraint deferred to S2e. Recorded as D-S2c-6.
- memory/DECISIONS.md: D-S2c-6 appended (full measured evidence).
- memory/CURRENT_STATE.md: rewritten (validation results, next action
  = S2d DECISION pass, handoff prompt updated).
- Scratch probes tools/probe_val.c .. probe_val5.c deleted after use
  (headers: DELETE AFTER USE; D-BASE-1 precedent).

## In progress
- (nothing - session ends at the handoff write; context 72.64% > 65%
  soft threshold, so no code edits were started after it)

## Next action
Start S2d (ROADMAP.md:128, "Drivetrain and steering") with a no-code
DECISION pass per PROTOCOL v5: settle the DECIDE candidates in one go
(drivetrain torque source vs the S2c fx_req interface from D-S2c-3,
steering rack/column dynamics, retiring the no-reverse clamp flagged in
D-S2c-3/4) and record them in DECISIONS.md before any code.

## Open questions / blockers
- None blocking. Optional microtask: permanent skidpad regression test
  (pin the linear-region ay/pred ratio) - would protect S2d; the
  validation itself is done and recorded.
- Observation for S2e: full-throttle spin can roll the car over
  (probe_val2 pos_y -> -1.0, state stays finite); roll/rollover +
  per-surface mu refinement scoped there.

## Verify
- "C:\Program Files\CMake\bin\cmake.exe" --build build   -> no errors
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build -> 1/1 passed,
  suite prints RESULT: PASS, 0 failures; physics suite 11 test(s)
  including tyre_low_speed_blend_scales_fy
- git log --oneline -3 -> 7e9991d (blend test) on top of the memory
  commit; git status --short -> clean except intentionally-untracked
  patch_context_tool.py
