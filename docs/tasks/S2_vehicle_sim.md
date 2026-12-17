# S2 - Vehicle simulation  (spec Milestone 2)

Split into sub-subprojects, one per session. Each has its own task list,
dependencies, exit criterion and DECIDE candidates. Work through ONE per
session. Numeric conventions: docs/fixed_point.md, docs/coordinate_system.md.
Harness conventions: docs/sim_harness.md. Physics conventions: docs/physics.md.

Milestone 2 spans the whole of S2. Exit criterion (whole S2): accelerate,
brake, corner and slide in a physics test environment, deterministic, no
fx32 saturation, ctest green.

M2 EXIT: DECLARED 2026-12-15 (D-S2e-5, owner-approved) - exit criteria
verified met at close (tests/test_scenarios.c accelerate/brake/corner/
slide, deterministic, no fx32 saturation, ctest green: 9 suites / 70
tests / 160708 checks). S2 closed. See memory/decisions/s2e.md D-S2e-5.

---

## S2a  Rigid-body chassis integration                     [x]  (2026-12-08)
Task list below. Dependencies: S1a/S1b/S1c done (fx32 core, vec3/mat3/trig,
60 Hz harness + placeholder physics + telemetry + determinism tests).

- [x] engine/physics/vrx_physics.[ch]: rigid-body chassis integration
      (force/moment accumulation -> state), fx32-only, deterministic, no I/O.
- [x] Power-consistent moment about the CoM from a world force + offset
      (generator form M = (Fy*rz-Fz*ry, Fx*rz-Fz*rx, Fx*ry-Fy*rx); NOT
      fx_vec3_cross - see docs/physics.md and the ROADMAP decision log).
- [x] Body-frame offset -> world transform on demand via S1b fx_mat3/fx_trig.
- [x] Semi-implicit Euler integration: velocity + angular velocity, then
      position + rotation (pre-update state used for force/moment eval).
- [x] Rotation update: angular velocity (rad/s) -> 16-bit turn units, fx_turn
      wrapping; Euler angles composed yaw<-omega_y, pitch<-omega_x, roll<-omega_z.
- [x] Diagonal inertia representation for pitch/roll (add pitch_inertia,
      roll_inertia to the spec 8.1 state; guaranteed non-zero defaults).
- [x] vrx_sim_step: replace the straight-line placeholder integrator with the
      rigid-body update; keep the placeholder thrust/brake/drag along +Z and
      the v>=0 no-reverse clamp (placeholder artefact, retired in S2d).
- [x] External test force/offset: kept in vrx_sim_state (world force +
      body-frame offset) with vrx_sim_set_external_force(); zero by default.
      Not on vrx_sim_input: keeps the step a pure function of (state, input)
      and avoids touching S1c input construction (ROADMAP decision log,
      2026-12-08).
- [x] Tests: moment signs (all axes) vs fp_ref; off-centre force -> expected
      yaw moment + car corners; straight-line accel/brake reproduces S1c;
      determinism bit-identical; no fx32 saturation (sticky flags + overflow build).
- [x] Docs: docs/physics.md (inertia units, integration order, moment formula,
      range limits). ROADMAP: S2a ticked + decision-log entries.

Exit criterion: rigid-body integration replaces the placeholder integrator; a
constant off-centre force produces the expected yaw moment and the car corners
in the sim; straight-line accel/brake still reproduces S1c behaviour (placeholder
constants unchanged until S2d); determinism tests still pass bit-identically;
ctest green; no fx32 saturation in any test scenario.

DECIDE candidates (recorded in the ROADMAP decision log):
- model fidelity: full 6DOF rotation vs planar + yaw; inertia representation
  for pitch/roll.
- integration scheme + operation order (semi-implicit Euler; pre vs post state).
- moment -> angular acceleration scaling (1/I divisions; which constants).
- rotation update: rad/s -> turn units, fx_turn wrapping, Euler composition.
- where physics code lives (engine/physics/ vs engine/core/).
- force application points / offset moments in S2a.
- fate of the S1c v>=0 clamp.

---

