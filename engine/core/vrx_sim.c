#include "core/vrx_sim.h"

#include <stdio.h>
#include <string.h>

#include "math/fx_mat3.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "physics/vrx_barrier.h"
#include "physics/vrx_car_params.h"
#include "physics/vrx_drivetrain.h"
#include "physics/vrx_physics.h"
#include "world/vrx_track.h"

static fx32 clamp01(fx32 x)
{
    if (x < VRX_ZERO) return VRX_ZERO;
    if (x > VRX_ONE)  return VRX_ONE;
    return x;
}

void vrx_sim_reset(vrx_sim_state *s)
{
    vrx_sim_reset_car(s, 0);
}

int vrx_sim_airborne(const vrx_vehicle_state *v)
{
    fx32 droop = vrx_car_params_get(v->car)->sus_max;

    return v->suspension_length[0] == droop &&
           v->suspension_length[1] == droop &&
           v->suspension_length[2] == droop &&
           v->suspension_length[3] == droop;
}

void vrx_sim_reset_car(vrx_sim_state *s, int car)
{
    const vrx_car_params *p = vrx_car_params_get(car);
    fx32 lengths[VRX_PHYS_WHEEL_COUNT];
    fx32 loads[VRX_PHYS_WHEEL_COUNT];
    fx32 dlen, tan_p, pitch_f, c, sn, h;
    int i;

    memset(s, 0, sizeof *s);
    if (car < 0 || car >= VRX_CAR_PARAMS_COUNT) {
        car = 0;
    }
    s->vehicle.car = car;
    s->vehicle.mass = p->mass;
    /* S2d (D-S2d-4): the gearbox starts in 1st; engine rpm and the
     * wheel speeds come up from zero on the first step (kinematic
     * rpm, idle floor). */
    s->vehicle.gear = fx32_from_int(1);
    /* Diagonal placeholder inertias, guaranteed non-zero (docs/physics.md);
     * also clears any external test force stored in the state. */
    s->vehicle.yaw_inertia = p->yaw_inertia;
    s->vehicle.pitch_inertia = p->pitch_inertia;
    s->vehicle.roll_inertia = p->roll_inertia;

    /* Static lever-rule equilibrium (D-S2b-4/D-S2b-6): place the car at the
     * attitude where the suspension loads balance gravity and the pitch
     * moment, so a fresh run starts with (near-)zero transient. The front
     * and rear static lengths differ because the front axle carries more
     * load; with the mount at -MOUNT_DROP on both axles the length
     * difference fixes the equilibrium pitch (wheel length = mount world y
     * / cos(pitch)):
     *     L_f - L_r = (WB_FRONT + WB_REAR) * tan(pitch)
     * and the CoM height follows from the front relation
     *     h = cos(pitch) * (L_f + MOUNT_DROP) - WB_FRONT * sin(pitch).
     * The angle uses tan(p) in place of p (|p| ~ 0.005 rad for this car,
     * cubic error ~3e-8 rad - far below turn quantisation). The static
     * lengths go into the spec 8.1 wheel state; the first step's solve
     * reproduce them to within rounding. With the world-vertical suspension
     * loads (D-S2c-1) the equilibrium is exact to within rounding: gravity
     * and the contact loads cancel with (near-)zero residual force and
     * moment, so a fresh run no longer creeps (the old body-up-axis loads
     * left a ~53 N rearward residual the clamp had to absorb). */
    vrx_phys_suspension_static(&s->vehicle, lengths, loads);
    dlen = fx32_sub(lengths[0], lengths[2]);          /* L_f - L_r */
    tan_p = fx32_div(dlen, fx32_add(p->wb_front, p->wb_rear));
    pitch_f = fx32_div(tan_p, VRX_2PI);               /* rad -> turn units */
    c = fx_cos((fx_turn)pitch_f);
    sn = fx_sin((fx_turn)pitch_f);
    h = fx32_sub(fx32_mul(c, fx32_add(lengths[0], p->mount_drop)),
                 fx32_mul(p->wb_front, sn));
    s->vehicle.position[1] = h;
    s->vehicle.rotation[1] = (fx_turn)(int)pitch_f;
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        s->vehicle.suspension_length[i] = lengths[i];
    }
    (void)loads; /* equilibrium loads are recomputed by the step solve */
}

