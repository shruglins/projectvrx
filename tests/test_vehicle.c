#include "test_harness.h"
#include "core/vrx_sim.h"
#include "core/vrx_determinism.h"
#include "math/fx_trig.h"
#include "physics/vrx_car_params.h"
#include "physics/vrx_drivetrain.h"
#include "physics/vrx_physics.h"

#include <stdio.h>
#include <string.h>

/* S1c harness tests: straight-line accel/brake placeholder physics,
 * telemetry and bit-identical determinism (spec 18 items 5-7).
 * Everything here runs on the pure engine API - no wall-clock input, so
 * the results cannot depend on timing. */

/* Signed turn-unit difference (wraps), local to this file. */
static int turn_diff(fx_turn a, fx_turn b)
{
    int d = (int)a - (int)b;
    if (d > 32767)  d -= 65536;
    if (d < -32768) d += 65536;
    return d;
}

/* Scenario: n_throttle ticks at full throttle, then n_brake ticks at full
 * brake. Returns the state; inputs are deterministic by construction. */
static void run_scenario(vrx_sim_state *s, uint32_t n_throttle,
                          uint32_t n_brake)
{
    vrx_sim_input in;
    uint32_t i;

    vrx_sim_reset(s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < n_throttle; i++) {
        vrx_sim_step(s, &in);
    }
    in.throttle = VRX_ZERO;
    in.brake = VRX_ONE;
    for (i = 0; i < n_brake; i++) {
        vrx_sim_step(s, &in);
    }
}

static float speed_mps(const vrx_sim_state *s)
{
    return fx32_to_float(s->vehicle.velocity[2]);
}

/* fx32 -> int for the gear field (integer part of the Q16.16 value). */
static int gear_of(const vrx_sim_state *s)
{
    return (int32_t)(s->vehicle.gear) >> 16;
}

VRX_TEST(accel_monotonic_under_throttle)
{
    vrx_sim_state s;
    vrx_sim_input in;
    float prev = 0.0f;
    float z_prev = 0.0f;
    uint32_t i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;

    for (i = 0; i < 360; i++) { /* 6 s at 60 Hz */
        float v, z;
        vrx_sim_step(&s, &in);
        v = speed_mps(&s);
        z = fx32_to_float(s.vehicle.position[2]);
        VRX_CHECK(v > prev, "speed strictly increases under throttle");
        VRX_CHECK(z > z_prev, "position advances along +Z");
        VRX_CHECK(s.vehicle.velocity[0] == VRX_ZERO, "no lateral velocity");
        /* S2b: vertical motion is no longer exactly zero - the suspension
         * settles the equilibrium attitude. It stays tiny (measured
         * < 0.01 m/s under full throttle). */
        {
            float vy = fx32_to_float(s.vehicle.velocity[1]);
            VRX_CHECK(vy > -0.05f && vy < 0.05f,
                      "vertical motion tiny (suspension settling)");
        }
        VRX_CHECK(v < 70.0f, "speed inside sane range (< 70 m/s)");
        prev = v;
        z_prev = z;
    }
    VRX_CHECK(s.tick == 360, "tick counter counts steps");
    /* S2d-1 re-pin (measured 2026-12-14, probe_s2d1): the drivetrain
     * (torque curve + 5sp AT, D-S2d-2/4) replaces the 8000 N S1c
     * placeholder - 6 s of full throttle reaches 27.03 m/s (3rd gear;
     * upshifts at ticks 179/303). */
    VRX_CHECK(prev > 25.0f && prev < 30.0f,
              "6 s accel reaches ~25..30 m/s (S2d measured 27.0)");
    VRX_CHECK(!vrx_fx32_saturated(), "no fx32 saturation in accel phase");
}

