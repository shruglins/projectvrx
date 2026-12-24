# Physics conventions

STATUS: agreed in subproject S2a (2026-12-08). Implementation:
`engine/physics/vrx_physics.h/.c` (engine), `engine/core/vrx_sim.c` (harness),
`tests/test_physics.c` (tests). Numeric conventions: `docs/fixed_point.md`;
axes/units/handedness: `docs/coordinate_system.md`.

S2a is the rigid-body chassis integration step of S2 (spec Milestone 2):
full 6DOF rotation with diagonal inertia, replacing the S1c straight-line
placeholder integrator. Tyres, suspension, drivetrain and steering forces
land in S2b-S2d; this document records the conventions those steps build on.

## Model and state

The car is a rigid body: a point mass at the CoM plus a body frame with
Euler angles (yaw, pitch, roll, `fx_turn` wrapping units) and angular
velocity (rad/s, Q16.16). Linear and angular velocity are both stored about
the WORLD axes; pitch/roll moments and rates are resolved through the car's
heading during integration (D-S3-31, below). Per tick:

1. Forces along +Z (thrust/brake/drag, placeholder until S2d) plus the
   external test force are summed in the world frame.
2. The external-force application point is the body-frame offset transformed
   to world via `vrx_phys_body_to_world` (fx_mat3 yaw/pitch/roll, S1b).
3. Moment about the CoM via `vrx_phys_moment` (section below).
4. `vrx_phys_integrate_velocities`: v += (F/m)*dt, omega += (M/I)*dt with
   the moment resolved into the heading frame (diagonal inertia), then the
   S1c no-reverse clamp on vz.
5. `vrx_phys_integrate_positions`: position += v*dt, rotation += delta(Euler
   rates), the rates being omega resolved into the heading frame.

Forces/moments are always evaluated on the **pre-update** state (semi-implicit
Euler). `vrx_sim_step` stays a pure function of (state, input): no clock,
no doubles, no I/O (determinism guarantee, docs/sim_harness.md).

## Inertia representation

Diagonal inertia about the CoM: `pitch_inertia`, `yaw_inertia`,
`roll_inertia` (kg m^2, Q16.16) on the state. Spec 8.1 lists only
`yaw_inertia`; pitch/roll were added in S2a (ROADMAP decision log, 2026-12-08).
Placeholder box-model values for a 1200 kg saloon, set by `vrx_sim_reset`
(non-zero by construction - a zero inertia would divide by zero):

| Axis  | Value (kg m^2) |
|-------|----------------|
| pitch | 1800           |
| yaw   | 2000           |
| roll  | 550            |

These are placeholders, refined when suspension/tyre geometry lands (S2b).

## Moment convention (the important one)

The moment of a force F (N) applied at offset r (m) about the CoM is the
**power-consistent generator form** for this project's left-handed rotations
(+X right, +Y up, +Z fwd; positive yaw = right turn, positive pitch = nose
up, positive roll = right side down):

```
M.x = Fy*rz - Fz*ry
M.y = Fx*rz - Fz*rx      (N*m)
M.z = Fx*ry - Fy*rx
```

This is **not** `fx_vec3_cross(r, F)`: the left-handed cross product agrees
with the fx_mat3 rotation generators on pitch/roll but is sign-flipped about
the yaw axis. The exact relation (pinned by `moment_relation_to_cross_product`):

```
M = ( cross(r,F).x, -cross(r,F).y, cross(r,F).z )
```

Derivation: the generator of rotation by d(theta) about axis u is
G_u = d/dtheta R_u(theta)|0 (see `fx_mat3_rot_x/y/z`). A force F at r
induces the rotation field G.r; matching that field against the generator
form gives M above. Sanity check (tank rule): a forward force applied LEFT
of the CoM (rx < 0) gives M.y = -Fz*rx > 0 -> positive yaw -> right turn.

Precision: F and r are Q16.16; the products are computed in int64 (Q32.32)
and reduced with `fx32_from_q32` - one rounding, no intermediate saturation
for any input inside the documented ranges (below).

## Rotation update (rad/s -> turn units)

`angle_delta_turns(omega, dt)` = fx32_mul(omega, dt) then
fx32_div(theta_rad, VRX_2PI): theta in Q16.16 rad divided by VRX_2PI (Q16.16)
yields turn units because the <<16 of the division cancels the <<16 inside
VRX_2PI. The delta is added to the `fx_turn` angle so it wraps mod 65536.
Axis mapping (D-S3-31), with c/s = cos/sin(yaw) and omega about world axes:

```
yaw rate   = omega_y
pitch rate = c*omega_x - s*omega_z
roll rate  = s*omega_x + c*omega_z
```

