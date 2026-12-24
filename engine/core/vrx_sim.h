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
#include "math/fx_vec3.h"
#include "physics/vrx_car_tune.h"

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

/* ---- Physics constants ---------------------------------------------- */

/* The saloon's values (buggy-1, D-BUG-2): the sim reads each car's own
 * from vrx_car_params.h; these stay for the tests and tools. */
#define VRX_SIM_MASS     ((fx32)(1200 * 65536)) /* 1200 kg   */
#define VRX_SIM_DRAG_C     ((fx32)(2 * 65536))    /* 2.0 N/(m/s)^2 */

/* S2d (D-S2d-6/D-S2d-8): the placeholder drive/brake constants are
 * retired - drive torque comes from the drivetrain curve
 * (vrx_drivetrain.h, peak 8750 N wheel force) and brake capability
 * from VRX_DRIVETRAIN_BRAKE_MAX (12000 N). Drag stays.
 * Range: the largest single force is the 12000 N brake and the
 * drag-limited speed stays below ~40 m/s, so v^2 (< 32768 for
 * v <= 181 m/s) and every force product remain inside Q16.16 range
 * without saturation (docs/sim_harness.md, D-S2d-1/2 range checks). */

/* ---- State ----------------------------------------------------------- */

/* Vehicle state per spec section 8.1 with the S1a conventions applied
 * (world frame, SI units, angles in 16-bit wrapping turn units). S1c only
 * exercises the straight-line fields; the rest stays zero until S2. */
typedef struct vrx_vehicle_state {
    fx32 position[3];          /* m, world frame (+X right, +Y up, +Z fwd) */
    fx32 velocity[3];          /* m/s, world frame */
    fx_turn rotation[3];       /* turn units: yaw, pitch, roll (S2) */
    fx32 angular_velocity[3];  /* rad/s (S2) */
    fx32 engine_rpm;           /* rpm (S2d: kinematic, idle-floored) */
    fx32 gear;                 /* 1..VRX_DRIVETRAIN_GEARS (S2d, D-S2d-4; reset -> 1),
                                * -1 in reverse (vrx_sim_set_reverse) */
    fx32 steering_angle;       /* turn units, + = right; the front wheels' own
                                * angle, wider than the input in a
                                * countersteer (D-CST-1) */
    fx32 throttle;             /* 0..1, last applied input */
    fx32 brake;                /* 0..1, last applied input */
    fx32 wheel_speed[4];       /* m/s (S2) */
    fx32 suspension_length[4]; /* m (S2) */
    fx32 mass;                 /* kg */
    fx32 yaw_inertia;          /* kg m^2, about the vertical (yaw) axis */
    fx32 pitch_inertia;        /* kg m^2, about the lateral (pitch) axis (S2a) */
    fx32 roll_inertia;         /* kg m^2, about the longitudinal (roll) axis (S2a) */
    int32_t car;               /* buggy-1 (D-BUG-2): which car's numbers
                                * (vrx_car_params_get); 0 = the saloon.
                                * Not in vrx_state_hash. */
} vrx_vehicle_state;