VRX_TEST(brake_monotonic_to_stop)
{
    vrx_sim_state s;
    vrx_sim_input in;
    float prev;
    float z_prev;
    uint32_t i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 360; i++) {
        vrx_sim_step(&s, &in);
    }
    prev = speed_mps(&s);
    z_prev = fx32_to_float(s.vehicle.position[2]);
    VRX_CHECK(prev > 0.0f, "still moving before brake phase");

    in.throttle = VRX_ZERO;
    in.brake = VRX_ONE;
    for (i = 0; i < 360; i++) { /* 10 m/s^2 for 6 s -> long stop */
        float v, z;
        vrx_sim_step(&s, &in);
        v = speed_mps(&s);
        z = fx32_to_float(s.vehicle.position[2]);
        /* S2b: after the car stops, the tilted-axis creep (D-S2b-7) can
         * restart it between brake ticks - the placeholder brake only acts
         * while v > 0. Creep stays far below 0.01 m/s (measured max
         * ~0.005 m/s); anything larger would be a real regression. */
        VRX_CHECK(v <= prev || v < 0.01f,
                  "speed never increases under brake (creep < 0.01 m/s)");
        if (prev > 0.0f) {
            VRX_CHECK(v < prev, "speed strictly decreases while moving");
        }
        VRX_CHECK(z >= z_prev, "never reverses under brake");
        VRX_CHECK(v >= 0.0f, "velocity clamped at zero (no reverse)");
        prev = v;
        z_prev = z;
    }
    /* S2b: "rest" is within the suspension-creep scale - the placeholder
     * brake only acts while v > 0, and the tilted suspension axis leaves a
     * small forward force (nothing balances it until S2c tyre shear). The
     * brake re-engages every tick the creep builds speed, so the car does
     * not accumulate motion (measured: v alternates 0 / ~0.004 m/s). */
    VRX_CHECK(prev < 0.01f, "braked to a full stop (within creep scale)");
    VRX_CHECK(!vrx_fx32_saturated(), "no fx32 saturation in brake phase");
}

VRX_TEST(sane_ranges_long_run)
{
    vrx_sim_state s;
    vrx_sim_input in;
    float z;
    uint32_t i;

    /* 60 s of full throttle: drag-limited, must stay sane and in range. */
    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 3600; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(s.tick == 3600, "tick counter matches steps");
    /* S2d-1 re-pin (measured 2026-12-14, probe_s2d1): force-limited
     * asymptote - the 4th-gear equilibrium sits at ~38.2 m/s with the
     * placeholder drag c=2.0 (D-S2d-4); 5th gear is unreachable there,
     * which is documented, not a defect. */
    VRX_CHECK(speed_mps(&s) > 37.0f && speed_mps(&s) < 40.0f,
              "force-limited top speed ~38 m/s in 4th (S2d)");
    z = fx32_to_float(s.vehicle.position[2]);
    VRX_CHECK(z > 1900.0f && z < 2300.0f,
              "60 s distance sane (~2.08 km measured)");
    VRX_CHECK(s.vehicle.mass == VRX_SIM_MASS, "mass preserved");
    VRX_CHECK(!vrx_fx32_saturated(), "no saturation over 60 s run");
}

VRX_TEST(input_clamping_and_passthrough)
{
    vrx_sim_state a;
    vrx_sim_state b;
    vrx_sim_input in_hi;
    vrx_sim_input in_lo;
    int i;

    /* Out-of-range throttle/brake clamp to 0..1; steering passes through. */
    vrx_sim_reset(&a);
    vrx_sim_reset(&b);
    in_hi.throttle = fx32_from_int(2);      /* > 1 */
    in_hi.brake = fx32_from_int(-1);        /* < 0 */
    in_hi.steering = (fx32)1024;            /* +quarter turn */
    in_lo.throttle = VRX_ONE;
    in_lo.brake = VRX_ZERO;
    in_lo.steering = (fx32)1024; /* same steering as in_hi */
    for (i = 0; i < 60; i++) {
        vrx_sim_step(&a, &in_hi);
        vrx_sim_step(&b, &in_lo);
    }
    VRX_CHECK(memcmp(&a, &b, sizeof a) == 0,
              "clamped inputs behave like (1, 0)");
    VRX_CHECK(a.vehicle.throttle == VRX_ONE, "throttle clamped to 1");
    VRX_CHECK(a.vehicle.brake == VRX_ZERO, "brake clamped to 0");
    VRX_CHECK(a.vehicle.steering_angle == (fx32)1024,
              "steering recorded");
    /* S2c (D-S2c-3, measured 2026-12-13): steering steers the front
     * wheels, so the slip-angle lateral force deflects the path: after 60
     * ticks of full throttle + quarter-turn right steer, position[0] =
     * +0.35 m (right) and yaw = +1288 turn units. Magnitude is
     * drivetrain-dependent (S2d); direction is the tyre contract. */
    VRX_CHECK(a.vehicle.position[0] > VRX_ZERO,
              "steering right deflects the path right (S2c tyres)");
}

