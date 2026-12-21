#ifndef VRX_PHYSICS_VRX_PHYSICS_H
#define VRX_PHYSICS_VRX_PHYSICS_H

/* S2a rigid-body chassis integration (spec section 8.1).
 *
 * Conventions: docs/coordinate_system.md (axes, handedness, turn units),
 * docs/fixed_point.md (Q16.16 + saturating helpers), docs/physics.md
 * (inertia units, integration order, moment formula, range limits).
 *
 * fx32-only, deterministic, no I/O and no wall-clock: both integrators are
 * pure functions of (state, force, moment, dt). The world frame is
 * authoritative; body-frame offsets are transformed on demand with the S1b
 * fx_mat3 / fx_trig helpers (vrx_phys_body_to_world).
 */

#include "math/fx32.h"
#include "math/fx_vec3.h"
#include "math/fx_mat3.h"
#include "core/vrx_sim.h"   /* vrx_vehicle_state */
#include "physics/vrx_car_params.h"

/* buggy-1 (D-BUG-2): the per-car values below (inertias, geometry,
 * suspension, tyres, wheels) are the SALOON's. The physics reads each
 * car's own from vrx_car_params_get(v->car); the macros stay as the
 * saloon's entry in that table and for the tests and tools. Gravity, the
 * load caps and the bump depth stay global (format limits). */

/* Placeholder inertias (kg m^2, Q16.16), diagonal about the centre of mass.
 * Guaranteed non-zero. Box-model estimates for the ~1200 kg saloon
 * (docs/physics.md); refined with the sprung mass in S2b. */
#define VRX_PHYS_YAW_INERTIA_DEFAULT   ((fx32)(2000 * 65536))
#define VRX_PHYS_PITCH_INERTIA_DEFAULT ((fx32)(1800 * 65536))
#define VRX_PHYS_ROLL_INERTIA_DEFAULT  ((fx32)(550  * 65536))

/* Moment about the CoM (N*m, Q16.16) from a world-space force F applied at
 * a world-space offset r (CoM -> application point).
 *
 * Power-consistent form for this project's left-handed rotation generators
 * (derivation in docs/physics.md):
 *     M = ( Fy*rz - Fz*ry,  Fx*rz - Fz*rx,  Fx*ry - Fy*rx ).
 * This is NOT fx_vec3_cross(F, r): the left-handed cross agrees with the
 * generators for pitch/roll but is sign-flipped about the yaw axis, so the
 * moment has to be built from the generators directly. Each component is a
 * difference of two Q32.32 products (kept in int64) and goes through
 * fx32_from_q32, so it cannot overflow the int64 range. */
fx_vec3 vrx_phys_moment(fx_vec3 F, fx_vec3 r);

/* Body -> world rotation of a vector for the given Euler orientation
 * (turn units), via fx_mat3_from_euler + fx_mat3_xform. */
fx_vec3 vrx_phys_body_to_world(fx_turn yaw, fx_turn pitch, fx_turn roll,
                               fx_vec3 v_body);

/* Phase 1 - velocities. Semi-implicit Euler on the velocities:
 *     v       += (F / mass)       * dt
 *     omega_y += (M_y / I_yaw)    * dt
 *     M_pitch  = cos(yaw)*M_x - sin(yaw)*M_z   (car's lateral axis)
 *     M_roll   = sin(yaw)*M_x + cos(yaw)*M_z   (car's forward axis)
 *     d_pitch  = (M_pitch / I_pitch) * dt,  d_roll = (M_roll / I_roll) * dt
 *     omega_x +=  cos(yaw)*d_pitch + sin(yaw)*d_roll
 *     omega_z += -sin(yaw)*d_pitch + cos(yaw)*d_roll
 * moment and omega are about WORLD axes; only the inertias are the car's,
 * hence the yaw rotation in and out (D-S3-31; small pitch/roll).
 * mass and the three inertias must be non-zero (vrx_sim_reset sets them).
 * Force/moment are evaluated by the caller on the pre-update state. */
void vrx_phys_integrate_velocities(vrx_vehicle_state *v,
                                   fx_vec3 force, fx_vec3 moment, fx32 dt);

