#ifndef VRX_PHYSICS_VRX_DRIVETRAIN_H
#define VRX_PHYSICS_VRX_DRIVETRAIN_H

/* S2d drivetrain (spec 8.4, D-S2d-1..D-S2d-6): pure fx32 torque-curve /
 * gearbox / wheel-request functions. No state and no I/O - the harness
 * owns the gear and wheel-speed state and feeds the kinematic rpm in.
 *
 * The per-wheel force requests plug into the frozen fx_req interface of
 * vrx_phys_tyre_solve (D-S2d-1: the tyre solve and the interface are
 * UNCHANGED by S2d; fx_req = T_wheel / r_w is the contact-patch
 * equivalent force the backwards-Euler wheel dynamics already expect).
 *
 * Wheel order matches vrx_physics.h: 0 = front-left, 1 = front-right,
 * 2 = rear-left, 3 = rear-right. Conventions: docs/physics.md,
 * docs/sim_harness.md. */

#include "math/fx32.h"
#include "physics/vrx_physics.h" /* VRX_PHYS_WHEEL_COUNT, wheel radius, wheelbases */

/* ---- Engine torque curve (D-S2d-2) ---------------------------------- */

/* Curve points (rpm, N*m): (800, 150), (3500, 250), (5500, 250),
 * (6500, 170). Idle 800 rpm, redline 6500 rpm. rpm is clamped to
 * [idle, redline] for evaluation (above redline the curve holds
 * T(6500) = 170 N*m - no rev-limiter cut); throttle scales the torque
 * linearly (0 -> 0 N*m). No engine braking (spec 8.4 "later").
 * Peak force 250 N*m * 10.5 / 0.3 = 8750 N total wheel force brackets
 * the retired S1c placeholder thrust (8000 N). All raw values < 2^31
 * (250 N*m = 16384000; 6500 rpm = 425984000). */
#define VRX_DRIVETRAIN_IDLE_RPM    ((fx32)(800 * 65536))   /* 52428800 */
#define VRX_DRIVETRAIN_REDLINE_RPM ((fx32)(6500 * 65536))  /* 425984000 */

/* Engine torque (N*m) at the given rpm, scaled by throttle (0..1). */
fx32 vrx_drivetrain_torque(fx32 rpm, fx32 throttle);

/* ---- Gearbox (D-S2d-4) ---------------------------------------------- */

#define VRX_DRIVETRAIN_GEARS       5

/* Total ratios (gear * final drive 3.5): 10.5, 7.0, 5.25, 3.5, 2.625 -
 * fx32-exact (gear ratios 3.0/2.0/1.5/1.0/0.75 raw 196608/131072/
 * 98304/65536/49152; final drive 3.5 raw 229376). */
#define VRX_DRIVETRAIN_UPSHIFT_RPM   ((fx32)(5500 * 65536)) /* 360448000 */
#define VRX_DRIVETRAIN_DOWNSHIFT_RPM ((fx32)(2000 * 65536)) /* 131072000 */

/* Total ratio for gear 1..VRX_DRIVETRAIN_GEARS; gear is clamped to
 * [1, VRX_DRIVETRAIN_GEARS]. */
fx32 vrx_drivetrain_ratio(int gear);

/* Kinematic engine rpm (D-S2d-4), with the idle floor:
 *     rpm = max(idle, v_mean / r_w * ratio_total * 60 / (2 pi))
 * v_mean is the mean wheel speed (m/s). No torque-converter slip model
 * (the idle floor keeps the rpm display sane at standstill; launch
 * torque = curve(idle) * ratio). Range: reachable states <= ~7000 rpm;
 * even extreme 1st-gear wheelspin at 30 m/s gives 10026 rpm (raw
 * 657M < 2^31). */
fx32 vrx_drivetrain_kinematic_rpm(fx32 v_mean, fx32 ratio_total);

/* 60 / (2 pi r_w) with r_w = VRX_PHYS_WHEEL_RADIUS (0.30 m):
 * round(60 / (2 pi * 0.3) * 65536) = 2086076 (31.8309886 rpm per m/s),
 * the saloon's entry in the per-car table (vrx_car_params.h). */
