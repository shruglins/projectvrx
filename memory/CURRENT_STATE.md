# CURRENT_STATE - Project VRX

Last updated: 2026-12-08 23:39 (S2b DONE at unit level: all 8 suspension tests
green, ROADMAP S2b [x]. Diagnosis re-verified by probe before fixes, as the
protocol requires; engine untouched. Sim-level wiring NOT started - it is the
recorded Next action below.)

## Active task

S2b follow-up: wire the suspension into engine/core/vrx_sim.c (reset ride
height + step forces), add system-level tests, then S2c tyres. The unit-level
S2b work is complete and committed (d298ccc).

## Verified state (facts measured this session, not from older memory)

- HEAD before this memory commit: d298ccc (tests green + ROADMAP/task-doc
  [x] + tools/debug_s2b.c move). Tree was clean at commit time.
  History: d298ccc, 02a91b7, c39c9fa, 28a2147, e695abc, 09bea68, 3711b84, a80a028.
- Build clean; ctest "1/1 Test #1: vrx_tests ... Passed"; vrx_tests.exe:
  RESULT: PASS everywhere; suspension suite 8 tests / 149075 checks / 0
  failures (was 46 failures in 4 tests). Total suite: 58 tests, 8 suites.
- Fixes applied to tests/test_suspension.c ONLY; engine/physics/vrx_physics.c
  and engine/core/vrx_sim.c untouched (git-verified).
- Diagnosis re-verification (throwaway probe_verify.c, deleted after the
  run): reproduced all four failure signatures exactly, confirmed the engine
  correct, and measured post-fix headroom (max load err 0.99 N vs TOL_LOAD
  200 N). See D-S2b-5 for the full record.
- Scratch hygiene done: probe files deleted; debug_s2b.c moved root -> tools/
  (committed); tools/debug_wheel.exe/.pdb deleted (debug_wheel.c kept).

## What changed in d298ccc

- tests/test_suspension.c (the only functional edit):
  1. wheel_solve_matches_reference: ref_wheel_solve now gets
     (double)(int)v.rotation[i] / 65536.0 (fp_ref takes double turn units).
  2. wheel_solve_travel_limits_and_clamps: 85-deg roll = raw
     (fx_turn)(int)(85.0/360.0*65536.0) = 15473; the old ref_to_fx route
     double-scaled to 50972 = -80 deg and exercised the wrong branch.
  3. suspension_forces_hand_calc: restructured into two calls - all-4-wheel
     (F.y=10000, M=(-3300,0,0), symmetry checks) then wheel 3 airborne with
     stale load (F.y=7000, M=(+750,0,+2250), 3-wheel hand calc).
  4. suspension_forces_no_saturation_extreme: ref angles /65536.0; the bogus
     "|force.y| > 15000 vertical-dominance" check (false at pitch 120 deg,
     up.y=-0.4755) replaced by the invariant |F| = sum of loads (20000 N).
  5. TOL_LOAD comment fixed: 200.0 is NEWTONS (both check sides are N).
- ROADMAP.md: S2b [x] (2026-12-08) + status note (unit-level scope, wiring
  follow-up named). docs/tasks/S2_vehicle_sim.md: same [x] + status note.
- tools/debug_s2b.c: moved from repo root (was committed in c39c9fa).

## Verification commands (agent shell; cmake/ctest are NOT on PATH there)

```
"C:\Program Files\CMake\bin\cmake.exe" --build build
"C:\Program Files\CMake\bin\ctest.exe" --test-dir build --output-on-failure
```
Expected when healthy: "ninja: no work to do" (or a clean build), then
"1/1 Test #1: vrx_tests ... Passed". For per-suite detail run
build\vrx_tests.exe and check the final "8 test(s), ... 0 failure(s)" +
"RESULT: PASS".

## Next action (exact)

Sim-level wiring (the S2b exit demo + first step toward S2c):
1. Read docs/physics.md, docs/tasks/S2_vehicle_sim.md (S2b/S2e notes),
   engine/core/vrx_sim.c and engine/physics/vrx_physics.h.
2. vrx_sim_reset: place the car at static ride height using
   vrx_phys_suspension_static (D-S2b-4: near-zero start-up transient);
   decide where per-wheel suspension length/load live (spec 8.1 wheel state
   vs a side table in SimState) - record the choice in DECISIONS.md.
3. vrx_sim_step: per tick build R, call vrx_phys_suspension_solve +
   vrx_phys_suspension_forces, add the suspension force/moment to the
   chassis integration; keep the placeholder thrust/brake for now but apply
   them at ground level with CG_HEIGHT as lever arm (per the earlier plan)
   so weight transfer shows up; verify no fx32 saturation.
4. Add system-level tests (ground tracking, weight transfer under
   accel/brake, determinism) - the hand_calc test's "weight transfer
   preview" becomes a real demo. Then commit + ROADMAP notes.

## Open questions / blockers

- None blocking. For the wiring: spec 8.1 wheel-state plumbing decision (see
  Next action step 2) and how placeholder thrust/brake coexists with
  suspension forces until S2c/S2d replace them.

## Done (recent)

- 2026-12-08 23:39: S2b tests green 8/8 (d298ccc); diagnosis independently
  re-verified before fixes (D-S2b-5); ROADMAP + task doc S2b [x] with
  unit-level scope note; checkpoint
  memory/checkpoints/2026-12-08_2335_S2b_tests_green.md; scratch cleanup.
- 2026-12-08: S2b debug root-caused (c39c9fa); memory reconcile (28a2147);
  protocol v2 (02a91b7); S2a complete (a80a028); S2b WIP (09bea68).

## Handoff prompt (paste into the next session)

```
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action". Do not restart the task.
Current task: S2b done at unit level (tests green, ROADMAP [x], d298ccc).
Next: wire suspension into vrx_sim_reset/_step (ride height via
vrx_phys_suspension_static; suspension forces in step; placeholder
thrust/brake at ground level with CG_HEIGHT lever arm), then system-level
tests for ground tracking + weight transfer + determinism.
```