VRX_TEST(idle_state_unchanged)
{
    vrx_sim_state s;
    vrx_sim_input in;
    int i;
    fx32 h0, pitch0;

    vrx_sim_reset(&s);
    h0 = s.vehicle.position[1];
    pitch0 = s.vehicle.rotation[1];
    in.throttle = VRX_ZERO;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 60; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(s.tick == 60, "ticks still advance");
    /* S2b: the car sits at its static equilibrium height (not zero) and
     * holds the equilibrium pitch. The suspension axis is tilted (front
     * heavier -> nose-down, D-S2b-6), so the contact loads carry a small
     * horizontal component that nothing balances until S2c tyre shear:
     * a bounded forward creep, drag-capped at ~5 m/s. Vertical motion
     * stays tiny (measured < 0.001 m/s, height drift < 0.1 mm). */
    VRX_CHECK(s.vehicle.velocity[0] == VRX_ZERO, "no lateral velocity");
    {
        float vy = fx32_to_float(s.vehicle.velocity[1]);
        float vz = fx32_to_float(s.vehicle.velocity[2]);
        float dy = fx32_to_float(fx32_sub(s.vehicle.position[1], h0));
        VRX_CHECK(vy > -0.01f && vy < 0.01f, "vertical velocity tiny at rest");
        VRX_CHECK(vz >= 0.0f && vz < 0.5f,
                  "no reverse; forward creep bounded (documented artifact)");
        VRX_CHECK(dy > -0.01f && dy < 0.01f,
                  "ride height holds (equilibrium, not a transient)");
        VRX_CHECK(s.vehicle.position[2] >= VRX_ZERO &&
                  fx32_to_float(s.vehicle.position[2]) < 1.0f,
                  "creep drift over 1 s bounded");
    }
    VRX_CHECK(s.vehicle.position[0] == VRX_ZERO, "path stays lateral-clean");
    VRX_CHECK(turn_diff(s.vehicle.rotation[1], pitch0) >= -5 &&
              turn_diff(s.vehicle.rotation[1], pitch0) <= 5,
              "equilibrium pitch holds");
    VRX_CHECK(!vrx_fx32_saturated(), "idle phase never saturated");
}

VRX_TEST(determinism_bit_identical)
{
    vrx_sim_state run1;
    vrx_sim_state run2;
    char line1[256];
    char line2[256];

    /* Same input sequence twice -> bit-identical state and telemetry.
     * The sim API takes no clock argument, so nothing here can depend
     * on wall time; running the scenarios back to back is itself the
     * independence check. */
    vrx_fx32_clear_flag();
    run_scenario(&run1, 360, 360);
    run_scenario(&run2, 360, 360);
    VRX_CHECK(memcmp(&run1, &run2, sizeof run1) == 0,
              "identical inputs -> bit-identical final state");
    VRX_CHECK(run1.tick == 720, "both runs reached 720 ticks");
    VRX_CHECK(run1.vehicle.velocity[2] >= VRX_ZERO &&
              run1.vehicle.velocity[2] < (fx32)(0.01f * 65536),
              "braked to rest (within suspension creep scale)");
    VRX_CHECK(!vrx_fx32_saturated(), "deterministic run never saturated");

    VRX_CHECK(vrx_sim_telemetry_format(&run1, line1, (int)sizeof line1) > 0,
              "telemetry line formats");
    VRX_CHECK(vrx_sim_telemetry_format(&run2, line2, (int)sizeof line2) > 0,
              "telemetry line formats (run 2)");
    VRX_CHECK(strcmp(line1, line2) == 0, "telemetry byte-identical");
    VRX_CHECK(strstr(line1, "tick=720") != NULL, "telemetry carries tick");
    VRX_CHECK(strstr(line1, "time_ms=12000") != NULL,
              "telemetry carries exact sim time (720 ticks = 12 s)");
    VRX_CHECK(strstr(line1, "speed=0.00") != NULL,
              "telemetry carries near-zero speed after braking");
    VRX_CHECK(strstr(line1, "pos_z=") != NULL, "telemetry carries position");
}

