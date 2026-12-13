# CURRENT_STATE - Project VRX

Last updated: 2026-12-13 21:27 (shell clock)

## Where we are
Baseline session A is COMPLETE: the tree is GREEN (ctest 1/1, 11 tests)
and the S2c WIP is landed. The 2026-12-10 interrupted session had
committed a build-broken WIP (d9cbea3); 93e8520 adds the build fixes
(fx_atan2 include, tyre sign fix D-S2c-3, low-speed blend D-S2c-5) +
test_suspension call sites; 664c574 updates the 5 test expectations the
S2c tyres invalidated (all measured values; tunable bands marked for
re-pin). Scratch probes deleted (D-BASE-1).

What S2c now contains (landed, green):
- vrx_phys_tyre_solve (D-S2c-3): slip-angle Fy (-C_alpha*alpha,
  C_alpha = 40 kN/rad placeholder), slip-velocity Fx (C_x = 30
  kN/(m/s), backwards-Euler wheel speed), friction circle (mu = 1.0,
  squared comparison, conditional sqrt), low-speed blend (D-S2c-5,
  V_LOW = 2 m/s).
- World-vertical suspension forces (D-S2c-1); suspension_length wheel
  state field written (S2b leftover item 4 done).
- Axle-proportional drive/brake split (D-S2c-4); steering steers the
  front wheels (minimal steer lands in S2c, D-S2c-2).

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit has
  rotated repeatedly (115456 -> 120832 on 2026-12-13 21:27); the script
  is the source of truth. Latest reading: 79400 / 65.71% (soft threshold
  reached at baseline end - handoff write done).

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expected: 1/1 passed)
- git log --oneline -5 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py)

## Key facts learned (don't re-derive)
- S2c tyres limit yaw heavily vs rigid body: offcentre 3000 N test wy
  plateaus ~0.02 rad/s (rigid ~1.16); cornering test wy 0.11 rad/s after
  3 s (rigid ~4.8); near-range 16000 N wy -2.82 rad/s after 20 ticks
  (rigid ~-4.9). The tyre aligning moment balances the external moment.
  Whether C_alpha = 40 kN/rad is simcade-plausible is UNVALIDATED - it
  needs a steady-state cornering (skidpad) test.
- S2c drive force acts along the wheel fwd axis: with pitch != 0 a small
  vertical component leaks (Fx*sin(pitch), ~128 N peak; |vy| peak 0.0134
  m/s around tick 13 in the straight-line test). Candidate refinement:
  ground-plane-constrain the tyre force - decide in the validation pass.
- fx_turn wrap: compare angles with turn_signed/turn_diff, never raw <=
  bounds (caused 2 of the 5 stale checks).
- Low-speed blend: without it, a 2-tick limit cycle flips vyaw/wz/vx sign
  every tick at ~0.5 m/s (measured); with V_LOW = 2 m/s loop gain ~0.6
  everywhere. No dedicated reproducing test yet.
- Idle creep (S2b leftover): NOT yet verified whether tyre shear fixes
  it; idle_state_unchanged passes either way (bound allows creep).

## Remaining work (S2c validation pass, then S2d)
The assessment's S2c-1/2/3 implementation slices were overtaken by events
- the interrupted session implemented the tyre model wholesale. What is
left is validation/tuning:
1. Steady-state cornering (skidpad) test: measure whether cornering
   stiffness 40 kN/rad gives plausible cornering; retune if needed, then
   RE-PIN the 5 updated test bands (marked in test_physics.c /
   test_vehicle.c comments).
2. Low-speed blend reproducing test (microtask; the blend has no repro
   test of its own).
3. Idle-creep check: does tyre shear resolve it or not? (S2b leftover;
   decide keep-or-document.)
4. Tyre-force direction: ground-plane-constrain Fx/Fy or keep the
   pitch-coupled leak? (vy finding above.)
Then S2d (drivetrain) per ROADMAP.

## Active task
S2c validation pass (items 1-4 above), sized to finish green in one
session; if the skidpad retune moves numbers, re-pin the marked bands in
the same session (test ownership rule, PROTOCOL v5).

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Active task": S2c validation pass (skidpad
   test, blend repro test, idle-creep check, tyre-force direction). Do
   not restart S2c implementation - it is landed and green.
