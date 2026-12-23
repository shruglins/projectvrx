#ifndef VRX_AI_VRX_OPPONENT_H
#define VRX_AI_VRX_OPPONENT_H

/* Opponent car (S5, D-S5-14, D-S5-16): a light line-following motion model
 * instead of the player's full tyre and suspension step, because six full
 * steps do not fit the Saturn's frame (D-S4-19).
 *
 * The body is a vrx_vehicle_state so the barrier solve, car-to-car contact
 * and the render scene treat every car the same way. Only position,
 * velocity, yaw, yaw rate, steering angle and wheel speeds change; the
 * suspension lengths keep their vrx_sim_reset values. On a circuit with
 * relief (S5-7, D-S5-22) the body sits at the ride height above the ground
 * under its centre and pitches and rolls with the ground's slope; it does
 * not feel gravity on slopes and never leaves the ground.
 *
 * Driving (vrx_opponent_step): follow the line from vrx_line.h at its
 * target speed, keep distance to a car ahead, switch to the overtaking
 * line when blocked and the other line is clear, switch back when past.
 * fx32 only, no I/O, no heap; no SDL or console headers (spec
 * principle 1). Needs vrx_line_init after vrx_track_init. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "math/fx32.h"
#include "world/vrx_track.h"

/* Motion limits (D-S5-14). Tune by driving. */
#define VRX_OPP_ACCEL      ((fx32)229376)  /* 3.5 m/s^2 */
#define VRX_OPP_BRAKE      ((fx32)458752)  /* 7.0 m/s^2, as the line */
#define VRX_OPP_WET_BRAKE  ((fx32)589824)  /* 9.0 m/s^2 times the grip of a wet
                                           * road, at most (D-RAIN-3) */
#define VRX_OPP_GRIP_MARGIN ((fx32)85197) /* 1.3: steering grip / a_lat */
#define VRX_OPP_YAW_ACCEL  ((fx32)393216)  /* 6.0 rad/s^2 */
#define VRX_OPP_PIVOT_YAW  ((fx32)45875)   /* 0.7 rad/s turning at rest */
#define VRX_OPP_PIVOT_SPEED ((fx32)131072) /* 2.0 m/s: below it, pivot */
/* Control (D-S5-16). */
#define VRX_OPP_LOOK_BASE  ((fx32)(6 * 65536)) /* m */
#define VRX_OPP_LOOK_TIME  ((fx32)26214)   /* 0.4 s of travel */
#define VRX_OPP_FOLLOW     ((fx32)(12 * 65536)) /* m: car ahead counts,
                                         * plus the braking distance */
#define VRX_OPP_FOLLOW_MAX ((fx32)(100 * 65536))
#define VRX_OPP_LANE       ((fx32)144179)  /* 2.2 m: same lane */
#define VRX_OPP_YIELD      ((fx32)98304)   /* 1.5 m/s slower to drop back */
#define VRX_OPP_SIDE       ((fx32)(3 * 65536)) /* m: alongside, keep apart */
#define VRX_OPP_CAR_LENGTH ((fx32)(13 * 32768)) /* 6.5 m CoM to CoM: a 2 m gap */
#define VRX_OPP_CLEAR      ((fx32)(8 * 65536)) /* m clear to switch back */
#define VRX_OPP_LINE_HOLD  120u            /* ticks on a line, at least */
/* Recovery (D-S5-17): no forward progress for this long, nobody within
 * VRX_OPP_STUCK_CLEAR: back on the racing line, standing. */
#define VRX_OPP_STUCK_TICKS 180u
#define VRX_OPP_STUCK_CLEAR ((fx32)(8 * 65536))
/* Upgraded top speed only where the line is still flat out this many
 * segments on (about 19 m), so the car is back at the corner's braking
 * speed when it starts (D-CRR-2). */
#define VRX_OPP_TOP_AHEAD 10
/* Better brakes (D-CRR-9): the end of a braking zone is looked for in steps
 * of this many segments, at most this many times. */
#define VRX_OPP_BRAKE_STEP  4
#define VRX_OPP_BRAKE_LOOKS 16