void vrx_sim_set_external_force(vrx_sim_state *s, fx_vec3 force_world,
                                fx_vec3 offset_body)
{
    s->ext_force_world = force_world;
    s->ext_offset_body = offset_body;
}

/* The factors of the step (D-CRR-2, D-CRR-3). Top speed is where drive
 * equals drag * v^2, so drag is scaled by accel / speed^2: `accel` leaves
 * the top speed alone and `speed` moves it by exactly its factor. */
static void tune_update(vrx_sim_state *s)
{
    fx32 accel = fx32_add(VRX_ONE, s->tune.accel);
    fx32 speed = fx32_add(VRX_ONE, s->tune.speed);

    s->tuned = s->tune.speed != 0 || s->tune.accel != 0 ||
               s->tune.grip != 0 || s->tune.brake != 0 || s->damage != 0;
    accel = fx32_mul(accel, fx32_sub(VRX_ONE, fx32_mul(s->damage,
                                               VRX_SIM_DAMAGE_ACCEL)));
    speed = fx32_mul(speed, fx32_sub(VRX_ONE, fx32_mul(s->damage,
                                               VRX_SIM_DAMAGE_SPEED)));
    s->k_drive = accel;
    s->k_drag = fx32_div(accel, fx32_mul(speed, speed));
    s->k_grip = fx32_add(VRX_ONE, s->tune.grip);
    s->k_brake = fx32_add(VRX_ONE, s->tune.brake);
}

void vrx_sim_set_tune(vrx_sim_state *s, const vrx_car_tune *tune)
{
    static const vrx_car_tune as_built = { 0, 0, 0, 0 };

    s->tune = tune != NULL ? *tune : as_built;
    tune_update(s);
}

void vrx_sim_set_damage(vrx_sim_state *s, int on, fx32 damage)
{
    s->damage_on = on != 0;
    s->damage = on != 0 ? clamp01(damage) : VRX_ZERO;
    tune_update(s);
}

void vrx_sim_set_reverse(vrx_sim_state *s, int on)
{
    s->reverse_on = on != 0;
    s->reversing = s->reverse_wait = 0;
}

void vrx_sim_set_manual(vrx_sim_state *s, int on)
{
    s->manual = on != 0;
    s->shift = 0;
}

void vrx_sim_shift(vrx_sim_state *s, int step)
{
    if (s->manual && !s->reversing) {
        s->shift = (int16_t)(step > 0 ? 1 : step < 0 ? -1 : 0);
    }
}

/* Into or out of reverse, from the pedals as pressed (D-CRR-8). */
static void reverse_update(vrx_sim_state *s, fx32 throttle, fx32 brake,
                           fx32 v_fwd, fx32 ground_speed)
{
    if (s->reversing) {
        if (v_fwd > VRX_ONE ||
            (throttle > VRX_ZERO && v_fwd > -VRX_DRIVETRAIN_V_EPS_BRAKE)) {
            s->reversing = 0;
        }
    } else if (brake > VRX_ZERO && throttle == VRX_ZERO &&
               ground_speed <= VRX_DRIVETRAIN_V_EPS_BRAKE) {
        s->reversing = ++s->reverse_wait >= VRX_SIM_REVERSE_TICKS;
    }
    if (s->reversing || brake == VRX_ZERO || throttle != VRX_ZERO ||
        ground_speed > VRX_DRIVETRAIN_V_EPS_BRAKE) {
        s->reverse_wait = 0;
    }
}

void vrx_sim_hit(vrx_sim_state *s, fx32 dvx, fx32 dvz, fx32 rate)
{
    fx_vec3 dv = { dvx, VRX_ZERO, dvz };
    fx32 over;

    if (!s->damage_on || (dvx == 0 && dvz == 0)) {
        return;
    }
    over = fx32_sub(fx_vec3_len(dv), VRX_SIM_HIT_FREE);
    if (over > 0 && s->damage < VRX_ONE) {
        s->damage = clamp01(fx32_add(s->damage,
                                     fx32_mul(over, rate)));
        tune_update(s);
    }
}

/* Bump stop (D-SW-5): after the positions are integrated, lift the car
 * so that no wheel mount is closer to the ground than SUS_MIN along the
 * strut, and take out the speed into the ground at that wheel. The ground
 * is the one the suspension solved against, moved by the slope for the
 * car's travel (dx, dz) this tick: no second search. */