VRX_TEST(telemetry_truncation_safe)
{
    vrx_sim_state s;
    char small[8];
    int n;

    vrx_sim_reset(&s);
    n = vrx_sim_telemetry_format(&s, small, (int)sizeof small);
    VRX_CHECK(n >= 0, "snprintf return value sane");
    VRX_CHECK(small[sizeof small - 1] == '\0', "small buffer still NUL-terminated");
}

VRX_TEST(tick_scheduler_is_pure_integer)
{
    /* floor(ms * 3 / 50): exact 60 Hz scheduling, no drift, no remainder. */
    VRX_CHECK(vrx_sim_ticks_due(0) == 0, "t=0 -> 0 ticks");
    VRX_CHECK(vrx_sim_ticks_due(16) == 0, "16 ms -> 0 ticks");
    VRX_CHECK(vrx_sim_ticks_due(17) == 1, "17 ms -> 1 tick");
    VRX_CHECK(vrx_sim_ticks_due(33) == 1, "33 ms -> 1 tick");
    VRX_CHECK(vrx_sim_ticks_due(34) == 2, "34 ms -> 2 ticks");
    VRX_CHECK(vrx_sim_ticks_due(1000) == 60, "1 s -> 60 ticks exactly");
    VRX_CHECK(vrx_sim_ticks_due(60000) == 3600, "60 s -> 3600 ticks exactly");
}

/* S2d-1 (D-S2d-5, D-S2d-10): brake hold at rest. While brake > 0 and
 * |vz| <= V_EPS_BRAKE the drivetrain static hold zeroes vz and the wheel
 * speeds between integration phases, so the car does not move at all
 * (measured 2026-12-14, probe_s2d1: vz exactly 0, position unchanged over
 * 120 ticks). The hold applies regardless of throttle - brake wins at
 * rest (D-S2d-5). */