The moment is resolved the same way before dividing by I_pitch / I_roll, and
the result is rotated back into world omega. Until 2026-12-19 omega_x/omega_z
drove pitch/roll directly, which is right only at yaw 0: at 90 deg the
suspension's roll correction went into pitch, at 180 deg it was reversed, so
the car rolled over after any sizeable turn. Reference comparison in
tests uses tolerance 1 turn unit (two roundings: <= 0.5 + 0.5 + 2*pi
quantisation of VRX_2PI, ~0.0006 for deltas up to ~1750 units).

## External test force

`vrx_sim_state` carries `ext_force_world` (N) and `ext_offset_body` (m),
zero by default, set via `vrx_sim_set_external_force`. It is deliberately
NOT on `vrx_sim_input`: `vrx_sim_step` must stay a pure function of
(state, input) and S1c input construction must not change (ROADMAP decision
log, 2026-12-08). Uses: unit-test the moment/rotation path through the
harness, and the PC demo's cornering preview. Weight transfer from
suspension/tyre loads (spec 8.5 item 5) reuses the same fields from S2b/c.

Note: a world-fixed force at a body-fixed offset is a swinging-door moment
(M.y ~ -F*rx0*cos(yaw)): it only stays one-signed while |yaw| < 90 deg.
That is physically correct; sustained cornering needs the force to follow
the heading (as the tests/demo do, and as tyres will do in S2c).

## Range limits (why nothing saturates)

- Forces: fx32 range +/-32767.99 N. Placeholder thrust/brake/drag <= ~12000 N;
  test forces up to 16000 N (near-limit test) stay inside, also summed with
  thrust (16000 + 8000 = 24000 < 32768).
- Moments: same range in N*m, so |F|*|lever| must stay <= ~32768 N*m.
  Near-limit test: 16000 N at 2.0 m = 32000 N*m (exact in Q16.16:
  2,097,152,000 units < 2^31). Q32.32 int64 products hold up to ~2.8e14 N*m
  - no overflow risk.
- Angular velocity: envelope ~10 rad/s (Q16.16 holds up to 32767 rad/s).
  At dt = 1/60 the rotation delta is <= ~10922 turn units/tick at 10 rad/s
  (fx32 holds 32767) - no saturation.
- Speeds: documented envelope 150 m/s (v^2 = 22500 fits Q16.16); placeholder
  drag-limited top speed ~63 m/s.
- Positions: +/-2000 m track envelope; a 60 s straight-line test run covers
  ~3.4 km (test-only, fine; would exceed the in-world envelope).
- Verified: no test scenario sets the sticky saturation flag, and a
  -DVRX_FP_CHECK_OVERFLOW=1 build of the demo driver runs the whole 15 s
  scenario (accel, brake, cornering preview) without trapping.

## Per-car parameter table (buggy-1, D-BUG-2)

