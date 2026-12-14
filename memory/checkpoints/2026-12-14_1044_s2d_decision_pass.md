# Checkpoint - 2026-12-14 10:44 - S2d - decision pass

Status: S2d no-code DECISION pass complete (D-S2d-1..D-S2d-9); no code
edits; tree green at handoff; next slice = S2d-1 drivetrain core.

## Done
- Session-start verification: HEAD f0039bb, tree clean (only untracked
  patch_context_tool.py), build up to date, ctest 1/1 green, context 24.7%.
- S2d pre-decision audit: no test references VRX_SIM_MAX_THRUST/MAX_BRAKE
  (retirement breaks no test at compile time); platforms/pc/main.c is the
  only external consumer; mapped every test that pins driving feel.
- Decision pass recorded in memory/DECISIONS.md:
  - D-S2d-1: fx_req interface kept; torque -> force (T_wheel/r_w) in the
    new engine/physics/vrx_drivetrain module; vrx_phys_tyre_solve UNCHANGED.
  - D-S2d-2: torque curve (800,150) (3500,250) (5500,250) (6500,170) N*m,
    rpm clamped, throttle linear, no rev cut, no engine braking.
  - D-S2d-3: AWD kept; front/rear torque split 0.529/0.471 (D-S2c-4);
    open diff per axle.
  - D-S2d-4: 5-speed AT [3.0 2.0 1.5 1.0 0.75], FD 3.5; up >= 5500,
    down <= 2000 rpm; instantaneous; kinematic rpm, idle floor 800; new
    fx32 gear field; top speed ~38 m/s force-limited in 4th.
  - D-S2d-5: brake 12000 N total, opposes vz, zero below 0.25 m/s;
    static hold (vz=0, wheels locked) between integration phases.
  - D-S2d-6: v>=0 clamp retired; reverse only via external force.
  - D-S2d-7: steering = rate-limited rack (clamp +/-8192 tu, slew
    512 tu/tick) in S2d-2; column dynamics deferred.
  - D-S2d-8: module boundary (vrx_drivetrain.[ch]); retire
    VRX_SIM_MAX_THRUST/MAX_BRAKE; drag stays chassis-level.
  - D-S2d-9: test re-pin list + slice plan (S2d-1 drivetrain, S2d-2 rack).
- CURRENT_STATE.md rewritten (active task = S2d-1, exact next action).

## In progress
- Nothing. Handoff write executed per PROTOCOL v5 (context 59.26% after
  the decision pass; S2d-1 needs a fresh window to finish green).

## Next action
Create engine/physics/vrx_drivetrain.h/.c per D-S2d-1..D-S2d-5 and wire
it into vrx_sim_step (see CURRENT_STATE.md "Active task / Next action").

## Open questions / blockers
- None. The decision pass settled every DECIDE candidate listed in the
  task doc (torque curve, shift points, differential, brake model) plus
  steering scope and the clamp retirement.

## Verify
- "C:\Program Files\CMake\bin\cmake.exe" --build build  (up to date)
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build  (1/1 passed)
- git log --oneline -3 / git status --short  (clean except
  patch_context_tool.py)