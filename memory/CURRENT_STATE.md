# CURRENT_STATE - Project VRX

Last updated: 2026-12-15 20:39 (session 8)

## Where we are
S2e-b-1 DONE (commit b72d885): tests/test_scenarios.c landed with 5 tests
(scenario_accelerate / scenario_brake / scenario_corner / scenario_slide +
handling_balance_steady_state), suite "scenarios" registered, docs
fold-in (physics.md handling-balance section, sim_harness.md scenario
conventions + spec-14 line corrected to S3), task doc S2e updated, probe
tools/probe_s2e.c deleted after use. Zero engine code; state-only
observables; all bands measured-then-pinned 2026-12-15. ctest green:
9 suites / 70 tests / 160708 checks, 0 failures. The M2-exit scenario
criteria (accelerate, brake, corner, slide; deterministic; no fx32
saturation; ctest green) are MECHANICALLY MET. Handling balance
characterized + pinned: K ~ +0.00095 rad/(m/s^2), near-neutral with a
trace of understeer, speed-stable; the D-S2e-3 static predictions are
superseded by measurement (no launch wheelspin, no rear lockup, K ~10x
milder - deviations recorded in the test file header + docs/physics.md +
checkpoint 2026-12-15_2039).

Suite-count correction: earlier notes said "11 suites" - wrong. The actual
registered suite count is 9 (harness_selftest, fixed, trig, vec3, mat3,
vehicle, physics, suspension, scenarios).

## Active task / Next action
S2e wrap-up + M2 exit declaration, then S3 kickoff:
1. Review the remaining S2e checklist items in docs/tasks/S2_vehicle_sim.md:
   "Full vehicle integration on the PC platform; drive/steer test
   environment" (delivered by the S2e-a keyboard driver d462914?) and
   "Debug telemetry view (spec 14)" (deferred to S3 per D-S2e-4). Decide
   with the user whether S2e closes now (M2 exit) or stays open.
2. If M2 exit is declared: update the task doc status + milestone record
   (no ROADMAP.md exists - the record lives in the task doc + checkpoints),
   then start S3 with a task doc + decision pass (S3 scope candidates:
   spec 14 debug view/HUD, track format integration, per-surface mu,
   setup params - see backlog).
Bounded reads for the next session: this file + the S2e section of
docs/tasks/S2_vehicle_sim.md + the D-S2e-2/3/4 entries at the END of
memory/DECISIONS.md. Do not retune S2c/S2d (frozen, landed, green).

## Backlog (D-S2d-10 + D-S2e-2/3/4 additions)
- S2d-2 rate-limited steering rack (D-S2d-7); full D-S2d-9 test battery.
- Power-oversteer/balance retune pass (rear-biased split or torque
  vectoring candidate) - post-M2 (D-S2e-3). NOTE: measured K ~ +0.00095
  is near-neutral, so a retune candidate is only needed if a later
  milestone wants stronger balance tuning.
- Per-surface mu + grass; suspension/uneven-track response (S3 track).
- Runtime setup parameters (post-M2).
- Full spec 14 debug view + HUD (S3; D-S2e-4 - needs engine plumbing).
- Add -Wall -Wextra -Werror to the `vrx` exe CMake target (D-S2e-1).

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expect 1/1 PASS; 9 suites / 70 tests / 160708 checks)
- git log --oneline -3 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py)

## Key facts learned (don't re-derive)
- Steering is PASS-THROUGH (vrx_sim.c:96,138; rack deferred) - scenario
  steer values stay <= ~1024 tu (D-S2c-6 validated range).
- Slip angle / tyre forces / normal loads are per-step LOCALS in
  vrx_sim_step (D-S2b-7a), not state fields - scenarios use state-only
  observables (velocity, angular_velocity, position, wheel_speed, gear,
  rpm, suspension_length).
- MEASURED handling balance (2026-12-15, pinned in test_scenarios.c):
  K ~ +0.00095 rad/(m/s^2) near-neutral, speed-stable (6.9 and 10 m/s
  entries); steady corner R ~ 26.4-26.8 m at steer 1024 tu. The static
  friction-ellipse predictions (mild understeer, launch front saturation,
  rear-approaches-lock braking) did NOT materialize as slip - launch is
  torque-limited, braking keeps rear dev <= 0.062 m/s. Do not "fix"
  these; they are the frozen S2c/S2d character (no retune per D-S2e-4).
- Slide recipe A (D-S2c-6 validated): 144-tick accel entry (~12.7 m/s) +
  steer 740 tu + full throttle -> sustained friction-limited oversteer
  (wy 0.04 -> 0.65 rad/s, vx 0.05 -> 18.8 m/s, speed scrubs 14 -> 1 m/s).
  A full-throttle spin ends in a ground-loss rollover (py < 0.30) at
  tick 253 and fx32 saturation at tick 286 - keep slide windows bounded
  (the test uses 210 ticks). Brake-into-corner recipes stop cleanly (no
  sustained slide) - rejected for the scenario.
- Corner runs hit a ground-loss artifact zone at t_c ~ 6 s (suspension
  limits); steady windows end 1.5 s before it.
- C_alpha = 40 kN/rad VALIDATED (D-S2c-6); do not retune S2c. fx_req
  drives m_eff = I_w/r_w^2 = 13.33 kg (D-S2c-3). fx_turn: compare with
  turn_signed/turn_diff, never raw. V_LOW = 2 m/s blend (D-S2c-5).
- S2d-1 pinned values: 6 s throttle 27.03 m/s / 89.8 m; shifts 1->2->3->4
  at ticks 179/303/533 (16.6/24.8/32.9 m/s); 60 s asymptote 38.18 m/s,
  gear 4; brake hold zeroes vz exactly; top speed force-limited ~38 m/s.
- Probe build line (for future throwaway probes): "C:/Users/admin/tools/
  vrx-toolchain/zig-cc.bat" -Iengine <probe> engine/core/*.c engine/math/*.c
  engine/physics/*.c -o build/x.exe (zig-cc not on PATH; -fsyntax-only
  cross-compiles fail - compile .o). Probe outputs: bash /tmp =
  C:\Users\admin\AppData\Local\Temp (use cygpath -w for read_file).
- Test helpers (speed_mps/gear_of/turn_signed/mkfx) are file-local statics;
  test_scenarios.c has its own copies (self-contained suite style).
- Test-suite registration: extern const vrx_test_case vrx_X_tests[] +
  vrx_X_count in test_main.c + source added to the vrx_tests list in
  CMakeLists.txt. Runner prints cumulative check counts per suite.

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=124160.
  Session 8: ~46% at the midpoint (20:30); startup reads dominate early.
  Do the handoff write at 65%.

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action": S2e wrap-up - review the
   remaining S2e checklist items (PC integration via S2e-a?; spec 14 view
   deferred to S3 per D-S2e-4), decide M2 exit with the user (criteria
   mechanically met: 4 scenarios deterministic, no saturation, ctest
   green, 9 suites / 160708 checks), then S3 kickoff (task doc + decision
   pass). Bounded reads: this file + the task doc S2e section +
   D-S2e-2/3/4 at the END of DECISIONS.md. Do not retune S2c/S2d; they
   are landed, validated and green.
Current task: S2e wrap-up / M2 exit decision, then S3 kickoff.