static void bump_stop(vrx_vehicle_state *v,
                      const vrx_phys_ground g[VRX_PHYS_WHEEL_COUNT],
                      fx32 dx, fx32 dz)
{
    static const fx_vec3 body_down = { VRX_ZERO, -VRX_ONE, VRX_ZERO };
    const vrx_car_params *p = vrx_car_params_get(v->car);
    fx_mat3 R = fx_mat3_from_euler(v->rotation[0], v->rotation[1],
                                   v->rotation[2]);
    fx_vec3 down = fx_mat3_xform(R, body_down);
    fx32 lift = VRX_ZERO, rate = VRX_ZERO;
    int i, deepest = -1;

    if (down.y > -6554) { /* strut not pointing down: no stop */
        return;
    }
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        fx_vec3 mb, mw;
        fx32 gy, need;

        vrx_phys_wheel_mount_car(p, i, &mb);
        mw = fx_mat3_xform(R, mb);
        gy = fx32_add(g[i].height,
                      fx32_add(fx32_mul(g[i].slope[0], dx),
                               fx32_mul(g[i].slope[1], dz)));
        /* mount.y must be at least gy - SUS_MIN * down.y */
        need = fx32_sub(fx32_sub(gy, fx32_mul(p->sus_min, down.y)),
                        fx32_add(v->position[1], mw.y));
        if (need > lift) {
            lift = need;
            deepest = i;
        }
    }
    if (deepest < 0) {
        return;
    }
    v->position[1] = fx32_add(v->position[1], lift);
    rate = fx32_add(fx32_mul(g[deepest].slope[0], v->velocity[0]),
                    fx32_mul(g[deepest].slope[1], v->velocity[2]));
    if (v->velocity[1] < rate) {
        v->velocity[1] = rate;
    }
}

/* Landing assist (buggy-3, D-BUG-4): only while all four wheels are off
 * the ground, damp the yaw rate and ease pitch and roll toward the ground
 * under the car, so it lands on four wheels. strength 0..1 (0 = off): per
 * tick the yaw rate loses strength * 10 %, and the pitch and roll rates
 * move strength * 10 % of the way to the rate that closes the attitude
 * error in 1/6 s. Only angular velocity changes: never speed or steering.
 * g: the ground under the four mounts on a circuit with relief (NULL =
 * level ground). fx32, deterministic. */
#define VRX_ASSIST_BLEND ((fx32)6554)        /* 0.1 per tick at strength 1 */
#define VRX_ASSIST_GAIN  ((fx32)(6 * 65536)) /* 1/s */

static fx32 turn_err_rad(fx_turn want, fx_turn have)
{
    int32_t e = (int16_t)(uint16_t)(want - have); /* turn units, wrapped */

    return (fx32)(((int64_t)e * VRX_2PI) >> 16);
}

static void landing_assist(vrx_vehicle_state *v, const vrx_car_params *cp,
                           const vrx_phys_ground *g)
{
    fx32 b = fx32_mul(cp->landing_assist, VRX_ASSIST_BLEND);
    fx32 c = fx_cos(v->rotation[0]), sn = fx_sin(v->rotation[0]);
    fx32 wx = v->angular_velocity[0], wz = v->angular_velocity[2];
    fx32 w_pitch = fx32_sub(fx32_mul(c, wx), fx32_mul(sn, wz));
    fx32 w_roll = fx32_add(fx32_mul(sn, wx), fx32_mul(c, wz));
    fx_turn pitch_t = 0, roll_t = 0;
    fx32 want_p, want_r;

    if (g != NULL) {
        /* ground slope under the car: front minus rear over the
         * wheelbase (nose up is + pitch), left minus right over the
         * track (left up is + roll); small angles, tan ~ angle */
        fx32 hf = fx32_add(g[0].height, g[1].height) >> 1;
        fx32 hr = fx32_add(g[2].height, g[3].height) >> 1;
        fx32 hl = fx32_add(g[0].height, g[2].height) >> 1;
        fx32 hrt = fx32_add(g[1].height, g[3].height) >> 1;
        fx32 tp = fx32_div(fx32_sub(hf, hr),
                           fx32_add(cp->wb_front, cp->wb_rear));
        fx32 tr = fx32_div(fx32_sub(hl, hrt),
                           fx32_add(cp->track_half, cp->track_half));

        pitch_t = (fx_turn)(int)fx32_div(tp, VRX_2PI);
        roll_t = (fx_turn)(int)fx32_div(tr, VRX_2PI);
    }
    want_p = fx32_mul(turn_err_rad(pitch_t, v->rotation[1]), VRX_ASSIST_GAIN);
    want_r = fx32_mul(turn_err_rad(roll_t, v->rotation[2]), VRX_ASSIST_GAIN);
    w_pitch = fx32_add(w_pitch, fx32_mul(fx32_sub(want_p, w_pitch), b));
    w_roll = fx32_add(w_roll, fx32_mul(fx32_sub(want_r, w_roll), b));
    v->angular_velocity[0] = fx32_add(fx32_mul(c, w_pitch),
                                      fx32_mul(sn, w_roll));
    v->angular_velocity[2] = fx32_sub(fx32_mul(c, w_roll),
                                      fx32_mul(sn, w_pitch));
    v->angular_velocity[1] = fx32_sub(v->angular_velocity[1],
                                      fx32_mul(v->angular_velocity[1], b));
}

