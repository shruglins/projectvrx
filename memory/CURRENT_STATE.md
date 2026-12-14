# CURRENT_STATE - Project VRX

Last updated: 2026-12-14 22:19 (session 7)

## Where we are
S2e decision pass DONE (2026-12-14 22:16): D-S2e-2/3/4 in DECISIONS.md
settle all three S2e-b DECIDE candidates - scenario definitions (4 M2-exit
scenarios + 1 balance test in a NEW tests/test_scenarios.c, zero engine
code, state-only observables, measured-then-pinned bands), handling
balance = characterize + pin + document with NO retune of frozen S2c/S2d
(spec 8.5 scoped; power oversteer unreachable with the frozen front-biased
split -> backlog), full spec 14 debug view deferred to S3. Task doc S2e
updated to [~]. Tree verified green at session start (ctest 1/1, 11 suites /
155908 checks on 5a81712; tree clean except untracked patch_context_tool.py).
Context note: this session hit 72% mostly on startup reads (DECISIONS.md is
40 KB) - next session reads BOUNDED: this file + docs/tasks/S2_vehicle_sim.md
S2e section + the D-S2e-2/3/4 entries at the END of DECISIONS.md only.

## Active task / Next action
S2e lean item (b) implementation slice S2e-b-1 (D-S2e-2 slice plan):
1. Write ONE probe tools/probe_s2e.c (scratch; delete after use) covering
   all measurements: (a) 10 s full-throttle accel from rest (speed,
   distance, gear per second); (b) brake from ~27 m/s cruise (decel, stop
   time/distance, rear wheel_speed vs velocity[2]); (c) steady corner at
   TWO entry speeds, steer 1024 tu, throttle 0 (ay, radius, steady yaw
   band -> understeer gradient); (d) slide recipe A: ~13 m/s + steer 740 tu
   + full throttle (D-S2c-6 validated), recipe B: brake-into-corner - keep
   the more robust, note the divergence observables (yaw rate, |vy|, speed
   scrub) and when they trigger; (e) launch wheelspin check: per-wheel
   wheel_speed vs velocity[2] for the first ~2 s.
2. Write tests/test_scenarios.c per D-S2e-2: scenario_accelerate,
   scenario_brake, scenario_corner, scenario_slide,
   handling_balance_steady_state; register suite "scenarios" in
   test_main.c; pin the probe-measured values with dated comments.
3. Build + ctest green (expect 12 suites).
4. Docs fold-in: docs/physics.md (S2e scenario + handling-balance
   characterization section; add the S2d drivetrain summary if missing) +
   docs/sim_harness.md (scenario-suite conventions).
5. Delete the probe; checkpoint; memory commit.

## Backlog (D-S2d-10 + D-S2e-2/3/4 additions)
- S2d-2 rate-limited steering rack (D-S2d-7); full D-S2d-9 test battery.
- Power-oversteer/balance retune pass (rear-biased split or torque
  vectoring candidate) - post-M2 (D-S2e-3).
- Per-surface mu + grass; suspension/uneven-track response (S3 track).
- Runtime setup parameters (post-M2).
- Full spec 14 debug view + HUD (S3; D-S2e-4 - needs engine plumbing).
- Add -Wall -Wextra -Werror to the `vrx` exe CMake target (D-S2e-1).

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expect 1/1 PASS; now 11 suites / 155908 checks; 12 suites after S2e-b-1)
- git log --oneline -3 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py)

## Key facts learned (don't re-derive)
- Steering is PASS-THROUGH (vrx_sim.c:96,138; rack deferred) - scenario
  steer values stay <= ~1024 tu (D-S2c-6 validated range).
- Slip angle / tyre forces / normal loads are per-step LOCALS in
  vrx_sim_step (D-S2b-7a), not state fields - scenarios use state-only
  observables (velocity, angular_velocity, position, wheel_speed, gear,
  rpm, suspension_length).
- Static balance predictions (D-S2e-3) - VERIFY by probe, never assume:
  mild static understeer (front 53% load, equal C_alpha; D-S2c-6 fit
  suggests near-neutral effective gradient); power-on = front saturation
  (understeer push), power oversteer UNREACHABLE without retuning
  D-S2d-3; launch front brackets the friction circle (~2315 N fx_req vs
  ~2344 N budget/wheel); braking -> rear approaches lock first.
- Slide recipe validated (D-S2c-6): steer 740 tu + full throttle spins at
  the limit; a full-throttle spin can end in a rollover (pos_y -> -1.0),
  state stays finite - keep the slide window bounded.
- C_alpha = 40 kN/rad VALIDATED (D-S2c-6); do not retune S2c. fx_req
  drives m_eff = I_w/r_w^2 = 13.33 kg (D-S2c-3). fx_turn: compare with
  turn_signed/turn_diff, never raw. V_LOW = 2 m/s blend (D-S2c-5).
- S2d-1 pinned values: 6 s throttle 27.03 m/s / 89.8 m; shifts 1->2->3->4
  at ticks 179/303/533 (16.6/24.8/32.9 m/s); 60 s asymptote 38.18 m/s,
  gear 4; brake hold zeroes vz exactly; top speed force-limited ~38 m/s.
- Probe build line: "C:/Users/admin/tools/vrx-toolchain/zig-cc.bat" -Iengine
  <probe> engine/core/*.c engine/math/*.c engine/physics/*.c -o build/x.exe
  (zig-cc not on PATH; -fsyntax-only cross-compiles fail - compile .o).
- Test helpers (speed_mps/gear_of/turn_signed/mkfx) are file-local statics;
  test_scenarios.c gets its own copies (self-contained suite style).

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=122112.
  Session 7: 31.87% at start (22:08) -> 72.09% after the decision pass
  (22:19); startup file reads dominate. Do the handoff write at 65%.

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action": S2e-b-1 implementation slice -
   probe (tools/probe_s2e.c) + tests/test_scenarios.c + docs fold-in, per
   D-S2e-2/3/4 (decision pass DONE). Bounded reads: this file + the task
   doc S2e section + D-S2e-2/3/4 at the END of DECISIONS.md. Do not restart
   or retune S2c/S2d; they are landed, validated and green.
Current task: S2e lean (b) slice S2e-b-1 - scenario tests + handling
balance implementation, decision pass (D-S2e-2/3/4) already done.