## S2b  Wheel contact points + simplified suspension        [x]  (2026-12-08)
Dependencies: S2a. Spec 8.3.
Status note (2026-12-08): engine machinery + unit tests complete (ROADMAP [x],
tests/test_suspension.c 8/8 green). Sub-items 1-2 done; item 3's consumer side
(tyre model) is S2c; item 4 (suspension length into the spec 8.1 wheel state)
and the accel/brake weight-transfer exit demo need the sim-level wiring
(vrx_sim_reset/_step), carried as the first follow-up action - see
memory/CURRENT_STATE.md "Next action".
- [x] Four wheel contact points (body-frame offsets -> world on demand).
- [x] Simplified suspension: spring/damper, travel limits, per-wheel normal load.
- [x] Normal load estimation feeding the tyre model (S2c) - landed via
      D-S2b-7a: the tyre solve consumes the same per-step load solve.
- [x] Suspension length into the spec 8.1 wheel state - landed in D-S2b-6
      (vrx_sim_reset records static lengths; every step writes
      suspension_length[] from the pre-update solve).
      (2026-12-15 M2-exit record reconciliation: both follow-ups landed.)
Exit: wheels track the ground plane, normal loads redistribute under accel/brake
(weight transfer preview), no fx32 saturation. Determinism preserved.
DECIDE: spring/damper constants; travel clamping; load estimate fidelity. Follow-up completion 2026-12-09: sim-level wiring done - reset places the car at the static equilibrium, step applies suspension forces + ground-level thrust/brake with the CG_HEIGHT lever arm (D-S2b-6/7); damper length-rate artifact fixed in engine + reference (D-S2b-8); system tests system_ground_tracking / system_weight_transfer / system_determinism_mixed_inputs added, all suites green. Item 4 (suspension length into the spec 8.1 wheel state) still pending S2c; tyre shear (creep fix) is S2c.

---

## S2c  Tyre forces                                          [x]  (2026-12-14, frozen)
Dependencies: S2b. Spec 8.2.
Status note (2026-12-15, M2-exit reconciliation): implemented wholesale in
the 2026-12-10 session (D-S2c-3), validated + frozen by D-S2c-6 (skidpad
within ~9% of the bicycle model in the linear region, blend reproducing
test, idle creep resolved, force direction kept). Doc boxes reconciled to
reality at M2 exit. C_alpha = 40 kN/rad VALIDATED - do not retune.
- [x] Slip angle + longitudinal slip per wheel (D-S2c-3).
- [x] Lateral force Fy = -C * slip_angle (D-S2c-3; sign fixed in 93e8520).
- [x] Longitudinal force from slip / drive-brake torque (D-S2c-3
      slip-velocity model; fx_req interface for S2d, D-S2d-1).
- [x] Fixed-point-safe friction circle (squared int64 comparison +
      conditional sqrt, D-S2c-3); per-surface mu DEFERRED to S3 track
      (D-S2e-3).
- [x] Apply per-wheel force + moment to the chassis (D-S2c-3, generator
      moment form, D-S2a).
Exit: a steered car at speed generates lateral force and yaws into the corner;
friction circle limits combined force; no fx32 saturation. Determinism preserved.
DECIDE: cornering stiffness; friction-circle approximation (squared vs lookup);
mu per surface; combined-slip handling.

---

## S2d  Drivetrain                                           [x]  (2026-12-14, S2d-lean, D-S2d-10)
Status note (2026-12-14 20:14, D-S2d-10): re-scoped lean per owner
instruction - focus is the minimal path to S2e/S3 (PC iteration): finalize
S2d-1 (re-pin the 5 stale bands + 3 minimal tests: brake hold, launch,
gear progression); the S2d-2 steering rack and the rest of the test battery
below are BACKLOG to revisit after PC iteration starts; docs fold into
S2e. The original task list is kept unchanged (backlog).
2026-12-15 (M2-exit reconciliation): S2d-1 finalized green (876597c); the
five feature boxes below are done per D-S2d-1..8 and ticked. Deferred
scope stays backlog (NOT discarded, D-S2d-10): steering rack (D-S2d-7),
full D-S2d-9 test battery.
Dependencies: S2a (retires the S1c placeholder thrust/brake). Spec 8.4.
- [x] Engine torque curve; engine_rpm state (D-S2d-2; kinematic rpm with
      idle floor, D-S2d-4).
- [x] Automatic 5-speed gearbox; gear selection (D-S2d-4; instantaneous
      shifts, no hunting).
- [x] Differential approximation; wheel torques (D-S2d-3; open diff per
      axle, 53/47 static-load split, fx_req = T_wheel / r_w, D-S2d-1).
