# CURRENT_STATE - Project VRX

Last updated: 2026-12-08 (session re-verified: HEAD e695abc, tree clean, 46 failures reproduced; resumed from recorded Next action)

## Active task

S2b - Wheels and suspension (docs/tasks/S2_vehicle_sim.md, spec 8.3).
All S2b code committed (09bea68 + memory commit e695abc). Test suite written;
4 of 8 S2b tests fail. Sim integration (vrx_sim.c reset/step calling the
suspension) NOT started. Details: memory/checkpoints/2026-12-08_S2b_baseline.md

## Verified baseline (facts measured 2026-12-08, not from memory files)

- HEAD = e695abc "memory: record S2b wip hash + debug-wheel finding; docs:
  AGENTS.md and README pointer to memory protocol". Tree clean. S2b engine+
  test code committed in 09bea68. History: e695abc, 09bea68 (S2b WIP),
  3711b84 (memory protocol), a80a028 (S2a done, green).
- 2026-12-08 re-verification (this session): build clean ("ninja: no work
  to do"), ctest FAIL with exactly the 46 recorded failures in the same 4
  tests. No drift.
- S2b WIP contents (committed in 09bea68):
  - engine/physics/vrx_physics.{c,h}  +278 lines: constants, vrx_wheel_contact,
    vrx_phys_wheel_mount_body, vrx_phys_point_velocity, vrx_phys_wheel_solve,
    vrx_phys_suspension_solve/_forces/_static
  - tests/test_suspension.c (new, 8 tests), tests/test_main.c (+4 lines),
    tests/fp_ref.{c,h} (+128 lines of double-precision reference),
    CMakeLists.txt (+1 line registering test_suspension.c)
  - tools/debug_wheel.c (scratch probe for wheel_solve at 85/90 deg attitudes;
    moved from repo root)
- engine/core/vrx_sim.c: UNCHANGED - sim does not call the suspension yet.
- Finding from a tools/debug_wheel.c run (2026-12-08): at identity attitude the
  solver gives load 3000 N (= 0.10 m compression x 30000 N/m, consistent) and
  in_contact=1; at 85 deg roll or pitch it reports airborne, which is
  geometrically correct for those attitudes. So large-angle Euler handling in
  wheel_solve is NOT the obvious culprit - look at load arithmetic, the moment
  convention, and the clamp branches instead. Rebuild command:
  C:\Users\admin\tools\vrx-toolchain\zig-cc.bat -Iengine -Itests
  tools\debug_wheel.c engine\math\fx32.c engine\math\fx_vec3.c
  engine\math\fx_mat3.c engine\math\fx_trig.c engine\core\vrx_sim.c
  engine\physics\vrx_physics.c tests\fp_ref.c -o tools\debug_wheel.exe
- Build: clean. Tests: FAIL - 46 check failures across 4 of 8 suspension tests:
  1. wheel_solve_matches_reference - load vs ref, test_suspension.c:224 (x38)
  2. wheel_solve_travel_limits_and_clamps - length != SUS_MAX, no-contact (:262)
  3. suspension_forces_hand_calc - pitch moment off, yaw/roll nonzero, sign
     (:426, :428, :430)
  4. suspension_forces_no_saturation_extreme - force vs ref; |up.y| large
     (:490-492, :500)
  Passing: wheel_mount_body_offsets, point_velocity_matches_reference,
  wheel_solve_flat_ground_identity, suspension_static_matches_reference.

## Verification commands (agent shell; cmake/ctest are NOT on PATH there)

```
"C:\Program Files\CMake\bin\cmake.exe" --build build
"C:\Program Files\CMake\bin\ctest.exe" --test-dir build --output-on-failure
```
Expected when healthy: "ninja: no work to do" (or a clean build), then
"1/1 Test #1: vrx_tests ... Passed" and 0 failures.

## Next action (exact)

Debug the failing S2b tests in this order (smallest isolation first):
1. suspension_forces_hand_calc (:426-430): uses identity R and hand-set
   contacts, so it isolates vrx_phys_moment / vrx_phys_suspension_forces from
   wheel_solve geometry. Read vrx_phys_moment in engine/physics/vrx_physics.c
   and compare against the S2a generator convention (docs/physics.md).
2. wheel_solve_travel_limits_and_clamps (:262): airborne branch should give
   length = VRX_PHYS_SUS_MAX, load = 0, in_contact = 0; mirror is
   ref_wheel_solve in tests/fp_ref.c.
3. wheel_solve_matches_reference (:224) load mismatch; debug_wheel.c suggests
   attitude (large Euler angles) is involved - check fx_mat3_from_euler usage
   and the down-axis ray/plane solve.
After each red->green: update this file and make a `wip:` commit.
Then (later, once tests pass): wire suspension into vrx_sim_reset (ride height
via vrx_phys_suspension_static) and the step (gravity at CoM, suspension
forces, placeholder thrust/brake at ground level using CG_HEIGHT as lever arm).

## Open questions / blockers

- ROADMAP S2b section is still "[ ]" - correct until tests are green.
- Whether TOL_LOAD = 200 units (test_suspension.c) survives the real bug fix,
  or the budget math in the file header needs revisiting.

## Done (recent)

- 2026-12-08: S2a complete, committed (a80a028).
- 2026-12-08: memory protocol adopted (memory/PROTOCOL.md); S2b baseline
  audited and recorded (checkpoints/2026-12-08_S2b_baseline.md).
- 2026-12-08: S2b WIP committed (09bea68); debug tool moved to tools/ and
  verified buildable; AGENTS.md + README pointer added (protocol is now
  self-bootstrapping - see memory/PROTOCOL.md).