#define VRX_DRIVETRAIN_RPM_PER_MPS ((fx32)2086076)

/* Shift decision (D-S2d-4): at most one change per tick - upshift at
 * rpm >= 5500, downshift at rpm <= 2000. Instantaneous, no torque
 * interruption. Every transition lands strictly inside (2000, 5500),
 * so hunting is impossible (pairwise-verified, D-S2d-4). */
int vrx_drivetrain_shift(int gear, fx32 rpm);

/* The gear after the driver asks for one up (step > 0) or down (step < 0)
 * at the mean wheel speed v_mean (manual transmission, D-TRN-2). Down is
 * refused when the engine would turn faster than the redline. */
int vrx_drivetrain_shift_manual(const vrx_car_params *p, int gear, int step,
                                fx32 v_mean);

/* ---- Brake (D-S2d-5) ------------------------------------------------- */

/* Brake capability (N total - the value retired from VRX_SIM_MAX_BRAKE)
 * and the standstill epsilon: the brake request is zero when
 * |v_fwd| <= V_EPS_BRAKE (the per-tick speed change at max brake is
 * 12000/1200/60 = 0.167 m/s, so the epsilon brackets the overshoot). */
#define VRX_DRIVETRAIN_BRAKE_MAX   ((fx32)(12000 * 65536)) /* 786432000 */
#define VRX_DRIVETRAIN_V_EPS_BRAKE ((fx32)16384)           /* 0.25 m/s */

/* ---- Wheel request assembly (D-S2d-1/3/5) ---------------------------- */

/* Per-wheel drive/brake force request (N) for one tick, out[0..3] =
 * FL FR RL RR, feeding vrx_phys_tyre_solve's fx_req[]:
 *   drive = T(rpm, throttle) * ratio(gear) split 52.9/47.1 by the
 *           static axle loads (D-S2d-3 lever rule), halved per wheel
 *           (open diff), divided by the wheel radius (fx_req = T/r_w);
 *   brake = brake * BRAKE_MAX, same split, halved per wheel, signed to
 *           oppose v_fwd, zero when |v_fwd| <= V_EPS_BRAKE.
 * v_fwd is the ground speed along the car's heading, NOT world vz
 * (D-S3-32).
 * Net = drive + signed brake per wheel (D-S2d-5: the friction circle
 * caps the delivered force inside tyre_solve). Range (D-S2d-1): max
 * drive 4375 N/wheel (even-split bound; with the 53/47 split the real
 * per-wheel peaks are ~2312/2063 N), max brake 3174 N/wheel. */
void vrx_drivetrain_wheel_requests(fx32 rpm, fx32 throttle, fx32 brake,
                                   fx32 v_fwd, int gear,
                                   fx32 out[VRX_PHYS_WHEEL_COUNT]);


/* ---- Per car (buggy-1, D-BUG-2) --------------------------------------
 * The same functions with car `p`'s numbers (vrx_car_params.h): torque
 * scale, total ratios, rpm per m/s, brake capability, axle split from its
 * wheelbase, fx_req from each axle's wheel radius. The plain functions
 * above are these with the saloon (car 0), bit for bit. `drive` scales the
 * drive, not the brake (upgrades and damage, D-CRR-2); VRX_ONE = as built. */
fx32 vrx_drivetrain_ratio_car(const vrx_car_params *p, int gear);
fx32 vrx_drivetrain_kinematic_rpm_car(const vrx_car_params *p, fx32 v_mean,
                                      fx32 ratio_total);
void vrx_drivetrain_wheel_requests_car(const vrx_car_params *p, fx32 rpm,
                                       fx32 throttle, fx32 brake,
                                       fx32 v_fwd, int gear, fx32 drive,
                                       fx32 out[VRX_PHYS_WHEEL_COUNT]);

#endif /* VRX_PHYSICS_VRX_DRIVETRAIN_H */