- [x] Replace the S1c placeholder thrust/brake/drag with drivetrain + tyre
      forces (thrust/brake retired; quadratic drag stays chassis-level,
      D-S2d-8).
- [x] Retire the v>=0 clamp (D-S2d-6; brake hold at rest replaces it,
      D-S2d-5).
Exit: accelerate/brake through the gears; engine_rpm/gear sane; placeholder
constants retired; no fx32 saturation. Determinism preserved.
DECIDE: torque curve shape; shift points; differential model; brake model.

---

## S2e  Integration + PC test environment + debug telemetry  [x]  (2026-12-15, M2 exit declared)
Status note (2026-12-14 22:16, S2e decision pass D-S2e-2/3/4): lean order
confirmed - (a) keyboard PC driver + extended telemetry DONE (d462914,
D-S2e-1); (b) scenario tests + handling balance next: 4 M2-exit scenarios +
1 balance test in a new tests/test_scenarios.c (zero engine code,
state-only observables, measured-then-pinned bands); handling balance =
characterize + pin + document, NO retune of the frozen S2c/S2d (spec 8.5
scoped: power oversteer / grass / uneven track / setup params out of M2,
backlog); the full spec 14 debug view is deferred to S3 (needs engine
plumbing; M2 exit doesn't require it). Docs updates (docs/physics.md,
docs/sim_harness.md) fold into the (b) slice. DECIDE candidates below are
settled - see memory/decisions/s2e.md D-S2e-2/3/4.
Status note (2026-12-15, S2e-b-1 done): tests/test_scenarios.c landed with
5 tests (scenario_accelerate / brake / corner / slide +
handling_balance_steady_state), suite 'scenarios' registered; ctest green
(9 suites / 70 tests / 160708 checks, 0 failures). Zero engine code,
state-only observables, all bands measured-then-pinned 2026-12-15.
Handling balance characterized + pinned: K ~ +0.00095 rad/(m/s^2),
near-neutral with a trace of understeer (docs/physics.md; measured
deviations from the static predictions recorded in the test file header -
no launch wheelspin, no rear lockup, K ~10x milder than the static
friction-ellipse estimate). Slide = recipe A (steer 740 tu + full
throttle); brake-into-corner recipes measured robust but rejected (stop
cleanly, no sustained slide). Probe tools/probe_s2e.c deleted after use.
M2-exit scenario criteria met; remaining S2e items stay open (spec 14
view deferred to S3 per D-S2e-4).
Status note (2026-12-15, M2 exit): S2e CLOSED; Milestone 2 declared
exited (D-S2e-5, owner-approved). Exit evidence: tests/test_scenarios.c
(b72d885) - accelerate/brake/corner/slide deterministic, no fx32
saturation, ctest green (9 suites / 70 tests / 160708 checks,
0 failures); handling balance characterized + pinned (K ~ +0.00095
rad/(m/s^2), near-neutral, speed-stable). PC drive/steer environment =
S2e-a keyboard driver (d462914, live drive test verified). Spec 14 debug
view -> S3 (D-S2e-4); steering rack + full D-S2d-9 battery -> backlog
(D-S2d-10).
Dependencies: S2a-S2d. Spec 14, spec 8.5 handling characteristics.
- [x] Full vehicle integration on the PC platform; drive/steer test
      environment (S2e-a keyboard driver, d462914; live drive test
      verified 2026-12-14, D-S2e-1).
- [ ] Debug telemetry view (spec 14): forces, slip, normal load, gear, rpm
      - DEFERRED to S3 (D-S2e-4); not an M2-exit requirement. Shipped
      telemetry = driver line (speed + gear + rpm at 10 Hz, D-S2e-1).
- [x] Spec 8.5 handling characteristics (understeer/oversteer balance):
      steady-state balance characterized + pinned 2026-12-15 (M2 scope
      per D-S2e-3: characterized + pinned + documented); extended
      spec 8.5 (power oversteer, surfaces, setup) is backlog.
- [x] Scenario tests: accelerate, brake, corner, slide (Milestone 2 exit)
      (done 2026-12-15, S2e-b-1).
Exit (Milestone 2): accelerate, brake, corner and slide in a physics test
environment, deterministic, no fx32 saturation, ctest green.
DECIDE: telemetry view layout; scenario definitions; handling balance targets.
