#ifndef VRX_PHYSICS_VRX_CAR_PARAMS_H
#define VRX_PHYSICS_VRX_CAR_PARAMS_H

/* Per-car physics numbers (buggy-1, D-BUG-2). One physics code, one set of
 * numbers per car. Before this every value was a compile-time constant in
 * vrx_physics.h / vrx_drivetrain.h / vrx_sim.h, and all three cars shared
 * them (D-CAR-1). The table is const (read by the PC and by the Saturn's
 * second CPU with no set-up), indexed by the car number kept in the
 * vehicle state (vrx_vehicle_state.car), which follows the car model ids
 * (vrx_car_model_id): 0 Autobahn 3, 1 Henry F, 2 Bird Roadster.
 *
 * The three saloons carry exactly the old constants, so every race and
 * test result is bit-identical (the old macros stay as the saloon values
 * for the tests and tools that use them). A zero-filled state (car 0) is
 * the saloon. Range limits for new entries: docs/physics.md "Per-car
 * parameter table". fx32 only, no I/O. */

#include "math/fx32.h"

#define VRX_CAR_GEARS 5
#define VRX_CAR_SPLIT_LEVER ((fx32)-1)

typedef struct vrx_car_params {
    /* Body (kg, kg m^2). */
    fx32 mass;
    fx32 yaw_inertia;
    fx32 pitch_inertia;
    fx32 roll_inertia;
    /* Geometry (m, body frame, origin at the CoM). */
    fx32 track_half;      /* mount x = +-track_half */
    fx32 wb_front;        /* front axle z = +wb_front */
    fx32 wb_rear;         /* rear axle z = -wb_rear */
    fx32 mount_drop;      /* mount y = -mount_drop */
    fx32 cg_height;       /* CoM above the ground at static ride */
    /* Suspension (m, N/m, N s/m). */
    fx32 sus_free;
    fx32 sus_min;         /* bump-stop travel limit */
    fx32 sus_max;         /* full-droop travel limit */
    fx32 spring_rate;
    fx32 damping;         /* bump: while the strut shortens */
    fx32 damping_rebound; /* while it extends (buggy-2); = damping for
                           * the saloon, which then computes as before */
    /* Cushioned bump stop (buggy-2): an extra load k * x^2 / zone over the
     * last `zone` metres above sus_min (x = sus_min + zone - length),
     * progressive, k * zone at the hard stop. zone 0 = off (saloon). */
    fx32 bumpstop_zone;
    fx32 bumpstop_rate;
    /* Tyres: cornering stiffness (Q16.16 raw of N per turn unit) and
     * longitudinal slip stiffness (N per m/s). */
    fx32 corner_stiff;
    fx32 slip_stiff;
    /* Wheels, [0] front axle, [1] rear axle (m, kg m^2). */
    fx32 wheel_radius[2];
    fx32 wheel_inertia[2];
    /* Drivetrain: engine rpm per m/s of mean wheel speed per unit of total
     * ratio, 60 / (2 pi r_w), stored so the saloon value stays the exact
     * old constant; torque curve scale (1.0 = the D-S2d-2 curve); total
     * ratios (gear * final drive) for gears 1..5. */
    fx32 rpm_per_mps;
    fx32 torque_scale;
    /* Share of the drive on the front axle; VRX_CAR_SPLIT_LEVER = the
     * static axle-load split of D-S2d-3 (saloon). The brake keeps the
     * load split. */
    fx32 drive_front;
    fx32 ratio_total[VRX_CAR_GEARS];
    /* Drag (N per (m/s)^2) and brake capability (N total). */
    fx32 drag_c;
    fx32 brake_max;
    /* Landing assist strength 0..1 (buggy-3, D-BUG-4): while all four
     * wheels are in the air, yaw damping and pitch/roll eased toward the
     * ground below. 0 = off (saloon). */
    fx32 landing_assist;
    /* Pace of the car as a light-model opponent (buggy-6, D-BUG-6):
     * acceleration (m/s^2, times the skill), steering grip over the
     * line's planned a_lat, and a scale of the line's target speed.
     * Saloon = VRX_OPP_ACCEL, VRX_OPP_GRIP_MARGIN, 1.0 (bit for bit). */
    fx32 opp_accel;
    fx32 opp_grip_margin;
    fx32 opp_speed;
    /* 1 = as an opponent it leaves the ground off jump lips and crests
     * and flies (buggy-9, D-BUG-8); 0 = glued to the ground (saloon). */
    fx32 opp_air;
} vrx_car_params;

/* Cars in the table: the three saloons and the buggy (car model ids). */
#define VRX_CAR_PARAMS_COUNT 4
#define VRX_CAR_PARAMS_BUGGY 3

/* Numbers of car `car`; out of range gives car 0. Never NULL. */
const vrx_car_params *vrx_car_params_get(int car);

#endif /* VRX_PHYSICS_VRX_CAR_PARAMS_H */
