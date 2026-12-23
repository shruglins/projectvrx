/* Opponent car (S5-1, S5-3; D-S5-14, D-S5-16). See vrx_opponent.h. */

#include "ai/vrx_opponent.h"

#include <stddef.h>
#include <string.h>

#include "ai/vrx_line.h"
#include "core/vrx_prof.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "physics/vrx_barrier.h"
#include "physics/vrx_car_params.h"
#include "physics/vrx_physics.h"
#include "world/vrx_track.h"
#include "world/vrx_weather.h"

void vrx_opponent_reset(vrx_opponent *o)
{
    vrx_opponent_reset_car(o, 0);
}

void vrx_opponent_reset_car(vrx_opponent *o, int car)
{
    vrx_sim_state s;

    memset(o, 0, sizeof *o);
    vrx_sim_reset_car(&s, car); /* static attitude and suspension of the
                                  * frozen car */
    o->body = s.vehicle;
    o->ride_y = s.vehicle.position[1];
    o->ride_pitch = s.vehicle.rotation[1];
    {
        const vrx_car_params *cp = vrx_car_params_get(car);

        o->spring_k = 4 * fx32_div(cp->spring_rate, cp->mass);
        o->sag = fx32_div(VRX_PHYS_GRAVITY, o->spring_k);
        o->damp_bump = 4 * fx32_div(cp->damping, cp->mass);
        o->damp_rebound = 4 * fx32_div(cp->damping_rebound, cp->mass);
    }
    o->held = 1;
    o->skill = VRX_ONE;
    o->line = VRX_LINE_RACING;
}

void vrx_opponent_tune(vrx_opponent *o, const vrx_car_tune *tune)
{
    o->tuned = tune != NULL &&
               (tune->speed != 0 || tune->accel != 0 || tune->grip != 0 ||
                tune->brake != 0);
    if (!o->tuned) {
        return;
    }
    o->k_top = fx32_add(VRX_ONE, tune->speed);
    o->k_accel = fx32_add(VRX_ONE, tune->accel);
    o->k_grip = fx32_add(VRX_ONE, tune->grip);
    o->k_corner = vrx_line_sqrt(o->k_grip); /* v^2 = a_lat R */
    o->k_brake = fx32_add(VRX_ONE, tune->brake);
}

/* Target speed of the line at segment `seg`, between the racing line and
 * the overtaking one as the car is. */
static fx32 line_speed(const vrx_opponent *o, int seg)
{
    fx32 a = vrx_line_speed(VRX_LINE_RACING, seg);

    return fx32_add(a, fx32_mul(fx32_sub(vrx_line_speed(VRX_LINE_OVERTAKE,
                                                        seg), a),
                                o->blend));
}

/* How much faster than v (the line's speed at seg) a car with better brakes
 * may still be there (D-CRR-9). In a braking zone that ends at the speed
 * low, v^2 = low^2 + 2 a d, so braking k times harder allows v^2 +
 * (k - 1)(v^2 - low^2), to first order v + (k - 1)(v^2 - low^2) / 2v. */
static fx32 later_braking(const vrx_opponent *o, int seg, fx32 v)
{
    fx32 low = v;
    int i;

    for (i = 0; i < VRX_OPP_BRAKE_LOOKS; i++) {
        fx32 next;

        seg += VRX_OPP_BRAKE_STEP;
        next = vrx_line_speed(VRX_LINE_RACING, seg);
        if (next >= low) {
            break;
        }
        low = next;
    }
    if (low >= v || v <= 0) {
        return 0;
    }
    return fx32_div(fx32_mul(fx32_sub(o->k_brake, VRX_ONE),
                             fx32_sub(fx32_mul(v, v), fx32_mul(low, low))),
                    2 * v);
}

/* That speed with the upgrades (D-CRR-2): the line was planned for a car as
 * built, its corners and braking go with the grip, its straights with the
 * top speed, the start of its braking with the brakes. */
