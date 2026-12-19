# Simulation harness conventions

STATUS: agreed in subproject S1c (2026-12-07). Implementation:
`engine/core/vrx_sim.h/.c` (engine), `platforms/pc/main.c` (PC driver),
`tests/test_vehicle.c` (tests). Numeric conventions: `docs/fixed_point.md`;
axes/units/handedness: `docs/coordinate_system.md`.

S1c is a straight-line placeholder (spec 18 items 5-7): enough to prove the
deterministic 60 Hz pipeline, not a tyre model (S2 replaces the physics).

## Timing (spec section 7)

- Simulation time is an **integer tick counter** (`uint32_t tick` in
  `vrx_sim_state`); time = tick / 60 s. No `double` is used for simulation
  time anywhere, on any platform.
- `VRX_SIM_DT` is dt = 1/60 s in Q16.16: `round(65536/60) = 1092` units
  (0.0166626 s, -0.024 % from exact 1/60). It is only used inside fx32
  integration steps (`v += a*dt`, `p += v*dt`); the tick counter itself is
  exact, so no error accumulates in "what tick is it".
- PC real-time scheduling: the wall clock is read as **integer milliseconds
  only**. Due ticks = `floor(elapsed_ms * 3 / 50)` (`vrx_sim_ticks_due`,
  the reduced form of 60/1000). This is exact and drift-free: tick k is due
  at the first whole millisecond where `floor(ms*3/50) >= k`, and the
  50/3 ms sub-tick fraction is absorbed by the floor division, so **no
  remainder accumulator is needed**. A late frame simply owes more ticks,
  caught up on later frames, capped at `MAX_TICKS_PER_FRAME` per iteration
  so one slow frame cannot freeze the driver.
- Tests never touch the clock: `vrx_sim_step` is a pure function of
  (state, input), which is the wall-clock-independence guarantee.

## State layout and units (spec section 8.1)

`vrx_vehicle_state` follows the spec struct with the S1a conventions applied
(spec 8.1 explicitly delegates layout/conventions to the docs):

| Field                | Type                | Units / notes                          |
|----------------------|---------------------|----------------------------------------|
| position[3]          | fx32                | m, world frame (+X right, +Y up, +Z fwd) |
| velocity[3]          | fx32                | m/s, world frame                       |
| rotation[3]          | **fx_turn**         | 16-bit wrapping turn units: yaw, pitch, roll (spec sketch said fx32; turn units per docs/coordinate_system.md) |
| angular_velocity[3]  | fx32                | rad/s (S2)                             |
| engine_rpm           | fx32                | rpm (S2)                               |
| steering_angle       | fx32                | turn units, + = right                  |
| throttle / brake     | fx32                | dimensionless 0..1, clamped in step    |
| wheel_speed[4]       | fx32                | m/s (S2)                               |
| suspension_length[4] | fx32                | m (S2)                                 |
| mass                 | fx32                | kg                                     |
| pitch_inertia        | fx32                | kg m^2 (S2a; placeholder 1800)         |
| yaw_inertia          | fx32                | kg m^2 (placeholder 2000)              |
| roll_inertia         | fx32                | kg m^2 (S2a; placeholder 550)          |
| ext_force_world      | fx_vec3             | N (S2a test force, zero by default)    |
| ext_offset_body      | fx_vec3             | m, body frame (S2a, zero by default)   |

S1c exercises only the straight-line fields (position/velocity Z component,
throttle, brake, steering passthrough, mass, tick); S2a adds the rigid-body
update (full 6DOF, docs/physics.md) on the same fields. The external test
force lives on the state (setter `vrx_sim_set_external_force`), not on the
input struct, so `vrx_sim_step` stays a pure function of (state, input). Forces in fx32 N: the representable range is +/-32767.99 N,
which the placeholder constants stay far inside (see below).

## Input

`vrx_sim_input { throttle, brake, steering }`, all fx32:

- throttle/brake are dimensionless 0..1 and are **clamped to [0, 1]** inside
  `vrx_sim_step` (out-of-range inputs behave like the saturated value).
- steering is in turn units (+ = right). The straight-line placeholder
  records it into `vehicle.steering_angle` but applies **no force** from it;
  turning lands with S2.

## Placeholder physics (S1c task B - not a tyre model)

S2a note (2026-12-08): the force model below is unchanged (thrust/brake/drag
at the CoM along +Z), but the integrator is now the rigid-body update in
engine/physics/vrx_physics.c (docs/physics.md): velocities from the
pre-update force/moment, the v>=0 no-reverse clamp kept between the two
integration phases, then positions/rotations. The straight-line path stays
bit-identical to S1c. See docs/physics.md for the moment convention and
range limits.

Per tick, along +Z only:

