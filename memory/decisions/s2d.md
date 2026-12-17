## S2d decision pass (2026-12-14 10:30)

No-code DECISION pass for S2d (drivetrain and steering, ROADMAP.md:128,
spec 8.4) per PROTOCOL v5. Pre-decision audit: no test references
VRX_SIM_MAX_THRUST/MAX_BRAKE by name (retiring them breaks no test at
compile time); platforms/pc/main.c is the only consumer outside the engine.
Tests that pin the current driving feel (re-pin list in D-S2d-9).
S2c is frozen: tyre parameters, blend, sign conventions, fx_req interface
semantics stay as landed (D-S2c-6).

## D-S2d-1 - drivetrain plugs into the existing fx_req force interface; vrx_phys_tyre_solve unchanged (2026-12-14)

Decision: S2d does not modify vrx_phys_tyre_solve or the fx_req interface.
The drivetrain computes per-wheel engine/brake torque requests and converts
them to contact-patch equivalent forces fx_req = T_wheel / r_w BEFORE
calling tyre_solve. The D-S2c-3 backwards-Euler wheel dynamics already treat
fx_req as the force driving a wheel of effective mass m_eff = I_w / r_w^2
= 13.33 kg (K = r_w^2 / I_w = 0.075 1/kg): m_eff * u_dot = fx_req - Fx with
Fx = C_x * s the reaction on the chassis. The torque-to-force conversion
lives in the new engine/physics/vrx_drivetrain module (outside the engine).
Rationale: the tyre solve and wheel dynamics are validated (D-S2c-6) and
the fx_req contract (D-S2c-3) already anticipates exactly this ("S2d
replaces the source with drivetrain torque" - the source, not the
interface). Zero engine change = zero regression risk to the skidpad bands
and the blend test. Wheel rotational inertia appears naturally as effective
mass: wheelspin, launch and brake lock emerge from the existing dynamics +
friction circle with no new state.
Range check: max drive fx_req per wheel = T_peak * ratio_1 / r_w / 2 =
250 * 10.5 / 0.3 / 2 = 4375 N (raw 2.87e8 < 2^31); max brake per wheel
3174 N; net |fx_req| <= 7549 N - all comfortably inside fx32.

## D-S2d-2 - engine torque curve: piecewise linear, 4 points, rpm clamped; no rev-limiter cut; no engine braking yet (2026-12-14)

Decision: curve points (rpm, N*m): (800, 150), (3500, 250), (5500, 250),
(6500, 170). Idle 800 rpm, redline 6500 rpm. Evaluation: clamp rpm to
[idle, redline], piecewise-linear interpolation (3 segments), throttle
scales torque linearly (throttle = 0 -> 0 N*m). Above redline: hold T(6500)
= 170 N*m (no rev-limiter torque cut). No engine braking - spec 8.4 lists
it under "later".
Rationale: spec 8.4 requires a curve; piecewise linear is fx32-safe (one
fx32_div per segment with constant nonzero denominators, one fx32_mul
each), needs no LUT, and the shape is a simcade placeholder: a 150 -> 250
N*m ramp up to the 3500 plateau, 250 plateau through the shift point
(5500), mild taper to 6500. Peak force 250 N*m * 10.5 (1st) / 0.3 =
8750 N total wheel force brackets the retired S1c placeholder thrust
(8000 N), keeping launch/accel feel in the validated range. All raw values
< 2^31 (250 N*m = 16384000; 6500 rpm = 425984000).

## D-S2d-3 - layout: AWD kept; front/rear torque split = static axle loads 53/47; open diff per axle (2026-12-14)

Decision: keep all-four-wheel drive (continuity with the S2c drive split).
Front/rear torque split proportional to the static axle loads: front 0.529,
rear 0.471 (the D-S2c-4 lever-rule split - same rationale: cancels the yaw
couple from the off-centre CoM during straight-line acceleration, keeping
the car straight without steering input). Differential approximation =
open: equal torque (hence equal fx_req at equal wheel radius) to both
wheels of an axle; wheel-speed difference is already free in the per-wheel
wheel_speed state. No torque vectoring / LSD / centre-diff control (spec
8.4 "later").
Rationale: the D-S2c-4 yaw-couple cancellation is validated (straight-line
tests stay straight); the static-load split is the same ratio, now applied
to torque instead of the placeholder force. An open diff is the minimal
model consistent with the existing per-wheel wheel_speed state; locked /
spooled diffs would add state and modes for no S2d exit requirement.

## D-S2d-4 - gearbox: 5-speed AT, ratios [3.0 2.0 1.5 1.0 0.75], final drive 3.5; upshift >= 5500, downshift <= 2000 rpm; instantaneous; kinematic rpm with idle floor (2026-12-14)