/* Phase 2 - positions and rotations. Semi-implicit Euler on the (already
 * updated) velocities:
 *     p               += v * dt
 *     rotation[yaw]   += omega_y * dt   (rad/s -> 16-bit turn units, wraps)
 *     rotation[pitch] += (cos(yaw)*omega_x - sin(yaw)*omega_z) * dt
 *     rotation[roll]  += (sin(yaw)*omega_x + cos(yaw)*omega_z) * dt
 * using the pre-update yaw (world omega -> Euler rates, D-S3-31).
 * Splitting phase 1 / phase 2 lets the caller clamp the placeholder
 * no-reverse vz between them (docs/sim_harness.md). */
void vrx_phys_integrate_positions(vrx_vehicle_state *v, fx32 dt);

/* ---- S2b: wheel contact points + simplified suspension (spec 8.3) ----
 *
 * Wheel order: 0 = front-left, 1 = front-right, 2 = rear-left, 3 = rear-right.
 * The chassis attaches to each wheel at a body-frame mount point; the wheel
 * hangs from the mount along the body's down axis by the suspension length.
 * The contact point is where the suspension axis meets the ground plane.
 * Geometry and constants are documented in docs/physics.md. */

#define VRX_PHYS_WHEEL_COUNT 4

/* Geometry (m, Q16.16; body frame +X right, +Y up, +Z fwd). */
#define VRX_PHYS_TRACK_HALF   ((fx32)49152)     /* 0.75 m (1.5 m track width) */
#define VRX_PHYS_WB_FRONT     ((fx32)78643)     /* front axle +1.20 m */
#define VRX_PHYS_WB_REAR      ((fx32)88474)     /* rear axle  -1.35 m */
#define VRX_PHYS_MOUNT_DROP   ((fx32)13107)     /* mount 0.20 m below the CoM */
#define VRX_PHYS_CG_HEIGHT    ((fx32)29491)     /* 0.45 m CoM height at static
                                                 * ride height; the lever arm
                                                 * for the placeholder
                                                 * thrust/brake forces (applied
                                                 * at ground level, S2b). */

/* Suspension (spec 8.3): Fs = k * compression + c * compression_rate. */
#define VRX_PHYS_SUS_FREE     ((fx32)22938)     /* free length 0.35 m (zero force) */
#define VRX_PHYS_SUS_MIN      ((fx32)6554)      /* bump-stop travel limit 0.10 m */
#define VRX_PHYS_SUS_MAX      ((fx32)26214)     /* full-droop travel limit 0.40 m */
/* Ground with relief (D-SW-5): a mount down to 1 m below the ground is
 * still on the bump stop (deeper is no contact), and the four loads
 * together are capped at 20000 N so the force and moment sums (lever arms
 * up to 1.35 m) stay inside Q16.16. */
#define VRX_PHYS_BUMP_DEPTH_MIN ((fx32)(-65536))      /* -1 m */
#define VRX_PHYS_LOAD_TOTAL_MAX ((fx32)(20000 * 65536)) /* N */
#define VRX_PHYS_SPRING_RATE  ((fx32)1966080000) /* 30000 N/m: Q16.16 tops out at
                                                  * 32767.99, so the spring rate
                                                  * is capped by the format. */
#define VRX_PHYS_DAMPING      ((fx32)176947200)  /* 2700 N s/m (zeta ~ 0.45,
                                                  * f ~ 1.6 Hz per corner) */
#define VRX_PHYS_LOAD_MAX     ((fx32)1966080000) /* 30000 N per-wheel load clamp */

/* Gravity (m/s^2), applied at the CoM by the sim step (S2b). */
#define VRX_PHYS_GRAVITY      ((fx32)642908)    /* 9.81 */

/* World ground plane height (m) the wheel contacts are solved against.
 * Flat ground at y = 0 until track elevation arrives in S2e; vrx_sim_reset
 * places the CoM at VRX_PHYS_CG_HEIGHT above it. */
#define VRX_PHYS_GROUND_Y     ((fx32)0)

/* Body-frame CoM -> mount offset (m) of `wheel` (0..3) of car `p`
 * (buggy-1, D-BUG-2). */
void vrx_phys_wheel_mount_car(const vrx_car_params *p, int wheel,
                              fx_vec3 *out);

/* The same for the saloon (car 0). */
void vrx_phys_wheel_mount_body(int wheel, fx_vec3 *out);