static fx32 tuned_speed(const vrx_opponent *o, int seg, fx32 v)
{
    fx32 top = fx32_mul(VRX_LINE_V_TOP, o->k_top);

    if (v >= VRX_LINE_V_TOP &&
        line_speed(o, seg + VRX_OPP_TOP_AHEAD) >= VRX_LINE_V_TOP) {
        return top;
    }
    if (o->k_brake != VRX_ONE) {
        v = fx32_add(v, later_braking(o, seg, v));
    }
    v = fx32_mul(v, o->k_corner);
    return v > top ? top : v;
}

/* S5-7 (D-S5-22): sit on the ground under the centre, pitched and rolled
 * with its slope. Nothing to do on a flat circuit, where the reset height
 * and attitude are already right. */
static void opponent_on_ground(vrx_opponent *o)
{
    vrx_vehicle_state *v = &o->body;
    vrx_track_ground g;
    fx32 s, c, up, right;

    if (!vrx_track_has_relief() ||
        !vrx_track_ground_at(v->position, o->track_hint, &g)) {
        return;
    }
    s = fx_sin(v->rotation[0]);
    c = fx_cos(v->rotation[0]);
    up = fx32_add(fx32_mul(g.slope[0], s), fx32_mul(g.slope[1], c));
    right = fx32_sub(fx32_mul(g.slope[0], c), fx32_mul(g.slope[1], s));
    v->position[1] = fx32_add(o->ride_y, g.height);
    v->rotation[1] = (fx_turn)(o->ride_pitch + fx_atan2(up, VRX_ONE));
    /* + roll dips the right side: ground falling to the right. */
    v->rotation[2] = fx_atan2(fx32_sub(VRX_ZERO, right), VRX_ONE);
}

/* buggy-9 (D-BUG-8): jumps for cars with opp_air. The body rides on one
 * spring and damper over the ground under its centre, the car's own
 * numbers for all four wheels (vrx_car_params: spring_rate, damping,
 * damping_rebound, mass, sus_free/min/max): x = body height over its ride
 * height. The spring pushes only while it is compressed (x below the
 * static sag g m / 4k): above that the wheels hang and the body flies
 * under gravity, so it leaves the ground off jump lips and sharp crests
 * and lands with a dip, as the player's car. Speed and heading are kept in
 * the air, pitch and roll ease toward the ground below. */
static void opponent_flight(vrx_opponent *o)
{
    vrx_vehicle_state *v = &o->body;
    const vrx_car_params *cp = vrx_car_params_get(v->car);
    vrx_track_ground g;
    fx32 s, c, up, right, ground_y, vy_g, x, a, k, sag, low;
    fx_turn pitch, roll;

    if (!vrx_track_ground_at(v->position, o->track_hint, &g)) {
        o->air = 0; /* off the map: as before, nothing changes */
        return;
    }
    s = fx_sin(v->rotation[0]);
    c = fx_cos(v->rotation[0]);
    up = fx32_add(fx32_mul(g.slope[0], s), fx32_mul(g.slope[1], c));
    right = fx32_sub(fx32_mul(g.slope[0], c), fx32_mul(g.slope[1], s));
    pitch = (fx_turn)(o->ride_pitch + fx_atan2(up, VRX_ONE));
    roll = fx_atan2(fx32_sub(VRX_ZERO, right), VRX_ONE);
    ground_y = fx32_add(o->ride_y, g.height);
    vy_g = fx32_sub(ground_y, o->path_y) * VRX_SIM_HZ;
    o->path_y = ground_y;

    /* Spring per kg (4 k / m, 1/s^2) and the static sag. */
    k = o->spring_k;
    sag = o->sag;
    x = fx32_sub(v->position[1], ground_y);
    a = fx32_sub(VRX_ZERO, VRX_PHYS_GRAVITY);
    o->air = x >= sag;
    if (!o->air) {
        fx32 dv = fx32_sub(o->vy, vy_g);
        fx32 d = dv < 0 ? o->damp_bump : o->damp_rebound;

        a = fx32_add(a, fx32_sub(fx32_mul(k, fx32_sub(sag, x)),
                                 fx32_mul(d, dv)));
    }
    o->vy = fx32_add(o->vy, fx32_mul(a, VRX_SIM_DT));
    v->position[1] = fx32_add(v->position[1], fx32_mul(o->vy, VRX_SIM_DT));
    /* Bottomed out: the body stops at the bump stop. */
    low = fx32_sub(ground_y, fx32_sub(fx32_sub(cp->sus_free, sag),
                                      cp->sus_min));
    if (v->position[1] < low) {
        v->position[1] = low;
        if (o->vy < vy_g) {
            o->vy = vy_g;
        }
    }
    if (o->air) {
        v->rotation[1] = (fx_turn)(v->rotation[1] +
                                   (int16_t)(pitch - v->rotation[1]) / 8);
        v->rotation[2] = (fx_turn)(v->rotation[2] +
                                   (int16_t)(roll - v->rotation[2]) / 8);
    } else {
        v->rotation[1] = pitch;
        /* + roll dips the right side: ground falling to the right. */
        v->rotation[2] = roll;
    }
}

