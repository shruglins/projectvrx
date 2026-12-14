# CURRENT_STATE - Project VRX

Last updated: 2026-12-14 21:59 (session 6)

## Where we are
Milestone 2, S2e lean item (a) is DONE (commit d462914): platforms/pc/main.c
is now a keyboard PC driver + extended telemetry (gear/rpm) replacing the
scripted demo - the PC iteration loop exists and was verified with a live
drive test (D-S2e-1). Driver-side only: zero engine changes, so the frozen
S2c/S2d physics carry zero regression risk. ctest green (1/1, 11 suites,
155908 checks). Tree clean except the intentionally-untracked
patch_context_tool.py.

## Active task / Next action
S2e lean, item (b) per D-S2d-10: scenario tests (accelerate/brake/corner/
slide) + handling balance (spec 8.5) - the Milestone 2 exit criterion.
Per PROTOCOL v5, start with a no-code decision pass settling the DECIDE
candidates in docs/tasks/S2_vehicle_sim.md (S2e section): scenario
definitions, handling-balance targets, debug-telemetry-view layout. The
full spec 14 debug view (forces, slip, normal loads) is a candidate S2e
item too. Docs updates (docs/physics.md, docs/sim_harness.md) fold into
S2e per the backlog.

## Backlog (D-S2d-10 - revisit after PC iteration starts)
- S2d-2 rate-limited steering rack (D-S2d-7; instant steering is enough for now).
- Full D-S2d-9 test battery beyond the 3 minimal tests (drivetrain unit
  tests, reverse under external force, extended reset test).
- Docs updates (docs/physics.md, docs/sim_harness.md) fold into S2e.
- Add -Wall -Wextra -Werror to the `vrx` exe CMake target (only vrx_core/
  vrx_tests have them; D-S2e-1 verified strictness by manual compile).

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expect 1/1 passed, RESULT: PASS - 11 test(s), 155908 check(s),
  0 failure(s); last green run 2026-12-14 21:50 on d462914)
- git log --oneline -3 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py)
- Live drive check (optional): build/vrx.exe, hold W ~4 s -> speed climbs
  past 16 m/s with a 1->2 upshift; D steers right; Q quits.

## Key facts learned (don't re-derive)
- C_alpha = 40 kN/rad VALIDATED plausible (D-S2c-6): skidpad linear region
  matches the bicycle prediction within 0.3-8.6%. Do not retune S2c.
- fx_req interface semantics (D-S2c-3): fx_req drives a wheel of
  effective mass m_eff = I_w/r_w^2 = 13.33 kg; S2d feeds it torque/r_w.
- Pitch-coupled vertical tyre-force leak: KEEP (D-S2c-6); ground-plane
  constraint = S2e.
- fx_turn wrap: compare angles with turn_signed/turn_diff, never raw.
- Low-speed blend: V_LOW = 2 m/s (D-S2c-5), repro test exists.
- Idle creep RESOLVED (D-S2c-1 world-vertical suspension forces).
- Top speed under S2d is force-limited ~38 m/s in 4th (5th unreachable
  at placeholder drag c=2.0) - documented in D-S2d-4, not a defect.
- No test references VRX_SIM_MAX_THRUST/MAX_BRAKE by name (audit
  2026-12-14); platforms/pc/main.c is the only external consumer.
- S2d-1 measured values (pinned in test comments): 6 s full throttle
  27.03 m/s / 89.8 m; gear shifts 1->2->3->4 at ticks 179/303/533
  (16.6/24.8/32.9 m/s); 60 s asymptote v=38.18 m/s, z=2083.6 m, gear 4;
  brake hold zeroes vz exactly.
- S2e-a live drive test (2026-12-14, D-S2e-1): idle gear=1 rpm=800,
  ride height pos_y=0.452; W 4 s -> 20.7 m/s, upshift ~16.6 m/s; D 2 s ->
  right turn pos_x 0->19 m; Q clean exit. GetAsyncKeyState sees
  SendInput-injected keys (testable without a human at the keyboard).
- zig cc quirk: `-fsyntax-only` cross-compiles fail with a cache rename
  error; compile to a real .o instead. LSP/clang diagnostics on engine
  includes are false positives (no compile_commands.json).
- Probe build line (reuse pattern for future probes):
  "C:/Users/admin/tools/vrx-toolchain/zig-cc.bat" -Iengine <probe>
  engine/core/*.c engine/math/*.c engine/physics/*.c -o build/x.exe
  (zig-cc is NOT on PATH; the bat wrapper is the CMake compiler).

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=122112
  (measured 2026-12-14 20:33; 51.79% used at 21:59, re-measured right
  before this handoff write).

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action": S2e lean item (b) - scenario
   tests (accelerate/brake/corner/slide) + handling balance, starting with
   the no-code decision pass (D-S2d-10 + PROTOCOL v5). Do not restart or
   retune S2c/S2d; they are landed, validated and green.
Current task: S2e lean (b): scenario tests + handling balance (Milestone 2
exit), decision pass first.