VRX_TEST(brake_hold_at_rest)
{
    vrx_sim_state s;
    vrx_sim_input in;
    fx32 z0;
    int i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    z0 = s.vehicle.position[2];
    in.throttle = VRX_ZERO;
    in.brake = VRX_ONE;
    in.steering = VRX_ZERO;
    for (i = 0; i < 120; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(s.vehicle.velocity[2] == VRX_ZERO,
              "vz exactly zero under brake hold");
    VRX_CHECK(s.vehicle.position[2] == z0,
              "no displacement under brake hold");
    for (i = 0; i < 4; i++) {
        VRX_CHECK(s.vehicle.wheel_speed[i] == VRX_ZERO,
                  "wheels locked under brake hold");
    }

    /* Brake beats throttle at rest (D-S2d-5). */
    vrx_sim_reset(&s);
    z0 = s.vehicle.position[2];
    in.throttle = VRX_ONE;
    in.brake = VRX_ONE;
    for (i = 0; i < 120; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(s.vehicle.velocity[2] == VRX_ZERO,
              "vz exactly zero when brake + throttle at rest");
    VRX_CHECK(s.vehicle.position[2] == z0,
              "no displacement when brake + throttle at rest");
    VRX_CHECK(!vrx_fx32_saturated(), "brake hold never saturates");
}

/* S2d-1 (D-S2d-10): launch from rest. The idle-floor torque (D-S2d-4)
 * moves the car immediately; speed strictly increases from zero with no
 * reverse (measured 2026-12-14, probe_s2d1: 0.07 m/s after the first
 * tick, 10.09 m/s at 2 s, still 1st gear). */
VRX_TEST(launch_from_rest)
{
    vrx_sim_state s;
    vrx_sim_input in;
    float prev = 0.0f;
    uint32_t i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 120; i++) { /* 2 s */
        float v;
        vrx_sim_step(&s, &in);
        v = speed_mps(&s);
        VRX_CHECK(v > prev, "speed strictly increases from rest");
        VRX_CHECK(v >= 0.0f, "no reverse on launch");
        prev = v;
    }
    VRX_CHECK(prev > 9.0f && prev < 11.0f,
              "launch speed after 2 s (S2d measured 10.1 m/s)");
    VRX_CHECK(gear_of(&s) == 1, "still 1st gear after 2 s of launch");
    VRX_CHECK(!vrx_fx32_saturated(), "launch never saturates");
}

/* S2d-1 (D-S2d-4, D-S2d-10): gear progression. Full throttle from rest:
 * the AT upshifts 1->2->3->4 exactly one gear per shift, never downshifts
 * or hunts (measured 2026-12-14, probe_s2d1: shifts at ticks 179/303/533
 * at 16.6/24.8/32.9 m/s - the D-S2d-4 5500 rpm shift speeds). */
VRX_TEST(gear_progression_under_throttle)
{
    vrx_sim_state s;
    vrx_sim_input in;
    int gear_prev, shifts = 0;
    uint32_t i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    gear_prev = gear_of(&s);
    VRX_CHECK(gear_prev == 1, "reset selects 1st gear");
    for (i = 0; i < 600; i++) { /* 10 s */
        int gear;
        vrx_sim_step(&s, &in);
        gear = gear_of(&s);
        VRX_CHECK(gear >= gear_prev, "gear never decreases");
        if (gear != gear_prev) {
            VRX_CHECK(gear == gear_prev + 1,
                      "upshift moves exactly one gear");
            shifts++;
            gear_prev = gear;
        }
    }
    VRX_CHECK(gear_prev == 4, "reaches 4th gear within 10 s");
    VRX_CHECK(shifts == 3, "exactly three upshifts (1->2->3->4)");
    VRX_CHECK(!vrx_fx32_saturated(), "gear progression never saturates");
}


/* buggy-1 (D-BUG-2): the per-car table. The three saloons carry exactly
 * the old constants, a race input picks them, and a car out of range is
 * car 0; each saloon drives bit for bit like car 0 (state hash after 10 s
 * of throttle and a turn). */
static void car_params_saloons_identical(void)
{
    int car, i;
    uint32_t h0 = 0;

    for (car = 0; car < 3; car++) { /* the saloons */
        const vrx_car_params *p = vrx_car_params_get(car);
        vrx_sim_state s;
        vrx_sim_input in;

        VRX_CHECK(p->mass == VRX_SIM_MASS, "saloon mass");
        VRX_CHECK(p->yaw_inertia == VRX_PHYS_YAW_INERTIA_DEFAULT &&
                  p->pitch_inertia == VRX_PHYS_PITCH_INERTIA_DEFAULT &&
                  p->roll_inertia == VRX_PHYS_ROLL_INERTIA_DEFAULT,
                  "saloon inertias");
        VRX_CHECK(p->track_half == VRX_PHYS_TRACK_HALF &&
                  p->wb_front == VRX_PHYS_WB_FRONT &&
                  p->wb_rear == VRX_PHYS_WB_REAR &&
                  p->mount_drop == VRX_PHYS_MOUNT_DROP &&
                  p->cg_height == VRX_PHYS_CG_HEIGHT, "saloon geometry");
        VRX_CHECK(p->sus_free == VRX_PHYS_SUS_FREE &&
                  p->sus_min == VRX_PHYS_SUS_MIN &&
                  p->sus_max == VRX_PHYS_SUS_MAX &&
                  p->spring_rate == VRX_PHYS_SPRING_RATE &&
                  p->damping == VRX_PHYS_DAMPING &&
                  p->damping_rebound == VRX_PHYS_DAMPING &&
                  p->bumpstop_zone == 0, "saloon suspension");
        VRX_CHECK(p->corner_stiff == VRX_PHYS_CORNER_STIFF &&
                  p->slip_stiff == VRX_PHYS_SLIP_STIFF, "saloon tyres");
        for (i = 0; i < 2; i++) {
            VRX_CHECK(p->wheel_radius[i] == VRX_PHYS_WHEEL_RADIUS &&
                      p->wheel_inertia[i] == VRX_PHYS_WHEEL_INERTIA,
                      "saloon wheels");
        }
        VRX_CHECK(p->rpm_per_mps == VRX_DRIVETRAIN_RPM_PER_MPS &&
                  p->torque_scale == VRX_ONE &&
                  p->drive_front == VRX_CAR_SPLIT_LEVER &&
                  p->drag_c == VRX_SIM_DRAG_C &&
                  p->brake_max == VRX_DRIVETRAIN_BRAKE_MAX,
                  "saloon drivetrain, drag, brake");
        for (i = 1; i <= VRX_DRIVETRAIN_GEARS; i++) {
            VRX_CHECK(vrx_drivetrain_ratio_car(p, i) ==
                      vrx_drivetrain_ratio(i), "saloon ratios");
        }

        vrx_sim_reset_car(&s, car);
        VRX_CHECK(s.vehicle.car == car, "reset keeps the car number");
        in.throttle = VRX_ONE;
        in.brake = VRX_ZERO;
        in.steering = 0;
        for (i = 0; i < 600; i++) {
            in.steering = i > 300 ? 1200 : 0;
            vrx_sim_step(&s, &in);
        }
        if (car == 0) {
            h0 = vrx_state_hash(&s);
        } else {
            VRX_CHECK(vrx_state_hash(&s) == h0,
                      "every saloon drives bit for bit like car 0");
        }
    }
    VRX_CHECK(vrx_car_params_get(-1) == vrx_car_params_get(0) &&
              vrx_car_params_get(VRX_CAR_PARAMS_COUNT) ==
                  vrx_car_params_get(0), "out of range is car 0");
    {
        vrx_sim_state a, b;

        vrx_sim_reset(&a);
        vrx_sim_reset_car(&b, 99);
        VRX_CHECK(memcmp(&a, &b, sizeof a) == 0,
                  "reset with a car out of range is the plain reset");
    }
}


/* buggy-2 (D-BUG-3): the buggy on flat ground. Standing 2 s it settles at
 * its ride height (CoM ~0.50 m, ground clearance of the 0.30 m class) with
 * no creep; on throttle only the rear wheels pull and it outaccelerates
 * nothing it should not (5 s: 10..30 m/s); no saturation. */
static void buggy_rest_and_launch(void)
{
    vrx_sim_state s;
    vrx_sim_input in = { 0, 0, 0 };
    vrx_sim_telemetry tm;
    fx32 y0;
    int i;
    float v;

    vrx_fx32_clear_flag();
    vrx_sim_reset_car(&s, VRX_CAR_PARAMS_BUGGY);
    VRX_CHECK(s.vehicle.car == VRX_CAR_PARAMS_BUGGY, "buggy selected");
    y0 = s.vehicle.position[1];
    VRX_CHECK(y0 > fx32_from_float(0.47f) && y0 < fx32_from_float(0.53f),
              "buggy CoM at ~0.50 m");
    for (i = 0; i < 120; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(s.vehicle.position[1] - y0 < 655 &&
              y0 - s.vehicle.position[1] < 655, "settles within 1 cm");
    VRX_CHECK(s.vehicle.position[2] < 655 && s.vehicle.position[2] > -655,
              "no creep at rest");
    in.throttle = VRX_ONE;
    for (i = 0; i < 300; i++) {
        vrx_sim_step_telemetry(&s, &in, &tm);
        if (i == 30) {
            printf("    buggy launch fx: %.1f %.1f %.1f %.1f N\n",
                   fx32_to_float(tm.wheel[0].fx), fx32_to_float(tm.wheel[1].fx),
                   fx32_to_float(tm.wheel[2].fx), fx32_to_float(tm.wheel[3].fx));
            VRX_CHECK(tm.wheel[0].fx < fx32_from_int(100) &&
                      tm.wheel[1].fx < fx32_from_int(100) &&
                      tm.wheel[2].fx > fx32_from_int(1000) &&
                      tm.wheel[3].fx > fx32_from_int(1000),
                      "rear drive: only the rear tyres pull");
        }
    }
    v = fx32_to_float(s.vehicle.velocity[2]);
    VRX_CHECK(v > 10.0f && v < 30.0f, "5 s of throttle: 10..30 m/s");
    VRX_CHECK(!vrx_fx32_saturated(), "buggy never saturates");
}


/* buggy-3 (D-BUG-4): landing assist. The buggy 3 m up, yawing at 2 rad/s
 * and rolled 8 degrees: after 0.5 s in the air the yaw rate is nearly gone
 * and it is level again; its speed is untouched (only the angular
 * velocity changes). A saloon thrown the same way keeps its yaw rate. */
static void buggy_landing_assist(void)
{
    vrx_sim_state s;
    vrx_sim_input in = { 0, 0, 0 };
    int car, i;

    for (car = 0; car <= VRX_CAR_PARAMS_BUGGY; car += VRX_CAR_PARAMS_BUGGY) {
        fx32 vz0;

        vrx_sim_reset_car(&s, car);
        s.vehicle.position[1] += fx32_from_int(3);
        s.vehicle.velocity[2] = fx32_from_int(15);
        s.vehicle.angular_velocity[1] = fx32_from_int(2);
        s.vehicle.rotation[2] = 1456; /* 8 degrees */
        vz0 = s.vehicle.velocity[2];
        for (i = 0; i < 30; i++) {
            vrx_sim_step(&s, &in);
        }
        if (car == 0) {
            VRX_CHECK(s.vehicle.angular_velocity[1] > fx32_from_float(1.9f),
                      "saloon: no assist");
        } else {
            VRX_CHECK(s.vehicle.angular_velocity[1] < fx32_from_float(0.2f),
                      "buggy: yaw rate damped in the air");
            printf("    buggy after 0.5 s: roll %d pitch %d yaw rate %.3f\n",
                   (int16_t)s.vehicle.rotation[2],
                   (int16_t)s.vehicle.rotation[1],
                   fx32_to_float(s.vehicle.angular_velocity[1]));
            VRX_CHECK((int16_t)s.vehicle.rotation[2] < 300 &&
                      (int16_t)s.vehicle.rotation[2] > -300,
                      "buggy: within 1.6 degrees of level before landing");
            VRX_CHECK(s.vehicle.velocity[2] <= vz0,
                      "buggy: the assist adds no speed");
        }
    }
}

/* The car at 20 m/s along +Z, its nose `slide` turn units off that. */
static void start_slide(vrx_sim_state *s, int car, fx32 slide)
{
    int i;

    vrx_sim_reset_car(s, car);
    s->vehicle.velocity[2] = fx32_from_int(20);
    s->vehicle.rotation[0] = (fx_turn)slide;
    s->vehicle.gear = fx32_from_int(2);
    for (i = 0; i < 4; i++) {
        s->vehicle.wheel_speed[i] = fx32_from_int(18);
    }
}

/* D-CST-1: the front wheels' angle for a steering input in a slide. */
static fx32 slide_steer(fx32 slide, fx32 steering)
{
    vrx_sim_state s;
    vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };

    start_slide(&s, 0, slide);
    in.steering = steering;
    vrx_sim_step(&s, &in);
    return s.vehicle.steering_angle;
}

static void countersteer_follows_the_slide(void)
{
    const fx32 lock = VRX_SIM_STEER_LOCK;
    fx32 a;
    int car;

    /* nose to the right of the travel: countersteer is left */
    a = slide_steer(4000, -lock);
    VRX_CHECK(a > -4010 && a < -3990, "the wheels point along the travel");
    VRX_CHECK(slide_steer(-4000, lock) == -a, "the same the other way");
    a = slide_steer(4000, -lock / 2);
    VRX_CHECK(a > -2010 && a < -1990, "half the lock, half the angle");
    VRX_CHECK(slide_steer(12000, -lock) == -VRX_SIM_COUNTER_LOCK,
              "25 degrees at most");
    VRX_CHECK(slide_steer(1500, -lock) == -lock, "small slide: as before");
    VRX_CHECK(slide_steer(4000, lock) == lock, "into the turn: as before");
    VRX_CHECK(slide_steer(4000, VRX_ZERO) == VRX_ZERO, "hands off: straight");

    /* A 30 degree slide on dry asphalt, gas and countersteer held: straight
     * again and still fast, with every kind of car. */
    for (car = 0; car < VRX_CAR_PARAMS_COUNT; car++) {
        vrx_sim_state s;
        int t;

        vrx_fx32_clear_flag();
        start_slide(&s, car, 5461);
        for (t = 0; t < 180; t++) {
            fx_turn travel = fx_atan2(s.vehicle.velocity[0],
                                      s.vehicle.velocity[2]);
            int off = (int16_t)(fx_turn)(s.vehicle.rotation[0] - travel);
            vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };

            in.steering = off > 728 ? -lock : off < -728 ? lock : VRX_ZERO;
            vrx_sim_step(&s, &in);
        }
        {
            fx_vec3 vel = { s.vehicle.velocity[0], VRX_ZERO,
                            s.vehicle.velocity[2] };
            int off = (int16_t)(fx_turn)(s.vehicle.rotation[0] -
                                         fx_atan2(vel.x, vel.z));

            printf("    car %d after 3 s: %.1f m/s, slide %.1f deg\n", car,
                   fx32_to_float(fx_vec3_len(vel)), off * 360.0 / 65536.0);
            VRX_CHECK(off < 1100 && off > -1100, "the slide is over");
            VRX_CHECK(fx_vec3_len(vel) > fx32_from_int(18), "still fast");
            VRX_CHECK(!vrx_fx32_saturated(), "no saturation");
        }
    }
}

const vrx_test_case vrx_vehicle_tests[] = {
    { "accel_monotonic_under_throttle", accel_monotonic_under_throttle },
    { "brake_monotonic_to_stop", brake_monotonic_to_stop },
    { "sane_ranges_long_run", sane_ranges_long_run },
    { "input_clamping_and_passthrough", input_clamping_and_passthrough },
    { "idle_state_unchanged", idle_state_unchanged },
    { "determinism_bit_identical", determinism_bit_identical },
    { "telemetry_truncation_safe", telemetry_truncation_safe },
    { "tick_scheduler_is_pure_integer", tick_scheduler_is_pure_integer },
    { "brake_hold_at_rest", brake_hold_at_rest },
    { "launch_from_rest", launch_from_rest },
    { "gear_progression_under_throttle", gear_progression_under_throttle },
    { "car_params_saloons_identical", car_params_saloons_identical },
    { "buggy_rest_and_launch", buggy_rest_and_launch },
    { "buggy_landing_assist", buggy_landing_assist },
    { "countersteer_follows_the_slide", countersteer_follows_the_slide },
};

const int vrx_vehicle_count =
    (int)(sizeof vrx_vehicle_tests / sizeof vrx_vehicle_tests[0]);