void vrx_opponent_place(vrx_opponent *o, fx32 x, fx32 z, fx_turn yaw)
{
    vrx_vehicle_state *v = &o->body;
    vrx_track_hit hit;
    int i;

    v->position[0] = x;
    v->position[2] = z;
    v->rotation[0] = yaw;
    for (i = 0; i < 3; i++) {
        v->velocity[i] = VRX_ZERO;
        v->angular_velocity[i] = VRX_ZERO;
    }
    for (i = 0; i < 4; i++) {
        v->wheel_speed[i] = VRX_ZERO;
    }
    v->steering_angle = VRX_ZERO;
    v->throttle = VRX_ZERO;
    v->brake = VRX_ZERO;
    o->track_hint = 0;
    o->surface = VRX_SURFACE_DRY_ASPHALT;
    if (vrx_track_detect(v->position, -1, &hit)) {
        o->track_hint = (int16_t)hit.segment;
        o->surface = hit.surface_type;
    }
    o->progress_seg = o->track_hint;
    o->stuck_ticks = 0;
    opponent_on_ground(o);
    o->air = 0;
    o->vy = 0;
    o->path_y = v->position[1];
}

static fx32 clampf(fx32 x, fx32 lo, fx32 hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

static fx32 absf(fx32 x)
{
    return x < 0 ? -x : x;
}

/* Turn units (signed) -> radians. */
static fx32 turn_rad(int t)
{
    return (fx32)(((int64_t)t * VRX_2PI) >> 16);
}

/* Signed distance (m) along the track from car a to car b, the short way
 * round: whole segments plus each car's place within its segment. */
static fx32 along(const vrx_car_track *a, const vrx_car_track *b)
{
    int n = vrx_line_count(), d = b->segment - a->segment;

    if (d > n / 2) {
        d -= n;
    } else if (d < -(n / 2)) {
        d += n;
    }
    return fx32_add(d * vrx_line_segment_length(),
                    fx32_sub(b->along, a->along));
}

/* Sideways position (m) of line blend `blend` at segment `seg`. */
static fx32 lane_at(int seg, fx32 blend)
{
    fx32 a = vrx_line_offset(VRX_LINE_RACING, seg);

    return fx32_add(a, fx32_mul(fx32_sub(vrx_line_offset(VRX_LINE_OVERTAKE,
                                                         seg),
                                         a),
                                blend));
}

/* Is a car on `line` between `behind` metres back and `front` ahead? */
static int lane_taken(const vrx_car_track *cars, int count, int self,
                      int line, fx32 behind, fx32 front)
{
    int i;

    for (i = 0; i < count; i++) {
        fx32 ahead;

        if (i == self) {
            continue;
        }
        ahead = along(&cars[self], &cars[i]);
        if (ahead > -behind && ahead < front &&
            absf(fx32_sub(cars[i].lateral,
                          vrx_line_offset(line, cars[i].segment))) <
                VRX_OPP_LANE) {
            return 1;
        }
    }
    return 0;
}

/* The braking of a car as built. 7 m/s^2 is what the dry road gives with
 * something to spare; in rain no more than the tyres hold there, which is
 * also what the line is planned for (D-RAIN-3). */
static fx32 road_braking(fx32 friction)
{
    fx32 most = fx32_mul(VRX_OPP_WET_BRAKE, friction);

    return vrx_weather_get() != VRX_WEATHER_DRY && most < VRX_OPP_BRAKE
               ? most
               : VRX_OPP_BRAKE;
}

/* Keep apart from cars alongside, cap the speed for the nearest car ahead
 * on this car's path, and pick the line (D-S5-16). Track coordinates, so
 * it works the same in a curve as on a straight. */
static void traffic(vrx_opponent *o, const vrx_car_track *cars, int count,
                    int self, fx32 u, fx32 want, fx32 brake)
{
    const vrx_car_track *me = &cars[self];
    fx32 range, best, cap = 0;
    int i, blocked = 0, leader = -1;

    /* Far enough to slow from u to a stop at 80 % of the braking limit. */
    range = fx32_add(VRX_OPP_FOLLOW,
                     fx32_div(fx32_mul(u, u),
                              fx32_mul(brake, 85197 /* 1.3 */)));
    range = range > VRX_OPP_FOLLOW_MAX ? VRX_OPP_FOLLOW_MAX : range;
    best = range;
    o->avoid = 0;
    for (i = 0; i < count; i++) {
        fx32 ahead, side;

        if (i == self) {
            continue;
        }
        ahead = along(me, &cars[i]);
        side = fx32_sub(cars[i].lateral, me->lateral);
        /* Alongside: steer away from it, more the closer it is. Where the
         * two lines cross this keeps cars side by side. */
        if (absf(ahead) < VRX_OPP_CAR_LENGTH && absf(side) < VRX_OPP_SIDE) {
            fx32 push = fx32_sub(VRX_OPP_SIDE, absf(side)) * 3 / 2;
            o->avoid = side > 0 ? fx32_sub(o->avoid, push)
                                : fx32_add(o->avoid, push);
        }
        /* Ahead on this car's path, or overlapping it alongside while a
         * little in front: let it go first. */
        if (ahead <= 0 || ahead >= best ||
            (absf(fx32_sub(cars[i].lateral,
                           lane_at(cars[i].segment, o->blend))) >=
                 VRX_OPP_LANE &&
             (ahead >= VRX_OPP_CAR_LENGTH || absf(side) >= VRX_OPP_LANE))) {
            continue;
        }
        best = ahead;
        leader = i;
    }
    if (leader >= 0) {
        fx32 ahead = best;
        fx32 side = fx32_sub(cars[leader].lateral, me->lateral);
        /* The speed from which 80 % braking matches its speed a car
         * length behind it. */
        fx32 uo = cars[leader].speed > 0 ? cars[leader].speed : 0;
        fx32 room = fx32_sub(ahead, VRX_OPP_CAR_LENGTH);

        room = room > 0 ? room : 0;
        cap = vrx_line_sqrt(fx32_add(
            fx32_mul(uo, uo),
            fx32_mul(fx32_mul(2 * brake, 52429 /* 0.8 */),
                     room)));
        if (ahead < VRX_OPP_CAR_LENGTH && absf(side) < VRX_OPP_LANE) {
            /* Overlapping alongside: drop back behind it. */
            cap = fx32_sub(uo, VRX_OPP_YIELD);
            cap = cap > 0 ? cap : 0;
        }
        blocked = uo < fx32_sub(want, VRX_HALF);
    }
    /* A cap of 0 means none, so a stopped car ahead gives a tiny one. */
    o->speed_cap = best < range && cap == 0 ? 1 : cap;

    if (o->line_ticks < VRX_OPP_LINE_HOLD) {
        return;
    }
    if (o->line == VRX_LINE_RACING) {
        if (blocked && !lane_taken(cars, count, self, VRX_LINE_OVERTAKE,
                                   6 * VRX_ONE, best + 10 * VRX_ONE)) {
            o->line = VRX_LINE_OVERTAKE;
            o->line_ticks = 0;
        }
    } else if (!lane_taken(cars, count, self, VRX_LINE_RACING, VRX_OPP_CLEAR,
                           range)) {
        o->line = VRX_LINE_RACING;
        o->line_ticks = 0;
    }
}

void vrx_car_track_get(const vrx_vehicle_state *v, int hint,
                       vrx_car_track *out)
{
    vrx_track_hit hit;

    out->segment = (int16_t)hint;
    out->lateral = 0;
    out->along = 0;
    out->speed = 0;
    out->found = 0;
    if (vrx_track_detect(v->position, hint, &hit)) {
        const vrx_track_segment *sg = &vrx_track_segments()[hit.segment];
        const fx32 *t = sg->tangent;

        out->found = 1;
        out->hit = hit;
        out->segment = (int16_t)hit.segment;
        out->lateral = hit.lateral_offset;
        out->along = fx32_add(
            fx32_mul(fx32_sub(v->position[0], sg->center[0]), t[0]),
            fx32_mul(fx32_sub(v->position[2], sg->center[2]), t[2]));
        out->speed = fx32_add(fx32_mul(v->velocity[0], t[0]),
                              fx32_mul(v->velocity[2], t[2]));
    }
}

/* No reverse gear (D-S2d-6): a car that makes no progress for
 * VRX_OPP_STUCK_TICKS is put back on the racing line, standing, as soon as
 * no other car is near (D-S5-17). Returns 1 when it moved the car. */
static int recover(vrx_opponent *o, const vrx_car_track *cars, int count,
                   int self)
{
    const vrx_track_segment *sg;
    int n = vrx_line_count(), seg = cars[self].segment, i;
    int step = seg - o->progress_seg;
    fx32 p[2];

    if (step > n / 2) {
        step -= n;
    } else if (step < -(n / 2)) {
        step += n;
    }
    if (step > 0) {
        o->progress_seg = (int16_t)seg;
        o->stuck_ticks = 0;
        return 0;
    }
    if (o->stuck_ticks < VRX_OPP_STUCK_TICKS) {
        o->stuck_ticks++;
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (i != self &&
            absf(along(&cars[self], &cars[i])) < VRX_OPP_STUCK_CLEAR &&
            absf(fx32_sub(cars[i].lateral,
                          vrx_line_offset(VRX_LINE_RACING, seg))) <
                VRX_OPP_STUCK_CLEAR) {
            return 0; /* wait until it is clear */
        }
    }
    sg = &vrx_track_segments()[seg];
    vrx_line_point(seg, 0, p);
    vrx_opponent_place(o, p[0], p[1], fx_atan2(sg->tangent[0], sg->tangent[2]));
    o->line = VRX_LINE_RACING;
    o->line_ticks = 0;
    o->blend = 0;
    return 1;
}

/* The brake lights after a tick that took the speed from u0 to u1. */
static void brake_light(vrx_opponent *o, fx32 u0, fx32 u1)
{
    if (!o->air &&
        fx32_sub(u0, u1) > fx32_mul(VRX_OPP_LIGHT_DECEL, VRX_SIM_DT)) {
        o->brake_count = (uint8_t)(o->brake_count + 2 < VRX_OPP_LIGHT_MAX
                                       ? o->brake_count + 2
                                       : VRX_OPP_LIGHT_MAX);
    } else if (o->brake_count > 0) {
        o->brake_count--;
    }
    if (o->brake_count >= VRX_OPP_LIGHT_ON) {
        o->brake_light = 1;
    } else if (o->brake_count == 0) {
        o->brake_light = 0;
    }
}

void vrx_opponent_step(vrx_opponent *o, const vrx_car_track *cars,
                       int count, int self)
{
    vrx_vehicle_state *v = &o->body;
    vrx_track_hit hit;
    fx32 s, co, u, u0, w, grip, look, target[2], want, err_sin, wd, dw, lat;
    fx32 seg_len = vrx_line_segment_length();
    int seg, ahead, err, found, moved, prof;
    /* Pace of this car (buggy-6, D-BUG-6). */
    const vrx_car_params *cp = vrx_car_params_get(v->car);
    fx32 accel = cp->opp_accel, brake = VRX_OPP_BRAKE, brake_built;

    if (o->held || seg_len <= 0) {
        return;
    }
    moved = recover(o, cars, count, self);
    grip = VRX_LINE_A_LAT;
    lat = 0;
    if (moved) {
        found = vrx_track_detect(v->position, o->track_hint, &hit);
    } else {
        /* Nothing has moved this car since the search for `cars`, which
         * started from the same hint: the same answer. */
        found = cars[self].found;
        hit = cars[self].hit;
    }
    if (found) {
        o->track_hint = (int16_t)hit.segment;
        o->surface = hit.surface_type;
        grip = fx32_mul(grip, hit.friction);
        brake = road_braking(hit.friction);
        lat = absf(hit.lateral_offset);
    }
    brake_built = brake;
    seg = o->track_hint;
    s = fx_sin(v->rotation[0]);
    co = fx_cos(v->rotation[0]);
    u = fx32_add(fx32_mul(v->velocity[0], s), fx32_mul(v->velocity[2], co));
    w = fx32_sub(fx32_mul(v->velocity[0], co), fx32_mul(v->velocity[2], s));

    /* Line choice and the speed of the car ahead (D-S5-16). */
    if (o->line_ticks < 0xFFFF) {
        o->line_ticks++;
    }
    want = line_speed(o, seg + 2);
    if (o->tuned) {
        want = tuned_speed(o, seg + 2, want);
    }
    want = fx32_mul(o->skill, want);
    if (cp->opp_speed != VRX_ONE) {
        want = fx32_mul(want, cp->opp_speed);
    }
    {
        /* Off the road: slower. The line already allows for the road's
         * own grip (S5-8). */
        fx32 road = fx32_mul(VRX_LINE_A_LAT, vrx_track_segments()[seg].friction);

        if (grip < road) {
            want = fx32_mul(want, fx32_div(grip, road));
        }
    }
    if (o->tuned) {
        /* From here on the car's own grip (D-CRR-2). */
        accel = fx32_mul(accel, o->k_accel);
        /* The top speed's lower drag also helps on the way up, as for the
         * player's car: more the faster it goes. */
        accel = fx32_add(accel, fx32_mul(accel,
                    fx32_mul(fx32_sub(o->k_top, VRX_ONE),
                             fx32_mul(clampf(u, 0, VRX_LINE_V_TOP),
                                      1725 /* 1 / V_TOP */))));
        brake = fx32_mul(fx32_mul(brake, o->k_grip), o->k_brake);
        grip = fx32_mul(grip, o->k_grip);
    }
    prof = vrx_prof_enter(VRX_PROF_TRAFFIC);
    traffic(o, cars, count, self, u, want, brake_built);
    vrx_prof_leave(prof);
    if (o->speed_cap != 0 && want > o->speed_cap) {
        want = o->speed_cap;
    }
    o->blend = o->line == VRX_LINE_OVERTAKE
                   ? clampf(fx32_add(o->blend, VRX_SIM_DT), 0, VRX_ONE)
                   : clampf(fx32_sub(o->blend, VRX_SIM_DT), 0, VRX_ONE);

    /* Steering: pure pursuit of a point on the line ahead. */
    look = fx32_add(VRX_OPP_LOOK_BASE,
                    fx32_mul(u > 0 ? u : 0, VRX_OPP_LOOK_TIME));
    ahead = (int)(fx32_div(look, seg_len) >> 16);
    ahead = seg + (ahead > 2 ? ahead : 2);
    vrx_line_point(ahead, o->blend, target);
    if (o->avoid != 0) {
        fx32 r[2];

        vrx_line_right(ahead, r);
        target[0] = fx32_add(target[0], fx32_mul(r[0], o->avoid));
        target[1] = fx32_add(target[1], fx32_mul(r[1], o->avoid));
    }
    err = (int16_t)(fx_atan2(fx32_sub(target[0], v->position[0]),
                             fx32_sub(target[1], v->position[2])) -
                    v->rotation[0]);
    err_sin = fx_sin((fx_turn)err);
    if (u < VRX_OPP_PIVOT_SPEED) {
        /* At walking pace: turn on the spot toward the line (no reverse
         * gear, D-S2d-6), as the barrier's drive-away assist does. */
        wd = clampf(fx32_mul(turn_rad(err), 2 * VRX_ONE),
                    -VRX_OPP_PIVOT_YAW, VRX_OPP_PIVOT_YAW);
    } else {
        /* The line plans corners at a_lat; steering may use 30 % more,
         * which the player's tyres also have (D-S5-15 probe). */
        fx32 lim = fx32_div(fx32_mul(grip, cp->opp_grip_margin), u);

        fx_vec3 d = { fx32_sub(target[0], v->position[0]), VRX_ZERO,
                      fx32_sub(target[1], v->position[2]) };
        fx32 dist = fx_vec3_len(d);

        wd = fx32_div(fx32_mul(2 * u, err_sin),
                      dist > VRX_ONE ? dist : VRX_ONE);
        wd = clampf(wd, -lim, lim);
    }
    dw = fx32_mul(VRX_OPP_YAW_ACCEL, VRX_SIM_DT);
    if (o->air) {
        /* In the air (buggy-9, D-BUG-8): no steering, the turn dies out,
         * no drive or brake; speed kept. */
        v->angular_velocity[1] =
            fx32_sub(v->angular_velocity[1], v->angular_velocity[1] / 8);
    } else {
        v->angular_velocity[1] =
            clampf(wd, fx32_sub(v->angular_velocity[1], dw),
                   fx32_add(v->angular_velocity[1], dw));
    }

    /* Speed along the heading; sideways speed (from hits) gripped away. */
    u0 = u;
    if (o->air) {
        v->throttle = VRX_ZERO;
        v->brake = VRX_ZERO;
    } else if (want > u) {
        u = fx32_add(u, clampf(fx32_sub(want, u), 0,
                               fx32_mul(fx32_mul(accel, o->skill),
                                        VRX_SIM_DT)));
        v->throttle = VRX_ONE;
        v->brake = VRX_ZERO;
    } else {
        u = fx32_sub(u, clampf(fx32_sub(u, want), 0,
                               fx32_mul(brake, VRX_SIM_DT)));
        v->throttle = VRX_ZERO;
        v->brake = u > want ? VRX_ONE : VRX_ZERO;
    }
    if (u < 0) {
        u = 0; /* no reverse */
    }
    brake_light(o, u0, u);
    if (!o->air) {
        w = fx32_sub(w, clampf(w, -fx32_mul(grip, VRX_SIM_DT),
                               fx32_mul(grip, VRX_SIM_DT)));
    }
    v->velocity[0] = fx32_add(fx32_mul(u, s), fx32_mul(w, co));
    v->velocity[1] = o->vy; /* 0 unless the car can fly (buggy-9) */
    v->velocity[2] = fx32_sub(fx32_mul(u, co), fx32_mul(w, s));

    /* Front wheel angle that matches the yaw rate (for drawing):
     * delta = omega * wheelbase / u, in turn units. */
    v->steering_angle = 0;
    if (u > VRX_ONE) {
        fx32 d = fx32_div(fx32_mul(v->angular_velocity[1],
                                   vrx_car_params_get(v->car)->wb_front +
                                       vrx_car_params_get(v->car)->wb_rear),
                          u);
        v->steering_angle = clampf(fx32_div(d, VRX_2PI), -4096, 4096);
    }
    {
        int i;

        for (i = 0; i < 4; i++) {
            v->wheel_speed[i] = u;
        }
    }

    vrx_phys_integrate_positions(v, VRX_SIM_DT);

    /* The barrier, only when the car can reach it. */
    o->barrier_contact = 0;
    if (found && lat + VRX_BARRIER_REACH + VRX_ONE >
                     fx32_add(vrx_track_segments()[seg].width / 2,
                              vrx_track_segments()[seg].barrier)) {
        o->barrier_contact = (uint16_t)vrx_barrier_solve(v, o->track_hint);
    }
    if (cp->opp_air != 0 && vrx_track_has_relief()) {
        opponent_flight(o); /* buggy-9, D-BUG-8 */
    } else {
        opponent_on_ground(o);
    }
}
