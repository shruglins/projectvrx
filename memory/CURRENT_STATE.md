# CURRENT_STATE - Project VRX

Last updated: 2026-12-14 10:44 (session 3)

## Where we are
Milestone 2, S2d. The no-code DECISION pass is COMPLETE: D-S2d-1..D-S2d-9
are recorded in memory/DECISIONS.md - the full implementation contract
(torque curve, 5-speed AT gearbox, AWD open-diff split, brake model +
static hold, clamp retirement, rate-limited steering rack, module
boundary, test re-pin list, slice plan). S2c stays frozen (D-S2c-6);
tyre_solve and the fx_req interface are UNCHANGED by S2d (D-S2d-1).

Session 3 made NO code edits: context reached 59.26% after the decision
pass, and PROTOCOL v5 says a slice must finish green inside one context
window (65% soft: stop starting new multi-step operations). S2d-1 is the
first slice of a fresh window. Tree clean at handoff (HEAD f0039bb + the
memory commit below, only the intentionally-untracked
patch_context_tool.py).

## Active task / Next action
S2d-1 implementation (drivetrain core) per D-S2d-1..D-S2d-9:
1. Create engine/physics/vrx_drivetrain.h/.c (pure fx32, no state):
   torque-curve evaluation (D-S2d-2 points), kinematic rpm with idle
   floor (D-S2d-4), gear selection up>=5500/down<=2000 with no-hunt
   properties, per-wheel fx_req assembly = drive torque T(rpm)*ratio*
   split/r_w plus brake opposing vz, zero below V_EPS_BRAKE=0.25 m/s
   (D-S2d-5). Constants: ratios [3.0 2.0 1.5 1.0 0.75], FD 3.5, idle
   800, redline 6500, brake capability 12000 N, splits 0.529/0.471.
   Add the source to CMakeLists.txt.
2. vrx_sim.h: add fx32 gear to vrx_vehicle_state (reset -> 1); retire
   VRX_SIM_MAX_THRUST/VRX_SIM_MAX_BRAKE. vrx_sim.c: replace the
   placeholder thrust/brake block with drivetrain calls; apply the
   brake hold (vz=0, wheel_speed=0) between the integration phases;
   RETIRE the v>=0 clamp (D-S2d-6, also fix the stale comment in
   vrx_phys_integrate_positions); verify drag sign under reverse.
3. Tests (test ownership, D-S2d-9): measure first, then re-pin
   straight_line_invariants_unchanged, accel_monotonic_under_throttle,
   sane_ranges_long_run (dated comments; check the monotonicity
   asymptote); verify the expected-green list (offcentre_force_*,
   near_range_limits, idle_state_unchanged, input_clamping,
   system_determinism_mixed_inputs, determinism_bit_identical,
   system_weight_transfer, system_ground_tracking, blend test); add
   drivetrain unit tests + system tests (gear progression, brake hold
   v=0 exactly, launch from rest, reverse under external force);
   extend the reset test (gear == 1). Build + ctest GREEN.
4. Docs: docs/physics.md, docs/sim_harness.md. Update memory +
   checkpoint; tick ROADMAP S2d checklist items as they land.
Then S2d-2 (steering rack, D-S2d-7) as its own green slice.

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expected: 1/1 passed; suite prints RESULT: PASS, 0 failures)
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

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=114944.
  Session 3: 24.74% at start, 59.26% after the decision pass (10:31).

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Active task": S2d-1 implementation per
   D-S2d-1..D-S2d-9 in DECISIONS.md (drivetrain core; tyre_solve and the
   fx_req interface unchanged). Do not re-litigate the decision pass.
   S2c is landed, validated (D-S2c-6) and green - do not restart or
   retune it.