/* Velocity of a body-fixed point at world offset r from the CoM, given the
 * CoM velocity v and angular velocity omega (rad/s). The velocity dual of
 * vrx_phys_moment - the rotational part is built from the same left-handed
 * rotation generators, so a force F at offset r and the moment it produces
 * satisfy the power identity F * (vp - v) = M * omega exactly (derivation in
 * docs/physics.md); it is NOT the naive cross product:
 *     vp = v + ( wy*rz + wz*ry,  wx*rz - wz*rx,  -wx*ry - wy*rx ).
 * Consistent with the Euler rotation update; used for the damper compression
 * rate. Products in int64 (Q32.32) through fx32_from_q64_sum3: one rounding. */
fx_vec3 vrx_phys_point_velocity(fx_vec3 v, fx_vec3 omega, fx_vec3 r);

/* Per-wheel suspension solve result. */
typedef struct {
    fx_vec3 r_contact;  /* CoM -> contact point, world frame (m) */
    fx32 length;        /* suspension length (m), within [SUS_MIN, SUS_MAX] */
    fx32 load;          /* normal load (N), >= 0; zero when airborne/drooped */
    int in_contact;     /* 1 = the suspension axis meets the ground in travel */
    fx_vec3 normal;     /* unit ground normal the load acts along (S5-7);
                           exactly +Y on level ground */
} vrx_wheel_contact;

/* Ground under one wheel (S5-7, D-S5-20): height (m) and slope (dh/dx,
 * dh/dz). The wheel is solved against a level plane at that height (the
 * ray / plane intersection stays as in S2b); the slope tilts the load
 * direction and moves the ground under a travelling wheel, which the
 * damper sees. height = ground_y, slope 0 is the old flat plane, bit for
 * bit. */
typedef struct vrx_phys_ground {
    fx32 height;
    fx32 slope[2];
} vrx_phys_ground;

/* Solve one wheel against the ground plane y = ground_y. R is the body->world
 * rotation fx_mat3_from_euler(yaw, pitch, roll) of the PRE-UPDATE state.
 * Ray/plane intersection gives the raw length, hard-clamped to the travel
 * limits; the load is the spec 8.3 spring + damper force clamped to
 * [0, LOAD_MAX] in int64 before the Q16.16 conversion, so it can never
 * saturate (docs/physics.md range table). */
vrx_wheel_contact vrx_phys_wheel_solve(const vrx_vehicle_state *v,
                                       fx_mat3 R, int wheel, fx32 ground_y);

/* The same against the ground under the wheel (S5-7). */
vrx_wheel_contact vrx_phys_wheel_solve_ground(const vrx_vehicle_state *v,
                                              fx_mat3 R, int wheel,
                                              const vrx_phys_ground *g);

/* All four wheels, each on its own ground; R as above. */
void vrx_phys_suspension_solve_ground(const vrx_vehicle_state *v,
                                      fx_mat3 R,
                                      const vrx_phys_ground g[VRX_PHYS_WHEEL_COUNT],
                                      vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT]);

/* Solve all four wheels (R built from the state's rotation). */
void vrx_phys_suspension_solve(const vrx_vehicle_state *v, fx32 ground_y,
                               vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT]);

/* Sum the four contact forces - each along the contact's ground normal
 * (S5-7; WORLD +Y on level ground, D-S2c-1), magnitude =
 * load, applied at the contact offset - into force + moment (S2a generator
 * moment form). The body rotation is deliberately NOT used for the force
 * direction: applying the load along the (tilted) strut axis left a net
 * rearward residual that crept the car at idle; a world-vertical load
 * cancels gravity exactly at equilibrium. R is gone from the signature for
 * the same reason - nothing here needs the body frame any more. */
void vrx_phys_suspension_forces(const vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT],
                                fx_vec3 *force, fx_vec3 *moment);

/* Static equilibrium (lever rule): per-wheel loads and suspension lengths
 * for the state's mass. Used by vrx_sim_reset to place the car at ride
 * height with near-zero start-up transient; all divisors are non-zero
 * constants. */
void vrx_phys_suspension_static(const vrx_vehicle_state *v,
                                fx32 lengths[VRX_PHYS_WHEEL_COUNT],
                                fx32 loads[VRX_PHYS_WHEEL_COUNT]);