typedef struct vrx_sim_state {
    uint32_t tick;             /* sim ticks since reset; time = tick / 60 s */
    vrx_vehicle_state vehicle;
    /* S2a external test force: world-space force (N) applied at a body-space
     * offset (m, CoM -> application point). Zero unless a test sets them via
     * vrx_sim_set_external_force; the offset is transformed to world each
     * step. Kept in the state so vrx_sim_step stays a pure function of
     * (state, input). */
    fx_vec3 ext_force_world;
    fx_vec3 ext_offset_body;
    /* S3b-4 (D-S3-19/20): track-surface tracking. track_hint is the
     * window centre of the last vrx_track_detect() call (a stale hint
     * is recovered by the 64 m margin full-scan fallback); surface is
     * the vrx_surface of the car's current position. vrx_sim_reset's
     * memset clears both: hint 0 is a valid window centre and surface
     * 0 = dry asphalt = VRX_PHYS_MU_DEFAULT, so the cleared state is
     * physically identical to "no track". */
    int16_t track_hint;
    uint16_t surface;
    /* S3b-5 (D-S3-35): 1 when the car touched the track barrier in the
     * last step. Output only - the step never reads it. */
    uint16_t barrier_contact;
    /* Career mode (D-CRR-2, D-CRR-3): upgrades and damage. All zeros = the
     * car as built. Not in vrx_state_hash. */
    uint16_t damage_on;  /* 1 = hits damage the car */
    uint16_t tuned;      /* 1 = the factors below apply */
    vrx_car_tune tune;
    fx32 damage;         /* 0..VRX_ONE */
    fx32 k_drive, k_drag, k_grip; /* worked out from tune and damage when
                                   * they change */
    fx32 k_brake;
    /* Reverse gear (D-CRR-8), not in vrx_state_hash either. */
    uint16_t reverse_on;   /* 1 = the car has one */
    uint16_t reversing;    /* 1 = it is in reverse */
    uint16_t reverse_wait; /* ticks the brake has been held at rest */
    /* Manual transmission (D-TRN-2), not in vrx_state_hash either. */
    uint16_t manual; /* 1 = the gearbox does not shift by itself */
    int16_t shift;   /* asked for since the last step: +1 up, -1 down */
} vrx_sim_state;

/* Countersteer room (D-CST-1). While the car slides forwards by more than
 * VRX_SIM_STEER_LOCK (the driver's full lock on both machines) and the driver
 * steers into the slide, the front wheels follow the direction of travel, up
 * to VRX_SIM_COUNTER_LOCK; a part of full lock turns them that part of it.
 * Any other steering passes through unchanged. */
#define VRX_SIM_STEER_LOCK    ((fx32)2048)       /* turn units, 11.25 deg */
#define VRX_SIM_COUNTER_LOCK  ((fx32)4551)       /* turn units, 25 deg */
#define VRX_SIM_COUNTER_SPEED ((fx32)(3 * 65536)) /* m/s along the heading */

/* Deterministic input: throttle/brake dimensionless 0..1 (clamped in
 * step), steering in turn units (+ = right). S2c: steering turns the front
 * wheels about the body up axis; the full rack/column dynamics stay S2d. */
typedef struct vrx_sim_input {
    fx32 throttle;
    fx32 brake;
    fx32 steering;
} vrx_sim_input;

/* ---- Telemetry snapshot (S3d, D-S3-43) ------------------------------- */

/* Per-wheel values of one step. Wheel order 0=FL, 1=FR, 2=RL, 3=RR. */
typedef struct vrx_wheel_telemetry {
    fx32 slip_angle;        /* turn units, signed */
    fx32 slip_velocity;     /* m/s, longitudinal slip: wheel - ground speed */
    fx32 load;              /* N, normal load; 0 when airborne */
    fx32 fx;                /* N, along the wheel (+ = forward) */
    fx32 fy;                /* N, across the wheel (+ = right) */
    fx32 suspension_length; /* m */
    fx32 suspension_travel; /* m from free length, + = compressed */
    int in_contact;
} vrx_wheel_telemetry;

typedef struct vrx_sim_telemetry {
    fx32 mu;                /* grip multiplier used by the tyres */
    vrx_wheel_telemetry wheel[4];
} vrx_sim_telemetry;

/* ---- API ------------------------------------------------------------- */

/* Zero the whole state and set mass + the three placeholder inertias
 * (vrx_phys_*_DEFAULT) so the integrator divides by guaranteed non-zero
 * constants. Clears any external test force. */
void vrx_sim_reset(vrx_sim_state *s);

/* The same for car `car` (buggy-1, D-BUG-2): mass, inertias, ride height
 * and suspension from that car's numbers (vrx_car_params.h), and the car
 * number kept in the state so every step uses them. vrx_sim_reset is
 * vrx_sim_reset_car(s, 0). */
void vrx_sim_reset_car(vrx_sim_state *s, int car);

/* 1 when all four wheels hang at full droop: the car is in the air
 * (buggy-7, D-BUG-7; the chase cameras ease their height then). */
int vrx_sim_airborne(const vrx_vehicle_state *v);

