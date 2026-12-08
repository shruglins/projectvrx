# CURRENT_STATE - Project VRX

Last updated: 2026-12-08 22:03 (protocol v2 adopted - see "Handoff prompt"
below; S2b debug: all 4 failing tests root-caused with scratch probe
debug_s2b.c - they are TEST bugs; engine code is correct. Fixes NOT yet
applied. Next action below.)

## Active task

S2b - Wheels and suspension (docs/tasks/S2_vehicle_sim.md, spec 8.3).
All S2b code committed (09bea68 + memory commit e695abc). Test suite written;
4 of 8 S2b tests fail. Sim integration (vrx_sim.c reset/step calling the
suspension) NOT started. Details: memory/checkpoints/2026-12-08_S2b_baseline.md

## Verified baseline (facts measured 2026-12-08, not from memory files)

- HEAD = 28a2147 (memory reconcile; records e695abc). Tree clean except the
  active scratch probe debug_s2b.c/.exe/.pdb in repo root (per PROTOCOL;
  delete exe/pdb when done). S2b engine+test code committed in 09bea68.
  History: 28a2147, e695abc, 09bea68, 3711b84, a80a028.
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

## Diagnosis 2026-12-08 (probe debug_s2b.c; all four failures are TEST bugs)

Key fact: tests/fp_ref.c trig/Euler take turns with 1.0 = one FULL turn
(ref_cos(t) = cos(t*2pi)); S1b tests convert by dividing by 65536.0. The S2b
tests pass raw 16-bit turn counts instead -> for integer inputs
ref_mat3_from_euler degenerates to ~identity (cos(int*2pi) ~ 1). Probe case C
printed ref up = exactly (0,1,0), proving it.

1. wheel_solve_matches_reference (:224, 38 load fails): ref_wheel_solve gets
   raw turn counts (test ~213-218, `(double)(int)v.rotation[i]`). Probe case
   D: lengths off up to 0.03 m, loads off up to 13.2 kN (spring 30000*0.03
   ~ 900 N plus damper/comp_rate and clamp differences). FIX: pass
   angle/65536.0 into the ref call, like test_mat3.c does.
2. wheel_solve_travel_limits_and_clamps (:262): "85 deg roll" written as
   (fx_turn)(int)ref_to_fx(85.0/360.0*65536.0) - DOUBLE-scaled (ref_to_fx
   multiplies by 65536 again) -> roll = 50972 = -80.0 deg (probe-verified).
   At -80 deg down.y = -0.174 <= -0.1 -> contact branch, L_raw < 0 -> engine
   AND ref both return SUS_MIN; test expects SUS_MAX. FIX: roll =
   (fx_turn)(int)(85.0/360.0*65536.0) = 15474; then down.y = -0.087 > -0.1
   -> down_ok = 0 -> SUS_MAX as intended. Engine matches ref; don't change it.
3. suspension_forces_hand_calc (:426,:428,:430): engine moment = (+750, 0,
   +2250) N*m = correct hand calc for the ACTUAL setup: wheel3 overwritten
   in_contact = 0 (stale load 3000 ignored) leaves 2x2000 N at z = +1.2 and
   1x3000 N at z = -1.35 -> M.x = 4800-4050 = +750 (net NOSE-UP, front-heavy),
   M.z = -3000*(-0.75) = +2250 from the lone rear-left wheel, M.y = 0. Test
   expects M.x = 2000*wb_f-3000*wb_r = -1650 (missing front-pair factor 2 /
   wheel3 removal), M.z == 0 "by symmetry" (false once wheel3 is out), M.x < 0
   "nose-down" (false for a front-heavy 3-wheel set). FIX: restructure -
   first call with all 4 in contact: force.y = 10000,
   M.x = 2*(2000*wb_f-3000*wb_r) = -3300 < 0, M.y = M.z = 0 by symmetry;
   then a second call excluding wheel3 with the true 3-wheel values
   (+750, 0, +2250).
4. suspension_forces_no_saturation_extreme (:490-492,:500): same turn-unit
   bug - ref force computed from ~identity Rr -> ref force (0,20000,0) while
   engine force (-11176,-9510,-13589) N is correct for yaw = 10923 (60 deg),
   pitch = 21845 (120 deg!), roll = 3277 (18 deg). FIX: divide angles by
   65536.0 in the ref computation. THEN re-check :500 ("|up.y| large" / |force.y|
   > 15000?): true up.y = -0.4755 at 120 deg pitch -> |force.y| = 9510 N, so
   the expectation may still fail; read the exact check (~455-505) and either
   pick an attitude where vertical dominance holds or align the check with the
   correct hand calc. Engine moment (0,0,0) matched ref via symmetric
cancellation - force/moment arithmetic verified correct.

## Next action (exact)

1. Read tests/test_suspension.c lines 195-235, 245-270, 385-435, 450-510
   (this session only saw them truncated) and confirm the four diagnoses.
2. Apply fixes 1-4 to tests/test_suspension.c ONLY (do NOT touch
   engine/physics/vrx_physics.c).
3. "C:\Program Files\CMake\bin\cmake.exe" --build build &&
   "C:\Program Files\CMake\bin\ctest.exe" --test-dir build --output-on-failure
   Expect 8/8 pass -> wip commit + checkpoint + ROADMAP S2b -> [x].
4. Later (once green): wire suspension into vrx_sim_reset (ride height via
   vrx_phys_suspension_static) and step (gravity at CoM, suspension forces,
   placeholder thrust/brake at ground level using CG_HEIGHT as lever arm).

## Open questions / blockers

- ROADMAP S2b section is still "[ ]" - correct until tests are green.
- Exact wording of check :500 in suspension_forces_no_saturation_extreme
  decides whether that test's angles or its expectation must change (fix 4).
- Whether TOL_LOAD = 200 means 200 fx units or 200 N in test_suspension.c;
  probe failures were kN-scale, so the tolerance was never exercised. Verify
  the budget math in the file header after the fixes.
- Probe run command must be .\debug_s2b.exe (bare name failed in isolated shell).

## Done (recent)

- 2026-12-08: S2b debug - probe debug_s2b.c written, built and run; all 4
  failing tests root-caused (test bugs; engine correct). Diagnosis above.
- 2026-12-08: memory reconcile committed (28a2147); 46-failure baseline
  re-verified clean.
- 2026-12-08: S2a complete (a80a028); memory protocol adopted (3711b84);
  S2b WIP committed (09bea68).
- 2026-12-08 22:03: protocol v2 (numeric context backstop, handoff prompt as
  final session action, HH:MM timestamps from shell) - D-MEM-2.

## Handoff prompt (paste into the next session)

```
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action". Do not restart the task.
Current task: S2b debug - all 4 test failures root-caused as TEST bugs
(turn-unit scaling in ref calls; engine correct). Apply fixes 1-4 to
tests/test_suspension.c ONLY, then expect 8/8 green + ROADMAP S2b [x].
```