/* ---- S2c: tyres (spec 8.2, D-S2c-3) ---------------------------------
 * Linear slip-angle / slip-velocity tyre per wheel, applied at the contact
 * patch. Constants are S2c placeholders (owner-confirmed); S2d refines the
 * drive side, S2e brings per-surface mu. */

/* Cornering stiffness: 40000 N/rad = 3.835 N per turn unit. Stored as the
 * Q16.16 raw of N/turn-unit, so Fy_raw (Q16.16 N) = -CORNER_STIFF *
 * alpha_raw with no shift (sign per D-S2c-3: the force opposes the slip;
 * see vrx_phys_tyre_solve). */
#define VRX_PHYS_CORNER_STIFF  ((fx32)251327)   /* 40000*2*pi = 251327.4 N/turn */

/* Longitudinal slip stiffness: 30000 N per (m/s) of slip velocity, Q16.16. */
#define VRX_PHYS_SLIP_STIFF    ((fx32)1966080000)

/* Wheel roll radius / inertia for the backwards-Euler wheel-speed update. */
#define VRX_PHYS_WHEEL_RADIUS  ((fx32)19661)    /* 0.30 m */
#define VRX_PHYS_WHEEL_INERTIA ((fx32)78643)    /* 1.2 kg*m^2 */

/* Placeholder friction coefficient, passed as a parameter (S2e: per-surface). */
#define VRX_PHYS_MU_DEFAULT    ((fx32)65536)    /* 1.0 */

/* Low-speed blend reference (D-S2c-5). The slip angle
 * alpha = atan2(v_lat, |v_long|) is ill-conditioned as the patch speed
 * tends to zero: ~1e-4 m/s state noise extrapolates to several degrees
 * of alpha, and the closed tyre/vehicle loop (Fy -> body motion -> patch
 * velocity -> Fy) overshoots within a tick: at V_LOW = 0.5 m/s a 2-tick
 * limit cycle flips vyaw/wz/vx sign every tick (measured). The blend
 * factor scales the loop gain as blend/|v_long|, so a linear blend keeps
 * the gain constant inside the blend region; V_LOW = 2.0 m/s puts the
 * gain below 1 everywhere (measured gain ~0.6) and removes the oscillation.
 * Fy is scaled by min(1, |v_p| / V_LOW) before the friction circle, so
 * tyre forces vanish smoothly at zero patch speed and the full D-S2c-3
 * model applies for |v_p| >= 2 m/s. */
#define VRX_PHYS_TYRE_V_LOW    ((fx32)131072)   /* 2.0 m/s */

/* Per-wheel tyre result. Forces are N along the wheel axes (+fx forward,
 * +fy right); alpha is the signed slip angle in turn units; wheel_speed is
 * the POST-update rolling speed written back to the state. */
typedef struct {
    fx32 fx;           /* longitudinal force (N) */
    fx32 fy;           /* lateral force (N) */
    fx32 alpha;        /* slip angle, turn units, signed (-32768..32767) */
    fx32 slip_vel;     /* longitudinal slip velocity s = u - v_long (m/s) */
    fx32 wheel_speed;  /* updated rolling speed u' (m/s) */
} vrx_wheel_tire;

/* Solve all four tyres on the PRE-UPDATE state and accumulate their contact
 * forces + moments into force/moment (S2a generator form). steer[] is the
 * per-wheel steer angle in turn units (+ = right; 0 for the rear axle in
 * S2c, D-S2c-2); fx_req[] is the per-wheel drive/brake force request (N)
 * that S2d will replace with drivetrain torque. Airborne wheels (load == 0)
 * contribute nothing and keep their wheel speed. Deterministic: no branches
 * depend on anything but the inputs. */
void vrx_phys_tyre_solve(const vrx_vehicle_state *v, fx32 dt, fx32 mu,
                         const fx32 steer[VRX_PHYS_WHEEL_COUNT],
                         const fx32 fx_req[VRX_PHYS_WHEEL_COUNT],
                         const vrx_wheel_contact contacts[VRX_PHYS_WHEEL_COUNT],
                         vrx_wheel_tire out[VRX_PHYS_WHEEL_COUNT],
                         fx_vec3 *force, fx_vec3 *moment);

#endif /* VRX_PHYSICS_VRX_PHYSICS_H */