/* Career mode, after a reset. Upgrades of the car (NULL = as built). */
void vrx_sim_set_tune(vrx_sim_state *s, const vrx_car_tune *tune);

/* Damage of the car, clamped to 0..VRX_ONE; `on` 0 = no damage, ever. At
 * full damage the car has VRX_SIM_DAMAGE_ACCEL less acceleration and
 * VRX_SIM_DAMAGE_SPEED less top speed, in proportion below. */
#define VRX_SIM_DAMAGE_ACCEL ((fx32)19661) /* 0.30 */
#define VRX_SIM_DAMAGE_SPEED ((fx32)13107) /* 0.20 */
void vrx_sim_set_damage(vrx_sim_state *s, int on, fx32 damage);

/* A hit that changed the velocity by (dvx, dvz) m/s: damage `rate` per m/s
 * over VRX_SIM_HIT_FREE, so scraping and leaning are free. Does nothing
 * with damage off. The step calls it for barriers, the race for cars:
 * cars going the same way change each other's speed little, so a bump
 * counts more per m/s. */
#define VRX_SIM_HIT_FREE ((fx32)32768) /* 0.5 m/s */
#define VRX_SIM_HIT_WALL ((fx32)590)   /* 0.009 per m/s */
#define VRX_SIM_HIT_CAR  ((fx32)1311)  /* 0.02 per m/s */
void vrx_sim_hit(vrx_sim_state *s, fx32 dvx, fx32 dvz, fx32 rate);

/* Reverse gear (D-CRR-8), off after a reset: the scripted drivers hold the
 * brake at rest. With it on, the brake held for VRX_SIM_REVERSE_TICKS at a
 * standstill selects reverse; then the brake drives the car backwards, up to
 * VRX_SIM_REVERSE_SPEED, and the throttle brakes it and, once it stands,
 * selects first gear again. vehicle.throttle and .brake hold what the pedals
 * do, not which one is pressed. */
#define VRX_SIM_REVERSE_TICKS 18u                  /* 0.3 s */
#define VRX_SIM_REVERSE_SPEED ((fx32)(8 * 65536)) /* m/s */
void vrx_sim_set_reverse(vrx_sim_state *s, int on);

/* Manual transmission (D-TRN-2), off after a reset. With it on, the gear only
 * changes through vrx_sim_shift, by one gear in the next step: up always, down
 * unless the engine would go over the redline. Gears 1 to 4 have a rev
 * limiter: no drive at or above the redline. Nothing stalls: any gear pulls
 * away, a high one slowly. Reverse works as with the automatic, from any gear,
 * and leaves the car in first. */
void vrx_sim_set_manual(vrx_sim_state *s, int on);

/* Ask for a gear up (step > 0) or down (step < 0); nothing in reverse or
 * with the automatic. */
void vrx_sim_shift(vrx_sim_state *s, int step);

/* Set the S2a external test force (world frame, N) and its application
 * offset relative to the CoM (body frame, m). Pass zeros to remove it.
 * vrx_sim_step transforms the offset to world and folds force + offset
 * moment into the rigid-body integration. */
void vrx_sim_set_external_force(vrx_sim_state *s, fx_vec3 force_world,
                                fx_vec3 offset_body);

/* Advance one fixed tick: apply forces, integrate velocity and position
 * in fx32, increment the tick counter. Pure function of (state, input). */
void vrx_sim_step(vrx_sim_state *s, const vrx_sim_input *input);

/* vrx_sim_step that also copies the step's per-wheel values into *out
 * (caller-owned; NULL = plain step). Write-only for the step: the state
 * evolves bit-identically with or without it (D-S3-43). */
void vrx_sim_step_telemetry(vrx_sim_state *s, const vrx_sim_input *input,
                            vrx_sim_telemetry *out);

/* Format one telemetry line (tick, sim time, position, speed) into buf;
 * returns the snprintf-style length (truncation-safe). No I/O, no
 * wall-clock, no doubles in the values (float only for printing). */
int vrx_sim_telemetry_format(const vrx_sim_state *s, char *buf, int cap);

#endif /* VRX_CORE_VRX_SIM_H */
