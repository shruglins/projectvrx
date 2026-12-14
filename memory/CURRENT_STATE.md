# CURRENT_STATE - Project VRX

Last updated: 2026-12-14 09:33 (shell clock)

## Where we are
S2c is COMPLETE (implementation + validation pass). Tree GREEN: ctest 1/1,
physics suite 11 tests. The validation pass (D-S2c-6) answered all four
open items with NO retune and NO engine change:
1. Skidpad: C_alpha = 40 kN/rad plausible - linear-region ay matches the
   analytical bicycle model within 0.3-8.6%; the 5 bands pinned in 664c574
   STAY (no re-pin needed). Beyond the envelope the friction circle owns
   (car spins at the limit - physically correct).
2. Blend reproducing test landed: tyre_low_speed_blend_scales_fy (7e9991d),
   closes the D-S2c-5 OPEN.
3. Idle creep RESOLVED by D-S2c-1 world-vertical suspension forces:
   10 s zero-input drift 0.000000 m. Keep.
4. Tyre-force direction: KEEP wheel-axis application (D-S2c-2); the
   pitch-coupled vertical leak is bounded (|vy| peak 0.0134 m/s, decaying,
   33% margin to the 0.02 bound) and stays documented; ground-plane
   constraint deferred to S2e.

Commits this pass: 7e9991d (blend test) + the memory commit below.
Throwaway probes tools/probe_val*.c deleted after use (headers said so;
D-BASE-1 precedent). patch_context_tool.py stays intentionally untracked.

What S2c contains (landed, green):
- vrx_phys_tyre_solve (D-S2c-3): slip-angle Fy (-C_alpha*alpha,
  C_alpha = 40 kN/rad placeholder, validated plausible by D-S2c-6),
  slip-velocity Fx (C_x = 30 kN/(m/s), backwards-Euler wheel speed),
  friction circle (mu = 1.0, squared comparison, conditional sqrt),
  low-speed blend (D-S2c-5, V_LOW = 2 m/s, repro test landed).
- World-vertical suspension forces (D-S2c-1); suspension_length wheel
  state field written.
- Axle-proportional drive/brake split (D-S2c-4); steering steers the
  front wheels (D-S2c-2); tyre forces applied along wheel axes at the
  contact patch (direction decision D-S2c-6).

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=114944
  (2026-12-14 09:33). Latest reading: 83500 / 72.64% - SOFT THRESHOLD
  PASSED during this session; handoff write executed; no code edits after
  the threshold per PROTOCOL v5.

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expected: 1/1 passed; suite prints RESULT: PASS, 0 failures)
- git log --oneline -5 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py)

## Key facts learned (don't re-derive)
- C_alpha = 40 kN/rad VALIDATED plausible (D-S2c-6): skidpad linear region
  (steer 740 tu, |v| 3-13 m/s, ay 0.3-4.9 m/s^2) matches the steady-state
  bicycle prediction ay = delta/(L/v^2 + K) within 0.3-8.6%, radius steady
  35-36 m; measured slightly above the simple model (load transfer ignored
  there). Friction-circle envelope behaves (spin at the limit, scrub to
  stop at full throttle). Do not re-derive; do not retune without a reason.
- Pitch-coupled vertical tyre-force leak: DECIDED keep (D-S2c-6). |vy|
  peak 0.0134 m/s at tick 13 full throttle, decaying, saturated = 0.
  Ground-plane constrain = S2e work, not S2c.
- fx_turn wrap: compare angles with turn_signed/turn_diff, never raw <=
  bounds (caused 2 of the 5 stale checks).
- Low-speed blend: without it, a 2-tick limit cycle flips vyaw/wz/vx sign
  every tick at ~0.5 m/s; V_LOW = 2 m/s gives loop gain ~0.6. Repro test
  now exists (tyre_low_speed_blend_scales_fy).
- Idle creep: RESOLVED (D-S2c-6 item 3) - 10 s drift 0.000000 m; the
  D-S2c-1 world-vertical suspension force was the root fix, not tyre shear.
- A full-throttle spin at the limit can roll the car over (probe_val2:
  pos_y -> -1.0); state stays finite (no NaN/explosion). Roll/rollover +
  per-surface mu refinement belongs to S2e.

## Remaining work
S2c: DONE. Next stage: S2d - Drivetrain and steering (ROADMAP.md:128,
unchecked). Start with a no-code DECISION pass (PROTOCOL v5): settle the
DECIDE candidates (drivetrain torque source vs the S2c fx_req interface,
steering rack/column dynamics, retiring the no-reverse clamp per the S2c
notes in D-S2c-3/4) in one pass and record in DECISIONS.md before code.
Optional microtask (not a blocker): a permanent skidpad regression test
(the validation used throwaway probes; a small test pinning the
linear-region ay/pred ratio would protect S2d). At milestone end: curate
D-S2c-* into the ROADMAP decision log (existing rule).

## Active task
S2d (drivetrain and steering) per ROADMAP.md:128 - begin with the
no-code DECISION pass described above. S2c is landed, validated (D-S2c-6)
and green; do not restart or retune it.

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Active task": S2d (drivetrain and steering)
   per ROADMAP.md:128 - start with the no-code DECISION pass (PROTOCOL v5),
   then implementation. S2c is landed, validated (D-S2c-6) and green - do
   not restart or retune it.
