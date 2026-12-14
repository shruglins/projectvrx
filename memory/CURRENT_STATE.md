# CURRENT_STATE - Project VRX

Last updated: 2026-12-14 20:40 (session 5)

## Where we are
Milestone 2, S2d-1 is FINAL (commit 876597c): the 5 stale S1c-era bands
are re-pinned with probe-measured values + dated comments, the 3 minimal
S2d-10 tests landed (brake hold, launch, gear progression), and the tree
is GREEN (11 suites, 155908 checks, 0 failures). The probe is deleted
after use. S2d-lean (D-S2d-10) is in effect: minimal path to S2e/S3; the
full D-S2d-9 battery and the S2d-2 rack are backlog. S2c stays frozen
(D-S2c-6); tyre_solve and the fx_req interface are unchanged by S2d
(D-S2d-1).

## Active task / Next action
S2e lean, item (a) per D-S2d-10: keyboard PC driver + extended telemetry
(gear/rpm/speed) in platforms/pc/main.c, replacing the scripted demo -
the PC iteration loop. Then item (b): scenario tests (accelerate/brake/
corner/slide) + handling balance.

## Backlog (D-S2d-10 - revisit after PC iteration starts)
- S2d-2 rate-limited steering rack (D-S2d-7; instant steering is enough for now).
- Full D-S2d-9 test battery beyond the 3 minimal tests (drivetrain unit
  tests, reverse under external force, extended reset test).
- Docs updates (docs/physics.md, docs/sim_harness.md) fold into S2e.

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expect 1/1 passed, RESULT: PASS - 11 test(s), 155908 check(s),
  0 failure(s); last green run 2026-12-14 20:39 on 876597c)
- git log --oneline -3 / git status --short (expect clean except the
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
- S2d-1 measured values (probe_s2d1, 2026-12-14; pinned in test comments):
  6 s full throttle 27.03 m/s / 89.8 m; gear shifts 1->2->3->4 at ticks
  179/303/533 (16.6/24.8/32.9 m/s = the D-S2d-4 5500 rpm shift speeds);
  60 s asymptote v=38.18 m/s, z=2083.6 m, gear 4; brake hold zeroes vz
  exactly (brake-only and brake+throttle); rolling brake reaches vz=0.0.
- Probe build line (probe deleted; reuse pattern for future probes):
  "C:/Users/admin/tools/vrx-toolchain/zig-cc.bat" -Iengine <probe>
  engine/core/*.c engine/math/*.c engine/physics/*.c -o build/x.exe
  (zig-cc is NOT on PATH; the bat wrapper is the CMake compiler).

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=122112
  (measured 2026-12-14 20:33, 36% used at session start).

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action": S2e lean item (a) - keyboard
   PC driver + telemetry (gear/rpm/speed) in platforms/pc/main.c
   replacing the scripted demo, per D-S2d-10. Do not re-litigate the
   decision pass; S2c is landed, validated and green - do not restart or
   retune it.
Current task: S2e lean (a): keyboard PC driver + extended telemetry
(gear/rpm/speed) in platforms/pc/main.c, replacing the scripted demo.
