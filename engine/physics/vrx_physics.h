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

#endif /* VRX_PHYSICS_VRX_PHYSICS_H */
