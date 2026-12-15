# CURRENT_STATE - Project VRX

Last updated: 2026-12-15 21:58 (session 9)

## Where we are
M2 EXIT DECLARED - S2 CLOSED (2026-12-15, D-S2e-5, owner-approved).
S2e wrap-up done: task doc + ROADMAP reconciled and ticked (S2a-S2e
[x], S2 [x], commit 8da800e); D-S2e-5 appended to DECISIONS.md;
checkpoint memory/checkpoints/2026-12-15_2158_s2e-wrapup_m2-exit.md;
memory commit follows this file. Tree green at close: 9 suites / 70
tests / 160708 checks, 0 failures (harness_selftest, fixed, trig,
vec3, mat3, vehicle, physics, suspension, scenarios). M2 exit
evidence: accelerate/brake/corner/slide scenarios (b72d885)
deterministic, no fx32 saturation; handling balance K ~ +0.00095
rad/(m/s^2), near-neutral, pinned. Spec 14 debug view deferred to S3
(D-S2e-4); steering rack + full D-S2d-9 battery in backlog (D-S2d-10).

## Active task / Next action
S3 kickoff (spec Milestone 3 - PC renderer and track):
1. Create docs/tasks/S3_pc_renderer.md task list (split candidates per
   ROADMAP: renderer / track generation / camera / HUD; lean order
   renderer-first per D-S2d-10 - window + track + car drawn from sim
   state).
2. Run the no-code decision pass (PROTOCOL v5) settling every DECIDE
   candidate in one go before any code. Scope candidates from backlog:
   spec 14 debug view/HUD (D-S2e-4), track format integration,
   per-surface mu, camera, setup params. S3 exit (ROADMAP): a complete
   playable lap on the test circuit (Prototype 01, spec section 14).
3. S4-S6 deferred (Saturn / racing / 32X).
Bounded reads for the next session: this file + ROADMAP.md S3 section
+ DECISIONS.md (D-S2d-10, D-S2e-3/4/5). Do not reopen S2 scope; do
not retune S2c/S2d (frozen, validated, green).

## Backlog (carried; not blocking M2)
- Full spec 14 debug view + HUD (S3; D-S2e-4 - needs engine plumbing;
  slip/forces/loads are per-step locals, D-S2b-7a).
- Steering rack: rate-limited rack (D-S2d-7); full D-S2d-9 test battery.
- Per-surface mu + grass; suspension/uneven-track response (S3 track).
- Power-oversteer/balance retune candidate - ONLY if a later milestone
  wants stronger tuning (measured K near-neutral, D-S2e-3).
- Runtime setup parameters (post-M2).
- Add -Wall -Wextra -Werror to the `vrx` exe CMake target (D-S2e-1).
- Housekeeping (optional): curate durable DECISIONS.md items into the
  ROADMAP decision log (protocol: separate edit at milestone end).

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expect 1/1 PASS; 9 suites / 70 tests / 160708 checks)
- git log --oneline -3 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py)

## Key facts learned (don't re-derive)
- Steering is PASS-THROUGH (vrx_sim.c:96,138; rack deferred) - steer
  values stay <= ~1024 tu (D-S2c-6 validated range).
- Slip angle / tyre forces / normal loads are per-step LOCALS in
  vrx_sim_step (D-S2b-7a), not state fields - scenarios use state-only
  observables (velocity, angular_velocity, position, wheel_speed,
  gear, rpm, suspension_length).
- MEASURED handling balance (2026-12-15, pinned in test_scenarios.c):
  K ~ +0.00095 rad/(m/s^2) near-neutral, speed-stable (6.9 and 10 m/s
  entries); steady corner R ~ 26.4-26.8 m at steer 1024 tu. The static
  friction-ellipse predictions did NOT materialize as slip - launch is
  torque-limited, braking keeps rear dev <= 0.062 m/s. Do not "fix"
  these; frozen S2c/S2d character (no retune per D-S2e-3).
- Slide recipe A (D-S2c-6 validated): 144-tick accel entry (~12.7 m/s)
  + steer 740 tu + full throttle -> sustained friction-limited oversteer
  (wy 0.04 -> 0.65 rad/s, speed scrubs 14 -> 1 m/s). Full-throttle spin
  ends in ground-loss rollover (py < 0.30) at tick 253 - keep slide
  windows bounded (test uses 210 ticks). Brake-into-corner recipes stop
  cleanly - rejected for the scenario.
- Corner runs hit a ground-loss artifact zone at t_c ~ 6 s (suspension
  limits); steady windows end 1.5 s before it.
- C_alpha = 40 kN/rad VALIDATED (D-S2c-6); do not retune S2c. fx_req
  drives m_eff = I_w/r_w^2 = 13.33 kg (D-S2c-3). fx_turn: compare with
  turn_signed/turn_diff, never raw. V_LOW = 2 m/s blend (D-S2c-5).
- S2d-1 pinned values: 6 s throttle 27.03 m/s / 89.8 m; shifts 1->2->3->4
  at ticks 179/303/533 (16.6/24.8/32.9 m/s); 60 s asymptote 38.18 m/s,
  gear 4; brake hold zeroes vz exactly; top speed force-limited ~38 m/s.
- Probe build line (throwaway probes): "C:/Users/admin/tools/
  vrx-toolchain/zig-cc.bat" -Iengine <probe> engine/core/*.c
  engine/math/*.c engine/physics/*.c -o build/x.exe (zig-cc not on
  PATH; -fsyntax-only cross-compiles fail - compile .o).
- Test helpers (speed_mps/gear_of/turn_signed/mkfx) are file-local
  statics; test_scenarios.c has its own copies (self-contained style).
- Test-suite registration: extern const vrx_test_case vrx_X_tests[] +
  vrx_X_count in test_main.c + source in the vrx_tests list in
  CMakeLists.txt.

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=124160.
  Session 9: ~60% at wrap-up (21:39); handoff write done this session.

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the
   verification commands in CURRENT_STATE.md). Reconcile memory first
   if it differs.
3. Resume from the recorded "Next action": S3 kickoff - create
   docs/tasks/S3_pc_renderer.md (task list + DECIDE candidates, lean
   renderer-first per D-S2d-10), then run the no-code decision pass
   before any code. Milestone 2 is CLOSED (D-S2e-5): do not reopen S2
   scope; backlog items are carried in this file. Bounded reads: this
   file + ROADMAP.md S3 section + DECISIONS.md D-S2d-10/D-S2e-3/4/5.
Current task: S3 kickoff (task doc + decision pass), M2 closed.