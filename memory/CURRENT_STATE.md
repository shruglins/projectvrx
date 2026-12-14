# CURRENT_STATE - Project VRX

Last updated: 2026-12-14 20:14 (session 4)

## Where we are
Milestone 2, S2d - re-scoped to S2d-lean (D-S2d-10): a minimal path to
S2e/S3 so the car can be driven and iterated on PC sooner; the full
D-S2d-9 scope is kept as a backlog to revisit. The S2d-1 WIP (drivetrain
module + sim rewiring + probe) is committed as a wip commit; S2d-1 is NOT
final - see Active task. S2c stays frozen (D-S2c-6); tyre_solve and the
fx_req interface are unchanged by S2d (D-S2d-1).

## Active task / Next action
Finalize S2d-1, then S2e lean (D-S2d-10):
1. Build + run tools/probe_s2d1.c (build line in its header) and capture
   the measured values: straight-line bands, gear trace, 60 s asymptote,
   brake hold, launch, rolling brake.
2. Re-pin the 5 stale checks with measured values + dated comments (the
   exact D-S2d-9 re-pin list): tests/test_vehicle.c:84 (6 s accel band),
   :156 (top speed), :158 (60 s distance); tests/test_physics.c:474 (6 s
   speed), :477 (6 s distance). D-S2d-9 caveat: the 60 s asymptote
   monotonicity is thin (net force ~29 N at ~38 m/s).
3. Add the 3 minimal tests: brake hold (vz == 0 exactly + z constant at
   rest), launch from rest, gear progression. The rest of the D-S2d-9
   battery is backlog (D-S2d-10).
4. Build + ctest GREEN; delete the probe after use (protocol); commit
   "S2d-1 final" (re-pinned bands + minimal tests).
Then S2e lean (D-S2d-10): (a) keyboard PC driver + telemetry (gear/rpm/
speed) replacing the scripted demo - the PC iteration loop; (b) scenario
tests (accelerate/brake/corner/slide) + handling balance. S2d-2 rack:
backlog.

## Backlog (D-S2d-10 - revisit after PC iteration starts)
- S2d-2 rate-limited steering rack (D-S2d-7; instant steering is enough for now).
- Full D-S2d-9 test battery beyond the 3 minimal tests (drivetrain unit
  tests, reverse under external force, extended reset test).
- Docs updates (docs/physics.md, docs/sim_harness.md) fold into S2e.

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (before S2d-1 final: 3 red checks in test_vehicle.c + 2 in test_physics.c
  - the stale S1c-era bands, not bugs. After final: 1/1 passed, RESULT: PASS.)
- git log --oneline -5 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py)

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
- S2d-1 WIP compiles clean; the tree is red on exactly the 5 stale bands
  (verified 2026-12-14 20:14) - re-pin via probe_s2d1.c, no engine fix needed.

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=114944.

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Active task": finalize S2d-1 (re-pin the 5
   stale bands + add the 3 minimal tests) per D-S2d-10, then S2e lean.
   Do not re-litigate the decision pass; S2c is landed, validated and green
   - do not restart or retune it.