Every per-car number lives in `engine/physics/vrx_car_params.c` (const,
read by the PC and the Saturn's second CPU alike); the car number is
`vrx_vehicle_state.car`, set by `vrx_sim_reset_car` / `vrx_race_start_cars`.
The three saloons are the old constants exactly. Limits for a new entry
(Q16.16 tops out at 32767.99):

| field | limit | why |
|---|---|---|
| mass, inertias | > 0; mass >= ~400 kg | divisors; mg must leave room under the 20000 N load-sum cap (D-SW-5) |
| spring_rate, damping, slip_stiff | < 32768 (N/m, N s/m, N per m/s) | the format; spring and damper products are int64 before the load clamp |
| track_half, wb_front, wb_rear | each <= ~1.6 m | moments: 20000 N load sum x lever must stay < 32768 N m |
| sus_min < sus_free, sus_max | sus_max - sus_min <= 1 m | bump depth -1 m (D-SW-5), ray clamp |
| wheel_radius, wheel_inertia | > 0; r^2 / I <= ~0.5 | backward-Euler K and its divisor (dt K C_x < 32768) |
| rpm_per_mps x ratio_total[0] x 40 m/s | < 32768 rpm | kinematic rpm (D-S2d-4 range) |
| torque_scale x 250 N m x ratio_total[0] / r_w | < 32768 N | wheel force request |
| brake_max | < 32768 N | the format |
| drag_c x v^2 at top speed | < 32768 N | the format |

## Suspension (S2b)

Four ray-cast struts (spec 8.3; engine/physics/vrx_physics.[ch]). Each
wheel: mount at the body-frame offset (spec 8.1), ray along the body
down-axis to the ground plane y = 0; length hard-clamped to the travel
limits [0.10, 0.40] m, airborne when the axis misses the ground or the
reach cutoff (down.y <= -0.1). Load = k*(FREE - L) + c*dL/dt with
k = 30 kN/m, c = 2.7 kN s/m, FREE = 0.35 m, clamped to [0, 30 kN] in
int64 before the single Q16.16 conversion, so the load path never
saturates.

The compression rate is the LENGTH rate of change, not the mount velocity
dot the axis: on a static plane L depends only on the mount height, so
dL/dt = v_mount.y / down.y. The full dot product would add
v_z * sin(pitch) - the ray contact point slides along the ground as the
car moves, and that sliding is not suspension compression (D-S2b-8; at
63 m/s and 0.25 deg of pitch the artifact is ~745 N per wheel).

vrx_sim_reset places the car at the vrx_phys_suspension_static
equilibrium (lever-rule loads, spring lengths, equilibrium pitch from the
nose-heavy split, -47 turn units). Placeholder drivetrain (D-S2b-7):
thrust/brake act at ground level with the CG_HEIGHT lever arm (both pitch
the car) along the body up-axis; on flat ground the tilted axis leaves a
small unbalanced horizontal component - a documented forward creep
(~0.044 m/s^2, drag-capped ~5 m/s) until S2c tyre shear lands.

## Known simplifications (later S2 steps)

- Only the heading is accounted for when converting between world omega and
  Euler rates; terms in sin(pitch)/sin(roll) and gyroscopic terms are
  dropped. Exact only for small pitch/roll; fine for a racing car's
  pitch/roll envelope, but revisit if S2b suspension produces large angles.
- No lateral forces yet: with a body-following thrust the velocity lags the
  heading and speed oscillates during hard yaw (visible in the cornering
  preview). Tyre lateral forces (S2c) fix this.
- Diagonal inertia only (no products of inertia); placeholder values.
- No-reverse vz clamp kept from S1c between the integration phases so the
  straight-line path stays bit-identical; retired in S2d (drivetrain).

## Brake and drag direction (D-S3-32)

`velocity[]` is world frame, so `velocity[2]` is the car's speed only at
yaw 0. Over the ground plane, with v = (vx, vz):

- Brake request opposes `v_fwd = sin(yaw)*vx + cos(yaw)*vz`, and is zero for
  |v_fwd| <= 0.25 m/s.
- Drag is the vector `-c*|v|*v`.
- The brake hold engages when |v| <= 0.25 m/s and zeroes vx, vz and the
  wheel speeds; a car still sliding sideways is not frozen.

## Countersteer room (D-CST-1)

The driver's steering is left, straight or right at 11.25 deg
(`VRX_SIM_STEER_LOCK`). `front_steer` in `engine/core/vrx_sim.c` turns the
front wheels further in one case: the car moves forwards at over 3 m/s, its
direction of travel is more than 11.25 deg off its heading, and the driver
steers towards the direction of travel. The wheels then point along the
travel, up to 35 deg (`VRX_SIM_COUNTER_LOCK`). `steering_angle` in the state is
that angle, so the drawn wheels show it. The tyre model is unchanged.

## Handling balance (S2e-b, re-measured 2026-12-19 after D-S3-32)

Characterized + pinned by `tests/test_scenarios.c`
(`handling_balance_steady_state`); no retune (D-S2e-3/D-S2e-4). Steady
corner at steer 1024 tu, two entry speeds, steady window = corner ticks
60-300 (before the documented ground-loss artifact zone):

| Entry speed | ay mean (m/s^2) | R mean (m) | K = (delta - L/R)/ay |
|-------------|-----------------|------------|----------------------|
| 6.9 m/s     | 1.6583          | 26.4035    | +0.000963 rad/(m/s^2) |
| 10.0 m/s    | 3.2189          | 26.7860    | +0.000924 rad/(m/s^2) |

delta = 0.09817 rad (1024 tu), L = 2.55 m (WB_FRONT 1.20 + WB_REAR 1.35).
K ~ +0.00095, speed-stable: near-neutral with a trace of understeer, ~10x
milder than the static friction-ellipse estimate and consistent with the
D-S2c-6 skidpad fit. The static prediction is superseded by this
measurement (measured-deviation record in the test file header).

## Verification

`tests/test_physics.c` (10 tests): moment vs `ref_phys_moment` (double)
within 1 unit; moment/cross-product relation; tank-rule and pitch/roll sign
checks; body->world vs `ref_mat3_from_euler`+xform (3-unit composite
budget); rotation delta vs `ref_angle_delta_turns` incl. negative wrap;
off-centre force -> expected yaw moment + car corners (world-fixed and
body-following variants, determinism bit-identical); straight-line
reproduction of S1c (all lateral/angular/rotation state stays exactly zero);
near-range-limit scenario without saturation; reset invariants.
