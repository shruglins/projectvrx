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
 *     omega_x += (M_x / I_pitch)  * dt    (x drives pitch)
 *     omega_y += (M_y / I_yaw)    * dt    (y drives yaw)
 *     omega_z += (M_z / I_roll)   * dt    (z drives roll)
 * mass and the three inertias must be non-zero (vrx_sim_reset sets them).
 * Force/moment are evaluated by the caller on the pre-update state. */
void vrx_phys_integrate_velocities(vrx_vehicle_state *v,
                                   fx_vec3 force, fx_vec3 moment, fx32 dt);

/* Phase 2 - positions and rotations. Semi-implicit Euler on the (already
 * updated) velocities:
 *     p               += v * dt
 *     rotation[yaw]   += omega_y * dt   (rad/s -> 16-bit turn units, wraps)
 *     rotation[pitch] += omega_x * dt
 *     rotation[roll]  += omega_z * dt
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

/* Body-frame CoM -> mount offset (m) of `wheel` (0..3). */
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
} vrx_wheel_contact;

/* Solve one wheel against the ground plane y = ground_y. R is the body->world
 * rotation fx_mat3_from_euler(yaw, pitch, roll) of the PRE-UPDATE state.
 * Ray/plane intersection gives the raw length, hard-clamped to the travel
 * limits; the load is the spec 8.3 spring + damper force clamped to
 * [0, LOAD_MAX] in int64 before the Q16.16 conversion, so it can never
 * saturate (docs/physics.md range table). */
vrx_wheel_contact vrx_phys_wheel_solve(const vrx_vehicle_state *v,
                                       fx_mat3 R, int wheel, fx32 ground_y);

/* Solve all four wheels (R built from the state's rotation). */
void vrx_phys_suspension_solve(const vrx_vehicle_state *v, fx32 ground_y,
                               vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT]);

/* Sum the four contact forces - each along the body up axis, magnitude =
 * load, applied at the contact offset - into force + moment (S2a generator
 * moment form). */
void vrx_phys_suspension_forces(fx_mat3 R,
                                const vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT],
                                fx_vec3 *force, fx_vec3 *moment);

/* Static equilibrium (lever rule): per-wheel loads and suspension lengths
 * for the state's mass. Used by vrx_sim_reset to place the car at ride
 * height with near-zero start-up transient; all divisors are non-zero
 * constants. */
void vrx_phys_suspension_static(const vrx_vehicle_state *v,
                                fx32 lengths[VRX_PHYS_WHEEL_COUNT],
                                fx32 loads[VRX_PHYS_WHEEL_COUNT]);

#endif /* VRX_PHYSICS_VRX_PHYSICS_H */