Decision: gear ratios fx32-exact: 3.0, 2.0, 1.5, 1.0, 0.75 (raw 196608,
131072, 98304, 65536, 49152); final drive 3.5 (229376). Total ratios
10.5, 7.0, 5.25, 3.5, 2.625. Gear state: new fx32 field vrx_vehicle_state.gear
(spec 8.1's struct is non-exhaustive; spec 8.4 requires gear state); reset
-> 1. Shift logic per tick: if rpm >= 5500 && gear < 5 -> gear + 1; elif
rpm <= 2000 && gear > 1 -> gear - 1 (at most one change per tick). Shifts
are instantaneous, no torque interruption, no shift duration (placeholder;
spec 8.4 "later" covers refinements). Engine rpm: kinematic from the mean
wheel speed, rpm = max(idle 800, v_mean / r_w * ratio_total * 60 / (2*pi));
no torque-converter slip model (the idle floor keeps the rpm display sane
at standstill; launch torque = curve(idle) * ratio). Throttle-plate torque,
not throttle-based shift scheduling.
Rationale: ratio steps are wide enough that hunting is impossible (after an
upshift at 5500: 1st->2nd lands at 3667 rpm > 2000; after a downshift at
2000: 4th->3rd lands at 2857 < 5500 - verified pairwise for all
transitions). Kinematic rpm is the minimal consistent choice (a converter
adds slip state for no exit requirement); wheelspin naturally shows up as
raised rpm. Shift speeds at 5500 rpm: 16.5 / 24.7 / 32.9 / 49.4 m/s.
Force equilibrium vs drag c = 2.0: 3rd gear equilibrium 46.8 m/s > 32.9
shift point -> upshifts; 4th gear equilibrium 38.2 m/s < 49.4 -> the car
settles at ~38 m/s (137 km/h) in 4th; 5th is effectively unreachable at
placeholder drag (documented; drag rework is the S2e aero pass). Top speed
is force-limited, not rpm-limited - M2 has no top-speed requirement.
Range: kinematic rpm at reachable states <= ~7000 (raw < 2^31); even an
extreme 1st-gear wheelspin at 30 m/s gives 10026 rpm - still inside fx32.

## D-S2d-5 - brake model: per-wheel brake force request opposing vz, zero below 0.25 m/s; static hold at rest replaces the retired clamp (2026-12-14)

Decision: brake capability 12000 N total (the value retired from
VRX_SIM_MAX_BRAKE, now a drivetrain constant), split front/rear 53/47
(D-S2d-3), per wheel x 1/2 (open diff). Request sign opposes vz; zero when
|vz| <= V_EPS_BRAKE = 0.25 m/s (per-tick speed change at max brake =
12000 / 1200 / 60 = 0.167 m/s - the epsilon brackets the overshoot).
Static hold: brake > 0 && |vz| <= V_EPS_BRAKE -> between the integration
phases set vz = 0 and wheel_speed[i] = 0 (wheels locked; models the
contact-patch static friction that holds the car on flat ground - no grade
until S2e, no reverse gear, D-S2c-1 exact equilibrium). The hold applies
regardless of throttle (brake wins at rest - matches brake-standing). Drive
and brake requests sum per wheel (net = drive - brake). The friction circle
caps delivered brake force inside tyre_solve; with front bias + load
transfer the rear wheels approach lock first under max brake - realistic
and stable (capped force, ~8.5 m/s^2 deceleration).
Rationale: "held / reversed via tyre" (task doc S2d): the force on the car
is still the tyre force Fx = C_x * s capped by the friction circle - the
brake never applies chassis-level force. A pure request model without the
hold cannot hold the car at rest: the C_x model has no static-friction band
(D-S2c-1's analysis), so brake torque at standstill would spin the wheels
backwards and push the car backwards - the hold is the minimal fix, the
same role the retired clamp played, now conditional on brake and at wheel
level. Limitation (documented): the hold absorbs small external forces at
rest (unlimited static friction); S2e grades/scenarios must revisit.

## D-S2d-6 - v>=0 clamp retired; reverse impossible by construction in S2d scenarios (2026-12-14)

Decision: retire the placeholder clamp in vrx_sim_step (and the stale
comment in vrx_phys_integrate_positions). Reverse cannot arise from the
drivetrain: no reverse gear (drive torque always >= 0 forward), brake hold
at rest, brake opposes vz (pushes forward if the car somehow moved
backwards), D-S2c-1 exact static equilibrium. The car can move backwards
only under an external test force (documented new behaviour - pinned by a
test). Drag sign handling under reverse is verified in the slice (drag must
oppose motion).
Rationale: the clamp was an S1c placeholder artefact (task doc: "retired in
S2d"); its original job (absorbing the ~53 N rearward residual) was already
done by D-S2c-1/D-S2c-6. Retiring it makes the step a pure function of
forces again and lets tests pin real reverse behaviour.

## D-S2d-7 - steering: rate-limited rack in S2d-2; column dynamics deferred (2026-12-14)

Decision: steering command = clamp(input->steering, +/-8192 tu) (+/-45 deg
front-wheel angle - generous; real max steer ~30-40 deg); vehicle.steering_angle
state moves toward the command at <= 512 tu/tick (~0.27 s from 0 to full
lock, ~169 deg/s front-wheel - a fast real input). On arrival state ==
command exactly. No column inertia / driver torque / aligning torque /
compliance (deferred - spec 8.4 "later" class; S2e candidate).
Rationale: resolves the ROADMAP S2d heading ("Drivetrain and steering")
vs the task doc's S2d list (drivetrain only) and D-S2c-2 ("Full rack /
column dynamics remain S2d") at minimal risk: steady-state behaviour is
unchanged (the skidpad linear region is untouched - the ramp only affects
the first ticks of step inputs; test-scale inputs <= 1024 tu arrive within
2 ticks), the rate limit is a real actuator constraint, ~15 lines + 1 test.
Full column dynamics are a feel refinement M2's exit does not need.

## D-S2d-8 - module boundary; constant retirement; drag stays (2026-12-14)

Decision: new engine/physics/vrx_drivetrain.[ch] with pure fx32 functions
(torque curve, kinematic rpm, gear selection, wheel-request assembly), no
I/O, no state (the harness owns state). vrx_sim.{c,h}: add the gear field;
retire VRX_SIM_MAX_THRUST / VRX_SIM_MAX_BRAKE; the harness stays thin
(calls the drivetrain, applies the hold between integration phases).
Quadratic drag (VRX_SIM_DRAG_C) stays chassis-level - the task doc's
"replace thrust/brake/drag" is read as thrust/brake (D-S2c-3 record: "the
quadratic drag stays chassis-level"; per-wheel/aero drag is the S2e pass).
Docs (docs/physics.md, docs/sim_harness.md) updated in-slice.

## D-S2d-9 - test ownership and slice plan (2026-12-14)

Re-pin in-slice (measure first, then pin, dated comments):
straight_line_invariants_unchanged (6 s speed/distance bands),
accel_monotonic_under_throttle (final band ~25-35 m/s),
sane_ranges_long_run (60 s speed ~37-39 m/s + distance ~1700-1900 m;
verify strict monotonicity at the force-equilibrium asymptote - net force
~29 N at 38 m/s = ~26 raw units/tick, positive but thin).
Expected green without changes (verify): offcentre_force_* (zero input),
near_range_limits, idle_state_unchanged, input_clamping (ramp absorbs the
1024 tu step), system_determinism_mixed_inputs (steering 32768 -> clamped
to 8192, memcmp still bit-identical), determinism_bit_identical (hold
makes v = 0 exactly), system_weight_transfer + system_ground_tracking
(direction-only / band checks; transfer magnitudes shift slightly with the
8750 N peak), all S1a/S1b/S2b unit tests, the tyre blend test.
New: drivetrain unit tests (curve endpoints/segments, rpm hand-calc, gear
selection + no-hunt, fx_req assembly hand-calc, brake sign/epsilon) and
system tests (gear progression, brake hold: v = 0 exactly + z constant,
launch from rest, reverse under external force, steering ramp + limit);
extend the reset test (gear == 1).
Slices: S2d-1 = drivetrain core (green), S2d-2 = steering rack (green).
The skidpad regression microtask stays deferred to S2e (not a blocker per
CURRENT_STATE; the drive change retunes skidpad numbers anyway).

## D-S2d-10 - S2d-lean re-scope: minimal path to S2e/S3; full D-S2d scope to backlog (2026-12-14 20:14)

Decision (owner instruction): S2d proceeds in a lean scope so the car can
be driven and iterated on PC sooner; the full D-S2d-9 scope is demoted to
a backlog to revisit, not discarded.

In focus now:
1. Finalize S2d-1 (WIP in the tree, wip-committed): re-pin the 5 stale
   checks with probe-measured values + dated comments (tests/test_vehicle.c:84,156,158;
   tests/test_physics.c:474,477 - exactly the D-S2d-9 re-pin list), add the
   3 minimal tests (brake hold vz == 0 exactly, launch from rest, gear
   progression), build + ctest green, delete the probe after use.
2. Defer S2d-2 rate-limited steering rack (D-S2d-7): instant steering from
   S2c is enough for PC iteration; the rack returns as a feel refinement.
3. Defer the rest of the D-S2d-9 battery (drivetrain unit tests,
   reverse-under-external-force, extended reset test); docs updates fold
   into S2e.
4. S2e lean, two bites: (a) keyboard-driven PC driver + extended telemetry
   line (gear, rpm, speed) - the PC iteration loop; (b) scenario tests
   (accelerate/brake/corner/slide) + handling balance.
5. S3: renderer first (window/track/car drawn from sim state), then
   camera/HUD/track generation.

Backlog (revisit after PC iteration starts): S2d-2 rack; full D-S2d-9 test
battery; docs updates if not folded into S2e.

Rationale: the D-S2d decisions were already deliberately minimal (instant
shifts, no converter/engine braking, open diff) - the design is done and
the drivetrain code (~150 lines pure fx32) exists in the tree. The tree is
red only on the 5 stale S1c-era bands D-S2d-9 predicted; re-pinning them
is mechanical, not design work. The owner's goal is to start PC testing/
iteration sooner; deferring polish keeps the green-tree precondition (the
re-pins) while cutting the surface that does not gate driving. Mandatory-
tier tests (determinism, saturation) are never deferred; the re-pinned
bands pin the driving feel during the deferral.