/* Angle of the front wheels for the driver's steering (D-CST-1, vrx_sim.h).
 * v_fwd is the speed along the heading. */
static fx32 front_steer(const vrx_vehicle_state *v, fx32 steering, fx32 v_fwd)
{
    fx32 v_right, slide, lock, angle;

    if (steering == VRX_ZERO || v_fwd <= VRX_SIM_COUNTER_SPEED) {
        return steering;
    }
    v_right = fx32_sub(fx32_mul(fx_cos(v->rotation[0]), v->velocity[0]),
                       fx32_mul(fx_sin(v->rotation[0]), v->velocity[2]));
    if ((v_right > VRX_ZERO) != (steering > VRX_ZERO)) {
        return steering; /* not into the slide */
    }
    /* Direction of travel off the heading; v_fwd > 0, so within a quarter
     * turn. */
    slide = (fx32)fx_atan2(v_right < VRX_ZERO ? -v_right : v_right, v_fwd);
    if (slide <= VRX_SIM_STEER_LOCK) {
        return steering;
    }
    if (slide > VRX_SIM_COUNTER_LOCK) {
        slide = VRX_SIM_COUNTER_LOCK;
    }
    lock = steering < VRX_ZERO ? -steering : steering;
    if (lock >= slide) {
        return steering;
    }
    angle = lock >= VRX_SIM_STEER_LOCK ? slide
                                       : lock * slide / VRX_SIM_STEER_LOCK;
    return steering < VRX_ZERO ? -angle : angle;
}

void vrx_sim_step(vrx_sim_state *s, const vrx_sim_input *input)
{
    vrx_sim_step_telemetry(s, input, NULL);
}