```
thrust  = throttle * 8000 N                  (constant, along +Z)
brake   = brake * 12000 N                    (opposes motion; only if v > 0)
drag    = -2.0 N/(m/s)^2 * v * |v|           (quadratic; only if v > 0)
F       = thrust - brake - drag
a       = F / mass                           (mass = 1200 kg, fixed)
v      += a * dt ;  v clamped to >= 0        (no reverse until S2)
p.z    += v * dt
```

Constants (placeholder; S2 replaces them with the drivetrain/tyre model):
mass 1200 kg, max thrust 8000 N (0-100 km/h-ish feel), max brake 12000 N
(~10 m/s^2), drag coefficient 2.0 N/(m/s)^2 -> drag-limited top speed
sqrt(8000/2) ~= 63.2 m/s (~228 km/h).

Velocity is clamped at zero (braking cannot drive it negative); reversing
and lateral motion are S2.

### Range limits (why nothing saturates)

- `v^2` is computed with plain `fx32_mul` and stays in Q16.16 range for
  v <= 181 m/s (docs/fixed_point.md); the drag limit keeps v <= ~64 m/s, so
  no wide-intermediate helper is needed on this path. If S2 raises speeds
  toward the 150 m/s documented envelope, `v^2` (up to 22500) still fits,
  but any `v^2`-scale force products should be re-checked.
- Net force magnitude is bounded by ~12000 N (thrust 8000, brake 12000,
  drag <= thrust near top speed), far inside the +/-32768 N fx32 force
  range.
- `v*dt <= 64 * 0.0167 ~= 1.1 m` per tick; positions stay inside the
  +/-2000 m track envelope for any S1c-length run (the 60 s test run
  covers ~3.4 km of straight line, which is fine for a test but would
  exceed the track envelope in-world).
- Verified: the full accel/brake scenario never sets the fx32 sticky
  saturation flag, and a `-DVRX_FP_CHECK_OVERFLOW=1` build of the demo
  driver runs the whole scenario without trapping.

## Telemetry (spec 18 item 7)

- The engine library does **no I/O**: `vrx_sim_telemetry_format()` formats
  one line into a caller buffer (truncation-safe, snprintf-style return).
- Line format (values via `fx32_to_float`, printed with %.3f; float is used
  for printing only, never in the simulation path):

  `tick=%u time_ms=%lld pos_x=%.3f pos_y=%.3f pos_z=%.3f speed=%.3f`

  where `time_ms = tick * 1000 / 60` (floor) and speed is the velocity
  vector length (fx_vec3_len).
- PC driver writes lines to **stdout** every 6 ticks (10 Hz dump of the
  60 Hz sim). Tests format into buffers and compare bytes - the two
  determinism runs must produce byte-identical telemetry.
- The full debug telemetry view of spec section 14 (RPM, gear, slip,
  suspension, tyre forces, frame times) is deferred to S3 (D-S2e-4); the
  S2e-a driver telemetry line is the only telemetry until then.

## Determinism guarantees

- `vrx_sim_step` is a pure function of (state, input): integer tick +
  fx32 state in, same out. No clock, no RNG, no doubles, no I/O, no global
  mutable state (the fx32 sticky flag is diagnostic only and never read by
  the sim).
- Verified by tests: same input sequence twice -> `memcmp`-identical final
  state and byte-identical telemetry; the PC driver run twice produces
  byte-identical stdout.

## Scenario tests (S2e-b)

`tests/test_scenarios.c` (suite `scenarios`, 9 tests) pins the M2-exit
scenarios + handling balance per D-S2e-2/3/4: full-throttle acceleration
(10 s), brake-to-stop + brake hold, steady 1024 tu corner, power-on slide
(steer 740 tu + full throttle, recipe A), and steady-state handling
balance. Conventions: `vrx_fx32_clear_flag()` before every run,
`!vrx_fx32_saturated()` at the end, state-only observables (slip angles /
tyre forces are per-step locals, D-S2b-7a). All bands are measured values
pinned 2026-12-15 (tools/probe_s2e.c throwaway probe, deleted after the
slice). The slide window (210 ticks) ends before the documented
ground-loss artifact zone (rollover tick 253, fx32 saturation tick 286);
the corner windows end 1.5 s before their artifact zone. Zero engine
code in this suite (D-S2e-2).

The "ground-loss artifact" was the heading bug fixed 2026-12-19 (D-S3-31;
docs/physics.md "Rotation update"). Two regression tests cover it:
`attitude_settles_at_every_heading` and `suspension_settles_after_corner`.
Brake and drag have the same kind of cover since D-S3-32:
`brake_and_drag_same_at_every_heading`, `brake_in_corner_stops_and_holds`.
The steady-corner speed bands were re-pinned 2026-12-19 for D-S3-32.
