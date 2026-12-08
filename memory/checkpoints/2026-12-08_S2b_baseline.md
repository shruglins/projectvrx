# Checkpoint - 2026-12-08 - S2b - baseline at memory-protocol adoption

Status: S2b WIP uncommitted; build clean; 4 of 8 suspension tests fail
(46 checks). This checkpoint is the restore point if CURRENT_STATE.md is
ever lost or corrupted.

## Done

- S2a complete and committed (a80a028); 50 tests green at that commit.
- S2b engine API written in engine/physics/vrx_physics.{c,h} (+278 lines,
  uncommitted): constants, vrx_wheel_contact, wheel_mount_body,
  point_velocity, wheel_solve, suspension_solve/_forces/_static.
- S2b tests written: tests/test_suspension.c (8 tests) + fp_ref support
  (+128 lines), registered in CMakeLists.txt and tests/test_main.c.
- Baseline audited this session: build clean, full test run reproduced the
  failure list below from a clean shell.

## In progress

- Debugging the 4 failing suspension tests (see CURRENT_STATE.md next action).

## Next action

Read vrx_phys_moment / vrx_phys_suspension_forces in engine/physics/vrx_physics.c
and reconcile with suspension_forces_hand_calc expectations
(tests/test_suspension.c:426-430), then re-run ctest.

## Open questions / blockers

- Which side is wrong where tests fail (engine vs test expectation) is not yet
  determined; do not "fix" tests just to go green without a reason.
- debug_wheel.c scratch: keep under tools/ or delete?
- vrx_sim.c integration (reset ride height + step forces) not started.

## Verify

```
"C:\Program Files\CMake\bin\cmake.exe" --build build
"C:\Program Files\CMake\bin\ctest.exe" --test-dir build --output-on-failure
```
Expected at this checkpoint: build clean; vrx_tests FAIL with 46 failures,
4 failed tests: wheel_solve_matches_reference, wheel_solve_travel_limits_and_clamps,
suspension_forces_hand_calc, suspension_forces_no_saturation_extreme.
Expected when S2b is done: all pass, 0 failures.

## Addendum (appended same session, after this checkpoint was written)

- S2b WIP committed as 09bea68 (engine + tests + tools/debug_wheel.c);
  working tree clean apart from memory/docs edits.
- debug_wheel.c moved from repo root to tools/; verified it builds and runs
  (command recorded in CURRENT_STATE.md). Its output suggests large-angle
  Euler handling in wheel_solve is geometrically sound - the failures likely
  lie in load arithmetic, moment convention, or clamp branches.
- The failure list above is unchanged and remains the state to reproduce.