void vrx_sim_step_telemetry(vrx_sim_state *s, const vrx_sim_input *input,
                            vrx_sim_telemetry *out)
{
    vrx_vehicle_state *v = &s->vehicle;
    const vrx_car_params *cp = vrx_car_params_get(v->car);
    vrx_wheel_contact contacts[VRX_PHYS_WHEEL_COUNT];
    vrx_wheel_tire tyres[VRX_PHYS_WHEEL_COUNT];
    fx32 steer[VRX_PHYS_WHEEL_COUNT];
    fx32 fx_req[VRX_PHYS_WHEEL_COUNT];
    fx32 throttle = clamp01(input->throttle);
    fx32 brake = clamp01(input->brake);
    fx32 brake_force; /* brake with the upgrades */
    /* Ground-plane motion (D-S3-32): speed along the car's heading for the
     * brake, total speed for drag and the brake hold. velocity[] is world
     * frame, so velocity[2] alone is the car's speed only at yaw 0. */
    fx_vec3 v_ground = { v->velocity[0], VRX_ZERO, v->velocity[2] };
    fx32 ground_speed = fx_vec3_len(v_ground);
    fx32 v_fwd = fx32_add(
        fx32_mul(fx_sin(v->rotation[0]), v->velocity[0]),
        fx32_mul(fx_cos(v->rotation[0]), v->velocity[2]));
    fx32 mu = VRX_PHYS_MU_DEFAULT;
    fx32 drag_c = cp->drag_c;
    fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    vrx_track_hit track_hit;
    vrx_phys_ground ground[VRX_PHYS_WHEEL_COUNT];
    fx32 old_x = v->position[0], old_z = v->position[2];
    int on_stop = 0;
    int i;

    /* S3b-4 (D-S3-19/20, D-S3-14 wiring point): per-surface mu. Detect
     * the surface under the car on the immutable-after-init track
     * singleton (windowed nearest-segment query; the PRE-integration
     * position - the car moves <= ~0.7 m/tick) and pass its grip
     * multiplier as the tyre model's mu argument. No track initialised
     * -> VRX_PHYS_MU_DEFAULT, bit-identical to the pre-S3b-4 path.
     * mu stays a tyre-model parameter (D-S2c-3): NO physics retune.
     * Determinism: the singleton is written once at startup before any
     * step, so (state, input, singleton) still maps to one output -
     * the same engine-internal read-only coupling D-S3-18 recorded for
     * the render core. */
    if (vrx_track_detect(v->position, s->track_hint, &track_hit)) {
        s->track_hint = (int16_t)track_hit.segment;
        s->surface = track_hit.surface_type;
        mu = track_hit.friction;
    }
    if (s->tuned) { /* upgrades and damage (D-CRR-2) */
        mu = fx32_mul(mu, s->k_grip);
        drag_c = fx32_mul(drag_c, s->k_drag);
    }
    if (s->reverse_on) {
        reverse_update(s, throttle, brake, v_fwd, ground_speed);
        if (s->reversing) {
            /* The pedals change places; the drive fades out over the last
             * 1 m/s before the reverse speed limit. */
            fx32 pressed = throttle;

            throttle = pressed > VRX_ZERO
                           ? VRX_ZERO
                           : fx32_mul(brake,
                                      clamp01(fx32_add(VRX_SIM_REVERSE_SPEED,
                                                       v_fwd)));
            brake = pressed;
        }
    }
    if (s->tuned && brake > VRX_ZERO) {
        /* Better brakes (D-CRR-9): more force, and more of it reaches the
         * road. The force alone would only lock the tyres. */
        mu = fx32_mul(mu, s->k_brake);
        brake_force = fx32_mul(brake, s->k_brake);
    } else {
        brake_force = brake;
    }

    /* Record the applied inputs. Steering turns the front wheels about the
     * body up axis (S2c, D-S2c-2); the full rack/column dynamics stay S2d. */
    v->throttle = throttle;
    v->brake = brake;
    v->steering_angle = front_steer(v, input->steering, v_fwd);

    /* Gravity (S2b): pure world -Y force at the CoM, the reaction against
     * which the suspension loads push the chassis. */
    force.y = fx32_sub(VRX_ZERO, fx32_mul(v->mass, VRX_PHYS_GRAVITY));

    /* Suspension (S2b/S2c, spec 8.3): solve all four wheels against the
     * ground plane on the PRE-UPDATE state and sum the contact loads - each
     * along WORLD +Y at its contact offset (D-S2c-1; S2a generator moment
     * form) - into force + moment. The solved lengths land in the spec 8.1
     * wheel state (D-S2b-7a); the per-wheel loads feed the tyre friction
     * circles below. */
    if (vrx_track_has_relief()) {
        /* S5-7 (D-S5-20): each wheel on the ground under its mount -
         * height and slope from the track, searched from the car's own
         * segment so a road above or below is never picked. A flat
         * circuit skips this: its ground is the plane y = 0, and the
         * general path would give the same numbers at more cost. */
        fx_mat3 R = fx_mat3_from_euler(v->rotation[0], v->rotation[1],
                                       v->rotation[2]);
        for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
            fx_vec3 mb, mw;
            fx32 p[3];
            vrx_track_ground tg;

            vrx_phys_wheel_mount_car(cp, i, &mb);
            mw = fx_mat3_xform(R, mb);
            p[0] = fx32_add(v->position[0], mw.x);
            p[1] = fx32_add(v->position[1], mw.y);
            p[2] = fx32_add(v->position[2], mw.z);
            vrx_track_ground_at(p, s->track_hint, &tg);
            ground[i].height = tg.height;
            ground[i].slope[0] = tg.slope[0];
            ground[i].slope[1] = tg.slope[1];
        }
        vrx_phys_suspension_solve_ground(v, R, ground, contacts);
        for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
            if (contacts[i].in_contact &&
                contacts[i].length == cp->sus_min) {
                on_stop = 1;
            }
        }
    } else {
        vrx_phys_suspension_solve(v, VRX_PHYS_GROUND_Y, contacts);
    }
    vrx_phys_suspension_forces(contacts, &force, &moment);
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        v->suspension_length[i] = contacts[i].length;
    }

    /* Drivetrain (S2d, D-S2d-1..5): gear state advanced from the
     * kinematic engine rpm (mean wheel speed, idle floor; at most one
     * shift per tick), then the per-wheel drive/brake force requests
     * fx_req = T_wheel / r_w (D-S2d-1: the fx_req interface and the
     * tyre solve are UNCHANGED - the drivetrain plugs into the frozen
     * force interface). The 52.9/47.1 axle split keeps straight-line
     * acceleration straight (D-S2d-3 lever rule); the brake opposes
     * v_fwd and is zero inside the standstill epsilon (D-S2d-5). Steering
     * still passes through untouched - the rate-limited rack lands in
     * S2d-2 (D-S2d-7). */
    {
        fx32 v_mean = fx32_div(
            fx32_add(fx32_add(v->wheel_speed[0], v->wheel_speed[1]),
                     fx32_add(v->wheel_speed[2], v->wheel_speed[3])),
            fx32_from_int(VRX_PHYS_WHEEL_COUNT));
        int gear = (int)(v->gear >> 16); /* whole number, no float */
        fx32 ratio = vrx_drivetrain_ratio_car(cp, gear);
        fx32 rpm = vrx_drivetrain_kinematic_rpm_car(cp, v_mean, ratio);
        if (s->reversing) { /* the first gear's ratio, backwards */
            gear = -1;
            v_mean = fx32_sub(VRX_ZERO, v_mean);
        } else if (s->manual) {
            gear = vrx_drivetrain_shift_manual(cp, gear, s->shift, v_mean);
        } else {
            gear = vrx_drivetrain_shift(gear, rpm);
        }
        s->shift = 0;
        v->gear = fx32_from_int(gear);
        ratio = vrx_drivetrain_ratio_car(cp, gear);
        rpm = vrx_drivetrain_kinematic_rpm_car(cp, v_mean, ratio);
        v->engine_rpm = rpm;
        if (s->manual && gear < VRX_DRIVETRAIN_GEARS && !s->reversing &&
            rpm >= VRX_DRIVETRAIN_REDLINE_RPM) {
            throttle = VRX_ZERO; /* rev limiter; v->throttle stays */
        }
        vrx_drivetrain_wheel_requests_car(cp, rpm, throttle, brake_force,
                                          v_fwd,
                                          gear,
                                          s->tuned ? s->k_drive : VRX_ONE,
                                          fx_req);
        if (s->reversing && brake == VRX_ZERO) {
            for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
                fx_req[i] = fx32_sub(VRX_ZERO, fx_req[i]); /* drive only */
            }
        }
        steer[0] = steer[1] = v->steering_angle;
        steer[2] = steer[3] = VRX_ZERO;
    }

    /* Quadratic drag (S1c; D-S2d-6: drag must oppose motion): the vector
     * force -= c*|v|*v over the ground plane, so it is the same at every
     * heading (D-S3-32). Identical to the old vz*|vz| form when vx = 0. */
    force.x = fx32_sub(force.x, fx32_mul(drag_c,
                       fx32_mul(v->velocity[0], ground_speed)));
    force.z = fx32_sub(force.z, fx32_mul(drag_c,
                       fx32_mul(v->velocity[2], ground_speed)));

    /* Tyres (S2c, spec 8.2): per-wheel slip-angle / slip-velocity forces at
     * the contact patches, friction-circle limited; the updated wheel speeds
     * land in the spec 8.1 wheel state. */
    vrx_phys_tyre_solve(v, VRX_SIM_DT, mu, steer, fx_req,
                        contacts, tyres, &force, &moment);
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        v->wheel_speed[i] = tyres[i].wheel_speed;
    }
    /* Telemetry copy (D-S3-43): never read back by the step. */
    if (out != NULL) {
        out->mu = mu;
        for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
            vrx_wheel_telemetry *w = &out->wheel[i];
            w->slip_angle = tyres[i].alpha;
            w->slip_velocity = tyres[i].slip_vel;
            w->load = contacts[i].load;
            w->fx = tyres[i].fx;
            w->fy = tyres[i].fy;
            w->suspension_length = contacts[i].length;
            w->suspension_travel =
                fx32_sub(cp->sus_free, contacts[i].length);
            w->in_contact = contacts[i].in_contact;
        }
    }

    /* S2a external test force: a world-space force applied at a body-space
     * offset. The offset is transformed to world on demand (fx_mat3/fx_trig)
     * and the offset moment is folded in via the power-consistent generators
     * (docs/physics.md). Zero unless a test set it, so the straight-line
     * placeholder path is untouched when no external force is applied. */
    if (s->ext_force_world.x != VRX_ZERO ||
        s->ext_force_world.y != VRX_ZERO ||
        s->ext_force_world.z != VRX_ZERO) {
        fx_vec3 r_world = vrx_phys_body_to_world(v->rotation[0],
                        v->rotation[1], v->rotation[2], s->ext_offset_body);
        force = fx_vec3_add(force, s->ext_force_world);
        moment = fx_vec3_add(moment,
                   vrx_phys_moment(s->ext_force_world, r_world));
    }

    /* Rigid-body integration (S2a): velocities first, then positions and
     * rotations. Semi-implicit Euler; see docs/physics.md for the order. */
    vrx_phys_integrate_velocities(v, force, moment, VRX_SIM_DT);

    /* Landing assist (buggy-3, D-BUG-4): off (0) for the saloons. */
    if (cp->landing_assist > 0 && !contacts[0].in_contact &&
        !contacts[1].in_contact && !contacts[2].in_contact &&
        !contacts[3].in_contact) {
        landing_assist(v, cp, vrx_track_has_relief() ? ground : NULL);
    }

    /* Static brake hold (D-S2d-5/D-S2d-6; replaces the S1c no-reverse
     * clamp): with the brake applied and the car at (near-)standstill
     * the brake request is zero below V_EPS_BRAKE, so zero the ground-
     * plane velocity and the wheel speeds here - between the two integration
     * phases, exactly where the clamp sat, so position uses the held
     * velocity. The hold applies regardless of throttle (brake wins at
     * rest) and is what makes reverse impossible without an external
     * force (D-S2d-6). Standstill is judged on total ground speed, so a car
     * still sliding sideways is not frozen (D-S3-32). The speed can never
     * jump across the epsilon: the max brake deceleration (12000/1200 = 10 m/s^2, plus drag) moves
     * it by less than 0.25 m/s per tick. */
    v_ground.x = v->velocity[0];
    v_ground.z = v->velocity[2];
    if (brake > VRX_ZERO &&
        fx_vec3_len(v_ground) <= VRX_DRIVETRAIN_V_EPS_BRAKE) {
        v->velocity[0] = VRX_ZERO;
        v->velocity[2] = VRX_ZERO;
        for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
            v->wheel_speed[i] = VRX_ZERO;
        }
    }

    vrx_phys_integrate_positions(v, VRX_SIM_DT);

    /* Bump stop (D-SW-5): a wheel that reached it this tick holds the car
     * up - no mount ends closer to the ground than SUS_MIN, and the car
     * stops sinking into it. Ground with relief only. */
    if (on_stop) {
        bump_stop(v, ground, fx32_sub(v->position[0], old_x),
                  fx32_sub(v->position[2], old_z));
    }

    /* Track boundary (S3b-5, D-S3-35): resolved last, on the new position,
     * so a step never ends with the car through the barrier. No track or
     * no contact leaves the state untouched. */
    {
        fx32 vx = v->velocity[0], vz = v->velocity[2];

        s->barrier_contact = (uint16_t)vrx_barrier_solve(v, s->track_hint);
        if (s->barrier_contact) {
            vrx_sim_hit(s, fx32_sub(v->velocity[0], vx),
                        fx32_sub(v->velocity[2], vz), VRX_SIM_HIT_WALL);
        }
    }

    s->tick++;
}

int vrx_sim_telemetry_format(const vrx_sim_state *s, char *buf, int cap)
{
    const vrx_vehicle_state *v = &s->vehicle;
    fx_vec3 vel = { v->velocity[0], v->velocity[1], v->velocity[2] };
    float speed = fx32_to_float(fx_vec3_len(vel));
    int64_t time_ms = (int64_t)s->tick * 1000 / VRX_SIM_HZ;

    return snprintf(buf, (size_t)cap,
                    "tick=%u time_ms=%lld "
                    "pos_x=%.3f pos_y=%.3f pos_z=%.3f "
                    "speed=%.3f",
                    s->tick, (long long)time_ms,
                    fx32_to_float(v->position[0]),
                    fx32_to_float(v->position[1]),
                    fx32_to_float(v->position[2]),
                    speed);
}
