#ifndef VRX_CORE_VRX_SIM_H
#define VRX_CORE_VRX_SIM_H

/* S1c deterministic simulation harness (spec sections 7, 8.1, 18).
 * Conventions: docs/sim_harness.md, docs/fixed_point.md,
 * docs/coordinate_system.md.
 *
 * Rules: no wall-clock and no double in the simulation path - simulation
 * time is an integer tick counter; all state and physics are fx32 (Q16.16).
 * Telemetry formatting is pure (writes to a caller buffer); the engine
 * library never does I/O. */

#include <stdint.h>

#include "math/fx32.h"

/* ---- Timing (spec section 7) ---------------------------------------- */

#define VRX_SIM_HZ 60

/* dt = 1/60 s as Q16.16: round(65536/60) = 1092 units = 0.0166626 s
 * (-0.024 % from exact 1/60). Used only inside fx32 integration steps;
 * the tick counter itself is exact integer time. */
#define VRX_SIM_DT ((fx32)1092)

/* Wall-clock (integer ms) -> due sim ticks: floor(ms * 60/1000), i.e.
 * floor(ms * 3 / 50). Exact integer scheduling with zero drift; the
 * 50/3 ms sub-tick fraction is absorbed by the floor division, so no
 * remainder accumulator is needed. Tick k is due at the first whole ms
 * where floor(ms * 3 / 50) >= k. */
#define vrx_sim_ticks_due(elapsed_ms) ((int64_t)(elapsed_ms) * 3 / 50)

/* ---- Placeholder physics constants (S2 replaces these) -------------- */

#define VRX_SIM_MASS     ((fx32)(1200 * 65536)) /* 1200 kg   */
#define VRX_SIM_MAX_THRUST ((fx32)(8000 * 65536)) /* 8000 N */
#define VRX_SIM_MAX_BRAKE  ((fx32)(12000 * 65536)) /* 12000 N */
#define VRX_SIM_DRAG_C     ((fx32)(2 * 65536))    /* 2.0 N/(m/s)^2 */

/* With these constants the net force stays within +/-12000 N and speeds
 * stay below ~64 m/s, so v^2 (< 32768 for v <= 181 m/s) and every force
 * product remain inside Q16.16 range without saturation (docs/sim_harness.md). */

/* ---- State ----------------------------------------------------------- */

/* Vehicle state per spec section 8.1 with the S1a conventions applied
 * (world frame, SI units, angles in 16-bit wrapping turn units). S1c only
 * exercises the straight-line fields; the rest stays zero until S2. */
typedef struct vrx_vehicle_state {
    fx32 position[3];          /* m, world frame (+X right, +Y up, +Z fwd) */
    fx32 velocity[3];          /* m/s, world frame */
    fx_turn rotation[3];       /* turn units: yaw, pitch, roll (S2) */
    fx32 angular_velocity[3];  /* rad/s (S2) */
    fx32 engine_rpm;           /* rpm (S2) */
    fx32 steering_angle;       /* turn units, + = right */
    fx32 throttle;             /* 0..1, last applied input */
    fx32 brake;                /* 0..1, last applied input */
    fx32 wheel_speed[4];       /* m/s (S2) */
    fx32 suspension_length[4]; /* m (S2) */
    fx32 mass;                 /* kg */
    fx32 yaw_inertia;          /* kg m^2 (S2) */
} vrx_vehicle_state;

typedef struct vrx_sim_state {
    uint32_t tick;             /* sim ticks since reset; time = tick / 60 s */
    vrx_vehicle_state vehicle;
} vrx_sim_state;

/* Deterministic input: throttle/brake dimensionless 0..1 (clamped in
 * step), steering in turn units (+ = right). Straight-line placeholder
 * records steering but applies no turning force until S2. */
typedef struct vrx_sim_input {
    fx32 throttle;
    fx32 brake;
    fx32 steering;
} vrx_sim_input;

/* ---- API ------------------------------------------------------------- */

/* Zero the whole state and set mass to the configured placeholder mass. */
void vrx_sim_reset(vrx_sim_state *s);

/* Advance one fixed tick: apply forces, integrate velocity and position
 * in fx32, increment the tick counter. Pure function of (state, input). */
void vrx_sim_step(vrx_sim_state *s, const vrx_sim_input *input);

/* Format one telemetry line (tick, sim time, position, speed) into buf;
 * returns the snprintf-style length (truncation-safe). No I/O, no
 * wall-clock, no doubles in the values (float only for printing). */
int vrx_sim_telemetry_format(const vrx_sim_state *s, char *buf, int cap);

#endif /* VRX_CORE_VRX_SIM_H */