/* Brake lights: a tick that slows the car by more than LIGHT_DECEL counts
 * 2 up, any other 1 down; on from LIGHT_ON, off at 0. */
#define VRX_OPP_LIGHT_DECEL ((fx32)196608) /* 3 m/s^2 */
#define VRX_OPP_LIGHT_ON    8
#define VRX_OPP_LIGHT_MAX   16

typedef struct vrx_opponent {
    vrx_vehicle_state body;
    int16_t track_hint;      /* last nearest segment (vrx_track_detect) */
    uint16_t surface;        /* vrx_surface under the car */
    uint16_t barrier_contact;/* 1 when the barrier was touched last tick */
    uint16_t held;           /* 1 = parked: the step does not move it */
    fx32 skill;              /* 0..1 scale of target speed and accel */
    fx32 blend;              /* 0 = racing line .. VRX_ONE = overtaking */
    uint16_t line;           /* line being moved to: VRX_LINE_* */
    uint16_t line_ticks;     /* ticks since the last line change */
    fx32 speed_cap;          /* m/s from the car ahead; 0 = none */
    fx32 avoid;              /* m sideways away from cars alongside */
    int16_t progress_seg;    /* farthest segment reached lately */
    uint16_t stuck_ticks;    /* ticks without forward progress */
    fx32 ride_y;             /* CoM height above the ground (reset value) */
    fx_turn ride_pitch;      /* pitch on level ground (reset value) */
    /* Jumps (buggy-9, D-BUG-8), cars with vrx_car_params opp_air only:
     * 1 while the wheels hang (the spring does not push); the body's
     * vertical speed (m/s); the ride height over the ground under the
     * car last tick (m). */
    uint16_t air;
    fx32 vy;
    fx32 path_y;
    /* Its spring and dampers per kg (4 k / m, 4 c / m) and static sag,
     * worked out once at reset (vrx_car_params). */
    fx32 spring_k, sag, damp_bump, damp_rebound;
    /* Upgrades (career mode, D-CRR-2), only with `tuned`: factors of the
     * top speed, of the speed in corners (the square root of the grip),
     * of the acceleration, of the grip and of the braking. */
    uint16_t tuned;
    fx32 k_top, k_corner, k_accel, k_grip, k_brake;
    /* Brake lights (D-BRK-1), looks only. body.brake flickers from tick to
     * tick while the car follows the line's falling speed, so the lights
     * follow the slowing down itself, evened out over some ticks. */
    uint8_t brake_light; /* 1 = on */
    uint8_t brake_count; /* 0..VRX_OPP_LIGHT_MAX */
} vrx_opponent;

/* Where a car is on the track, for the others to see (D-S5-16): nearest
 * segment, how far past its centre (m), sideways offset (m, + = right)
 * and speed along the track. */
typedef struct vrx_car_track {
    int16_t segment;
    fx32 along;
    fx32 lateral;
    fx32 speed;
    uint8_t found;     /* 1 = `hit` is the answer to that search */
    vrx_track_hit hit;
} vrx_car_track;

/* Fill *out for body v, searching from segment `hint`. */
void vrx_car_track_get(const vrx_vehicle_state *v, int hint,
                       vrx_car_track *out);

/* Standing car at the origin, yaw 0, held, skill 1, racing line. */
void vrx_opponent_reset(vrx_opponent *o);

/* The same with car `car`'s ride height and suspension (buggy-1,
 * D-BUG-2); the body keeps the car number. */
void vrx_opponent_reset_car(vrx_opponent *o, int car);

/* The upgrades of this car (career mode, D-CRR-2); after a reset. NULL or
 * all zeros = as built, bit for bit. */
void vrx_opponent_tune(vrx_opponent *o, const vrx_car_tune *tune);

/* Put the car at (x, z) facing yaw, at standstill, on the ground there.
 * Suspension stays at its reset values. */
void vrx_opponent_place(vrx_opponent *o, fx32 x, fx32 z, fx_turn yaw);

/* Advance one tick. `cars` says where every car in the race is, `self` is
 * this car's index in it. A held car does not move. */
void vrx_opponent_step(vrx_opponent *o, const vrx_car_track *cars,
                       int count, int self);

#endif /* VRX_AI_VRX_OPPONENT_H */
