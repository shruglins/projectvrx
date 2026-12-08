#ifndef VRX_TESTS_FP_REF_H
#define VRX_TESTS_FP_REF_H

/* Floating-point (double) reference for the S1b comparison harness
 * (spec section 6/16). PC test builds only - never linked into the
 * target engine library. Angles in double turn units. */

#include "math/fx32.h"

typedef struct { double x, y, z; } ref_vec3;
typedef struct { double m[3][3]; } ref_mat3;

static inline double ref_from_fx(fx32 v) { return (double)v / 65536.0; }
static inline fx32 ref_to_fx(double r) { return (fx32)(int64_t)(r * 65536.0 + (r >= 0 ? 0.5 : -0.5)); }

double ref_sin(double turns);
double ref_cos(double turns);
double ref_atan2_turns(double y, double x); /* [0, 65536) */

ref_vec3 ref_vec3_add(ref_vec3 a, ref_vec3 b);
ref_vec3 ref_vec3_sub(ref_vec3 a, ref_vec3 b);
ref_vec3 ref_vec3_scale(ref_vec3 v, double s);
double ref_vec3_dot(ref_vec3 a, ref_vec3 b);
ref_vec3 ref_vec3_cross(ref_vec3 a, ref_vec3 b);
double ref_vec3_len(ref_vec3 v);

ref_mat3 ref_mat3_identity(void);
ref_mat3 ref_mat3_rot_x(double turns);
ref_mat3 ref_mat3_rot_y(double turns);
ref_mat3 ref_mat3_rot_z(double turns);
ref_mat3 ref_mat3_from_euler(double yaw, double pitch, double roll);
ref_mat3 ref_mat3_mul(ref_mat3 a, ref_mat3 b);
ref_vec3 ref_mat3_xform(ref_mat3 a, ref_vec3 v);

/* S2a physics reference ops (double). Moment uses the same power-consistent
 * generator form as vrx_phys_moment (docs/physics.md), NOT the cross product. */
ref_vec3 ref_phys_moment(ref_vec3 F, ref_vec3 r);
/* Advance one Euler angle by omega*dt radians, returned in 16-bit turn
 * units (the un-rounded real value; the fx32 version rounds). */
double ref_angle_delta_turns(double omega_rad_s, double dt_s);

/* ---- S2b suspension reference ops (double) ----------------------------
 * Mirrors engine/physics/vrx_physics.c with the same constants (via
 * ref_from_fx) but exact double arithmetic, so comparison tests isolate
 * fixed-point rounding/saturation from the model itself. Angles in double
 * turn units; lengths m; loads N; velocities m/s. */

/* Velocity of a body-fixed point at world offset r: v + (wy*rz+wz*ry,
 * wx*rz-wz*rx, -wx*ry-wy*rx) - the velocity dual of ref_phys_moment. */
ref_vec3 ref_phys_point_velocity(ref_vec3 v, ref_vec3 omega, ref_vec3 r);

/* Body-frame CoM -> mount offset of `wheel` (0=FL, 1=FR, 2=RL, 3=RR). */
ref_vec3 ref_phys_wheel_mount_body(int wheel);

typedef struct {
    ref_vec3 r_contact;  /* CoM -> contact point, world frame (m) */
    double length;       /* suspension length (m), clamped to travel */
    double load;         /* normal load (N), clamped to [0, LOAD_MAX] */
    int in_contact;      /* 1 = suspension axis meets the ground in travel */
} ref_wheel_contact;

/* Per-wheel contact solve against the ground plane y = ground_y for the
 * given state (CoM height pos_y, Euler angles in turn units, CoM velocity
 * vel, angular velocity omega). Mirrors vrx_phys_wheel_solve. */
ref_wheel_contact ref_wheel_solve(double pos_y, double yaw, double pitch,
                                  double roll, ref_vec3 vel, ref_vec3 omega,
                                  int wheel, double ground_y);

/* Static lever-rule equilibrium: per-wheel loads and suspension lengths.
 * Mirrors vrx_phys_suspension_static. */
void ref_suspension_static(double mass, double gravity, double wb_front,
                           double wb_rear, double spring_rate, double sus_free,
                           double loads[4], double lengths[4]);

#endif /* VRX_TESTS_FP_REF_H */
