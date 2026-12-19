#include "test_harness.h"
#include "core/vrx_sim.h"
#include "math/fx32.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* S2e-b-1 (D-S2e-2/3/4): M2-exit scenario tests + handling-balance
 * characterization. ZERO engine code: everything here observes the frozen
 * S2c/S2d sim through public state (velocity, angular_velocity, position,
 * wheel_speed, gear) - no new engine fields, no retune (D-S2e-4).
 *
 * Conventions (D-S2e-2): vrx_fx32_clear_flag() before every run,
 * !vrx_fx32_saturated() at the end of every scenario, state-only
 * observables (slip angles / tyre forces are per-step locals, D-S2b-7a).
 *
 * All bands are MEASURED values pinned 2026-12-15 from tools/probe_s2e.c
 * (throwaway probe, deleted after this slice per the D-BASE-1 precedent);
 * the dated comment at each pin records the measured value.
 *
 * Measured deviations from the D-S2e-3 static predictions (characterize,
 * do not retune - the measurements supersede the static estimates):
 * - launch: wheels stay within 0.006 m/s of body speed (probe (e)); the
 *   static "front brackets the friction circle at launch" prediction does
 *   not materialize as slip - launch is torque-limited, not friction-
 *   limited.
 * - braking: no rear-lock tendency - rear wheel_speed tracks vz within
 *   0.062 m/s over the whole stop (probe (b)); the D-S2d-5 friction-circle
 *   cap keeps the unloaded rear axle under its brake request. "Rear
 *   approaches lock first" is not observed.
 * - steady corner: measured understeer gradient K ~ +0.00095 rad/(m/s^2)
 *   (probe (f), see handling_balance_steady_state) - near-neutral with a
 *   trace of understeer, ~10x milder than the static friction-ellipse
 *   estimate, consistent with the D-S2c-6 skidpad fit.
 */

/* Signed helpers are file-local statics (self-contained suite style). */

static float speed_mps(const vrx_sim_state *s)
{
    return fx32_to_float(s->vehicle.velocity[2]);
}

static int gear_of(const vrx_sim_state *s)
{
    return (int32_t)(s->vehicle.gear) >> 16;
}

static float yaw_rate(const vrx_sim_state *s) /* rad/s, + = right */
{
    return fx32_to_float(s->vehicle.angular_velocity[1]);
}

static float total_speed(const vrx_sim_state *s)
{
    float vx = fx32_to_float(s->vehicle.velocity[0]);
    float vy = fx32_to_float(s->vehicle.velocity[1]);
    float vz = fx32_to_float(s->vehicle.velocity[2]);
    return sqrtf(vx * vx + vy * vy + vz * vz);
}

static int state_finite(const vrx_sim_state *s)
{
    int i;
    for (i = 0; i < 3; i++) {
        if (!isfinite(fx32_to_float(s->vehicle.position[i]))) return 0;
        if (!isfinite(fx32_to_float(s->vehicle.velocity[i]))) return 0;
    }
    return 1;
}

/* Shared corner-run helper (scenario_corner + handling_balance):
 * n_entry ticks of straight acceleration, then steer 1024 tu with
 * throttle zero for n_window ticks. Accumulates min/max of |v| and wy
 * plus means of ay = |v|*wy and R = |v|/wy over the steady window
 * (ticks steady_from..n_window), and checks the per-tick invariants
 * every corner run must hold (path never reverses laterally, ride
 * height holds, state finite). The window ends 1.5 s before the
 * documented ground-loss artifact zone (probe (c)/(c2): suspension
 * limits hit at t_c ~ 6 s). */
typedef struct {
    float v_entry;
    float v_min, v_max;
    float wy_min, wy_max;
    float ay_mean, r_mean;
    float px_end;
} corner_stats;

static corner_stats run_corner_steady(uint32_t n_entry, uint32_t n_window,
                                      uint32_t steady_from)
{
    vrx_sim_state s;
    vrx_sim_input in;
    corner_stats st;
    float px_prev;
    float ay_sum = 0.0f, r_sum = 0.0f;
    uint32_t n_steady = 0;
    uint32_t i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    memset(&st, 0, sizeof st);
    st.v_min = 1e9f;
    st.v_max = -1e9f;
    st.wy_min = 1e9f;
    st.wy_max = -1e9f;

    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < n_entry; i++) {
        vrx_sim_step(&s, &in);
    }
    st.v_entry = speed_mps(&s);
    px_prev = fx32_to_float(s.vehicle.position[0]);
    in.throttle = VRX_ZERO;
    in.steering = (fx32)1024;
    for (i = 0; i < n_window; i++) {
        float v, wy, ay, r, px, py;
        vrx_sim_step(&s, &in);
        v = total_speed(&s);
        wy = yaw_rate(&s);
        ay = v * wy;
        r = (wy != 0.0f) ? v / wy : 0.0f;
        px = fx32_to_float(s.vehicle.position[0]);
        py = fx32_to_float(s.vehicle.position[1]);
        VRX_CHECK(px >= px_prev, "corner path never reverses laterally");
        px_prev = px;
        VRX_CHECK(py > 0.44f && py < 0.47f, "ride height holds in corner");
        VRX_CHECK(state_finite(&s), "state finite during corner");
        st.px_end = px;
        if (i + 1 >= steady_from) {
            ay_sum += ay;
            r_sum += r;
            n_steady++;
            if (v < st.v_min) st.v_min = v;
            if (v > st.v_max) st.v_max = v;
            if (wy < st.wy_min) st.wy_min = wy;
            if (wy > st.wy_max) st.wy_max = wy;
        }
    }
    st.ay_mean = ay_sum / (float)n_steady;
    st.r_mean = r_sum / (float)n_steady;
    return st;
}

/* Scenario 1 (D-S2e-2): full throttle from rest, 10 s.
 * Measured 2026-12-15 (probe (a)): speed strictly increases EVERY tick
 * (no dips over 600 ticks), 6 s -> 27.03 m/s (S2d-1 pin), 10 s ->
 * 33.546 m/s, z = 213.77 m, 4th gear, no saturation. */
VRX_TEST(scenario_accelerate)
{
    vrx_sim_state s;
    vrx_sim_input in;
    float v_prev = 0.0f;
    uint32_t i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 600; i++) { /* 10 s at 60 Hz */
        float v;
        vrx_sim_step(&s, &in);
        v = speed_mps(&s);
        VRX_CHECK(v > v_prev, "speed strictly increases under full throttle");
        v_prev = v;
    }
    VRX_CHECK(v_prev > 33.0f && v_prev < 34.0f,
              "10 s full throttle reaches ~33.5 m/s (measured 33.546)");
    VRX_CHECK(fx32_to_float(s.vehicle.position[2]) > 210.0f &&
                  fx32_to_float(s.vehicle.position[2]) < 217.5f,
              "10 s distance ~213.8 m (measured 213.77)");
    VRX_CHECK(gear_of(&s) >= 3 && gear_of(&s) <= 4,
              "reaches 3rd/4th gear (measured 4th)");
    VRX_CHECK(state_finite(&s), "state finite");
    VRX_CHECK(!vrx_fx32_saturated(), "accel scenario never saturates");
}

/* Scenario 2 (D-S2e-2): 6 s full-throttle cruise, then full brake to a
 * stop, then brake hold. Measured 2026-12-15 (probe (b)): cruise
 * 27.033 m/s; speed NEVER rises on any tick (no tick shows an increase);
 * stop at brake tick 189 (3.15 s), 41.59 m; mean decel 8.58 m/s^2
 * (D-S2d-5 band 8..9); rear wheels track vz within 0.062 m/s (no lock -
 * see header); brake hold zeroes vz exactly and freezes position and
 * wheel speeds (D-S2d-5). */
VRX_TEST(scenario_brake)
{
    vrx_sim_state s;
    vrx_sim_input in;
    float v_cruise, v_prev, z0, rear_dev_max = 0.0f;
    int stop_tick = -1;
    int i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 360; i++) { /* 6 s cruise */
        vrx_sim_step(&s, &in);
    }
    v_cruise = speed_mps(&s);
    VRX_CHECK(v_cruise > 26.8f && v_cruise < 27.3f,
              "6 s cruise reaches ~27 m/s (measured 27.033)");
    v_prev = v_cruise;
    z0 = fx32_to_float(s.vehicle.position[2]);

    in.throttle = VRX_ZERO;
    in.brake = VRX_ONE;
    for (i = 0; i < 900; i++) { /* stop budget */
        float v, rear_ws, dev;
        vrx_sim_step(&s, &in);
        v = speed_mps(&s);
        VRX_CHECK(v <= v_prev, "speed never increases under brake");
        if (v > 1.0f) {
            rear_ws = (fx32_to_float(s.vehicle.wheel_speed[2]) +
                       fx32_to_float(s.vehicle.wheel_speed[3])) * 0.5f;
            dev = v - rear_ws;
            if (dev < 0.0f) dev = -dev;
            if (dev > rear_dev_max) rear_dev_max = dev;
        }
        v_prev = v;
        if (stop_tick < 0 && v == 0.0f) {
            stop_tick = i + 1;
            z0 = fx32_to_float(s.vehicle.position[2]) - z0;
            break;
        }
    }
    VRX_CHECK(stop_tick > 0, "car comes to a full stop under brake");
    VRX_CHECK(stop_tick >= 180 && stop_tick <= 200,
              "stop at brake tick ~189 (measured 189)");
    VRX_CHECK(z0 > 40.0f && z0 < 43.5f,
              "stop distance ~41.6 m (measured 41.59)");
    VRX_CHECK(v_cruise * 60.0f / (float)stop_tick > 8.2f &&
                  v_cruise * 60.0f / (float)stop_tick < 9.0f,
              "mean decel ~8.6 m/s^2 (measured 8.582, D-S2d-5 band)");
    VRX_CHECK(rear_dev_max <= 0.10f,
              "rear wheels never approach lock (max dev 0.062 m/s)");

    /* Brake hold at rest (D-S2d-5): 120 more ticks, everything frozen. */
    {
        fx32 z_hold = s.vehicle.position[2];
        for (i = 0; i < 120; i++) {
            vrx_sim_step(&s, &in);
        }
        VRX_CHECK(s.vehicle.velocity[2] == VRX_ZERO,
                  "vz exactly zero under brake hold");
        VRX_CHECK(s.vehicle.position[2] == z_hold,
                  "position frozen under brake hold");
        for (i = 0; i < 4; i++) {
            VRX_CHECK(s.vehicle.wheel_speed[i] == VRX_ZERO,
                      "wheel speeds zero under brake hold");
        }
    }
    VRX_CHECK(!vrx_fx32_saturated(), "brake scenario never saturates");
}

/* Scenario 3 (D-S2e-2): 2 s acceleration entry, then a steady 1024 tu
 * corner, coasting. Measured 2026-12-15 (probe (c)): entry 9.976 m/s;
 * steady window (corner ticks 60-300), re-measured 2026-12-19 after drag
 * became heading-independent (D-S3-32; the car now slows through the whole
 * corner): |v| 8.891..9.707, wy 0.3327..0.3614, ay mean 3.219, R mean
 * 26.786; path curves consistently right (px monotonic, ends at 31.64 m); py 0.452 constant. Window ends 1.5 s
 * before the documented ground-loss artifact zone. */
VRX_TEST(scenario_corner)
{
    corner_stats st = run_corner_steady(120, 300, 60);

    VRX_CHECK(st.v_entry > 9.7f && st.v_entry < 10.3f,
              "corner entry ~10 m/s (measured 9.976)");
    VRX_CHECK(st.v_min > 8.8f && st.v_max < 9.8f,
              "steady |v| 8.89..9.71 m/s (measured)");
    VRX_CHECK(st.wy_min > 0.33f && st.wy_max < 0.38f,
              "steady yaw rate 0.333..0.361 rad/s (measured)");
    VRX_CHECK(st.wy_max - st.wy_min <= 0.03f,
              "yaw rate steady (range 0.029 <= 0.03)");
    VRX_CHECK(st.ay_mean > 3.1f && st.ay_mean < 3.6f,
              "steady lateral accel ~3.2 m/s^2 (measured mean 3.219)");
    VRX_CHECK(st.r_mean > 26.0f && st.r_mean < 27.5f,
              "steady radius ~26.8 m (measured mean 26.786)");
    VRX_CHECK(st.px_end > 29.0f && st.px_end < 36.0f,
              "path curves consistently right (measured 31.64 m)");
    VRX_CHECK(!vrx_fx32_saturated(), "corner scenario never saturates");
}

/* Scenario 4 (D-S2e-2): power-on slide, recipe A - the D-S2c-6 validated
 * limit behavior: 144-tick accel entry (~12.7 m/s), then steer 740 tu +
 * FULL throttle. Measured 2026-12-15 (probe (d)): sustained
 * friction-limited oversteer - yaw rate climbs 0.04 -> 0.65 rad/s (past
 * the 0.25..0.36 steady-corner band), lateral velocity grows 0.05 ->
 * 18.7 m/s while forward speed scrubs 14.1 -> 1.0 m/s (the three
 * divergence observables: yaw rate, lateral slip, speed scrub).
 *
 * The window is 210 ticks (3.5 s): the run enters the documented
 * ground-loss rollover artifact at tick 253 (4.22 s, pos_y < 0.30) and
 * fx32 saturation at tick 286 (4.77 s) - both AFTER the window (a
 * full-throttle spin can end in a rollover, state stays finite;
 * D-S2c-2 / D-S2e-3 backlog).
 *
 * Recipe B (brake-into-corner, full and half brake + steer 740) was
 * measured MORE ROBUST but REJECTED: both variants stop cleanly (2.75 s
 * / 4.5 s, peak lateral 4.2 / 7.8 m/s) without a sustained slide state -
 * not the slide D-S2e-2 asks for. */
VRX_TEST(scenario_slide)
{
    vrx_sim_state s;
    vrx_sim_input in;
    float px_prev = 0.0f;
    float vx_early = 0.0f, vx_late = 0.0f;
    int i;

    vrx_fx32_clear_flag();
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 144; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(speed_mps(&s) > 12.5f && speed_mps(&s) < 12.9f,
              "slide entry ~12.7 m/s (measured 12.677)");
    in.steering = (fx32)740;
    for (i = 0; i < 210; i++) { /* 3.5 s bounded window */
        float v, wy, vx, px, py;
        vrx_sim_step(&s, &in);
        v = total_speed(&s);
        wy = yaw_rate(&s);
        vx = fx32_to_float(s.vehicle.velocity[0]);
        px = fx32_to_float(s.vehicle.position[0]);
        py = fx32_to_float(s.vehicle.position[1]);
        VRX_CHECK(px >= px_prev, "slide path never reverses laterally");
        px_prev = px;
        VRX_CHECK(py > 0.44f && py < 0.47f,
                  "ride height holds (window ends before rollover)");
        VRX_CHECK(v > 12.4f && v < 19.6f,
                  "total speed bounded (measured 12.76..19.45)");
        VRX_CHECK(wy > 0.02f && wy < 0.70f,
                  "yaw rate bounded (measured 0.039..0.647 rad/s)");
        VRX_CHECK(vx >= 0.0f && vx < 19.2f,
                  "lateral velocity bounded (measured 0.05..18.76)");
        VRX_CHECK(state_finite(&s), "state finite during slide");
        if (i + 1 == 30) vx_early = vx;
    }
    vx_late = fx32_to_float(s.vehicle.velocity[0]);
    VRX_CHECK(vx_early > 1.5f && vx_early < 3.0f,
              "lateral velocity ~2.2 m/s at 0.5 s (measured 2.163)");
    VRX_CHECK(vx_late > 17.5f && vx_late < 19.5f,
              "lateral velocity ~18.7 m/s at window end (measured 18.667)");
    VRX_CHECK(vx_late > 5.0f * vx_early,
              "slide diverges: lateral velocity grows >5x early value");
    VRX_CHECK(yaw_rate(&s) > 0.55f,
              "yaw rate ends past the steady-corner band (measured 0.647)");
    VRX_CHECK(fx32_to_float(s.vehicle.velocity[2]) >= 0.0f &&
                  fx32_to_float(s.vehicle.velocity[2]) < 2.0f,
              "forward speed scrubbed to ~1 m/s (measured 0.972)");
    VRX_CHECK(!vrx_fx32_saturated(),
              "slide window ends before saturation (tick 286)");

    /* Determinism: the slide is the most chaotic scenario, so it gets
     * the extra bit-identical check (D-S2e-2): a fresh run of the same
     * recipe must memcmp the checked run's final state. */
    {
        vrx_sim_state a;
        vrx_fx32_clear_flag();
        vrx_sim_reset(&a);
        in.steering = VRX_ZERO;
        for (i = 0; i < 144; i++) {
            vrx_sim_step(&a, &in);
        }
        in.steering = (fx32)740;
        for (i = 0; i < 210; i++) {
            vrx_sim_step(&a, &in);
        }
        VRX_CHECK(memcmp(&s, &a, sizeof s) == 0,
                  "slide is bit-identical across runs");
    }
}

/* Handling-balance characterization (D-S2e-3: characterize + pin +
 * document, NO retune). Two steady corners, same steer 1024 tu, two
 * entry speeds; steady window = corner ticks 60-300. Measured
 * 2026-12-19 (D-S3-32, heading-independent drag; supersedes 2026-12-15):
 *   90-tick entry  (6.915 m/s):  |v| 6.447..6.793, wy 0.2444..0.2570,
 *                                ay mean 1.6583, R mean 26.4035
 *   120-tick entry (9.976 m/s):  |v| 8.891..9.707, wy 0.3327..0.3614,
 *                                ay mean 3.2189, R mean 26.7860
 *
 * Understeer gradient from delta = L/R + K*ay (delta = 1024 tu =
 * 0.09817 rad, L = 2.55 m = WB_FRONT 1.20 + WB_REAR 1.35):
 *   K(6.9 m/s)  = (0.09817 - 2.55/26.4035)/1.6583 = +0.000963
 *   K(10.0 m/s) = (0.09817 - 2.55/26.7860)/3.2189 = +0.000924
 * K ~ +0.00095, speed-stable: near-neutral with a trace of understeer,
 * ~10x milder than the static friction-ellipse estimate and consistent
 * with the D-S2c-6 skidpad fit. No retune (D-S2e-4); the static
 * prediction is superseded by this measurement. */
VRX_TEST(handling_balance_steady_state)
{
    corner_stats slow = run_corner_steady(90, 300, 60);
    corner_stats fast = run_corner_steady(120, 300, 60);
    const float delta_rad = 1024.0f * (6.283185307179586f / 65536.0f);
    const float wb = 2.55f; /* VRX_PHYS_WB_FRONT 1.20 + WB_REAR 1.35 */
    float k_slow, k_fast;

    VRX_CHECK(slow.v_entry > 6.7f && slow.v_entry < 7.2f,
              "slow entry ~6.9 m/s (measured 6.915)");
    VRX_CHECK(fast.v_entry > 9.7f && fast.v_entry < 10.3f,
              "fast entry ~10 m/s (measured 9.976)");

    VRX_CHECK(slow.v_min > 6.4f && slow.v_max < 6.9f,
              "slow steady |v| 6.45..6.79 m/s (measured)");
    VRX_CHECK(slow.wy_min > 0.24f && slow.wy_max < 0.27f,
              "slow steady yaw rate 0.244..0.257 rad/s (measured)");
    VRX_CHECK(slow.wy_max - slow.wy_min <= 0.03f,
              "slow yaw rate steady (range 0.013 <= 0.03)");
    VRX_CHECK(slow.ay_mean > 1.6f && slow.ay_mean < 1.8f,
              "slow lateral accel ~1.66 m/s^2 (measured mean 1.6583)");
    VRX_CHECK(slow.r_mean > 26.0f && slow.r_mean < 26.8f,
              "slow radius ~26.4 m (measured mean 26.4035)");
    VRX_CHECK(slow.px_end > 17.0f && slow.px_end < 22.0f,
              "slow path curves right (measured 19.07 m)");

    VRX_CHECK(fast.v_min > 8.8f && fast.v_max < 9.8f,
              "fast steady |v| 8.89..9.71 m/s (measured)");
    VRX_CHECK(fast.wy_min > 0.33f && fast.wy_max < 0.38f,
              "fast steady yaw rate 0.333..0.361 rad/s (measured)");
    VRX_CHECK(fast.wy_max - fast.wy_min <= 0.03f,
              "fast yaw rate steady (range 0.029 <= 0.03)");
    VRX_CHECK(fast.ay_mean > 3.1f && fast.ay_mean < 3.6f,
              "fast lateral accel ~3.22 m/s^2 (measured mean 3.2189)");
    VRX_CHECK(fast.r_mean > 26.0f && fast.r_mean < 27.5f,
              "fast radius ~26.8 m (measured mean 26.7860)");
    VRX_CHECK(fast.px_end > 29.0f && fast.px_end < 36.0f,
              "fast path curves right (measured 31.64 m)");

    k_slow = (delta_rad - wb / slow.r_mean) / slow.ay_mean;
    k_fast = (delta_rad - wb / fast.r_mean) / fast.ay_mean;
    VRX_CHECK(k_slow > 0.0008f && k_slow < 0.0012f,
              "understeer gradient K(6.9 m/s) ~ +0.001 (measured +0.000963)");
    VRX_CHECK(k_fast > 0.0008f && k_fast < 0.0012f,
              "understeer gradient K(10.0 m/s) ~ +0.001 (measured +0.000924)");
    VRX_CHECK(!vrx_fx32_saturated(), "balance runs never saturate");
}

/* D-S3-31 regression: pitch/roll must be restored at EVERY heading, not
 * just near yaw 0. Before the fix the world-axis moment/omega were used as
 * pitch/roll directly, so a parked car facing 90..270 deg tipped over from
 * a 1 deg nudge. Parked, no input: nudge roll and pitch, let it settle. */
VRX_TEST(attitude_settles_at_every_heading)
{
    const int nudge = 182; /* turn units, ~1 deg */
    int h, axis, sign, i;

    for (h = 0; h < 16; h++) {
        for (axis = 1; axis <= 2; axis++) { /* rotation[]: 1 pitch, 2 roll */
            for (sign = -1; sign <= 1; sign += 2) {
                vrx_sim_state s;
                vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
                int pitch0, d_pitch, roll, peak = 0;

                vrx_fx32_clear_flag();
                vrx_sim_reset(&s);
                pitch0 = (int16_t)s.vehicle.rotation[1];
                s.vehicle.rotation[0] = (fx_turn)(h * 4096);
                s.vehicle.rotation[axis] =
                    (fx_turn)(s.vehicle.rotation[axis] + sign * nudge);
                for (i = 0; i < 300; i++) { /* 5 s */
                    vrx_sim_step(&s, &in);
                    d_pitch = abs((int16_t)s.vehicle.rotation[1] - pitch0);
                    roll = abs((int16_t)s.vehicle.rotation[2]);
                    if (d_pitch > peak) peak = d_pitch;
                    if (roll > peak) peak = roll;
                }
                VRX_CHECK(peak <= nudge, "nudge never grows");
                VRX_CHECK(d_pitch <= 9 && roll <= 9,
                          "attitude settles within ~0.05 deg of rest");
                VRX_CHECK(!vrx_fx32_saturated(), "nudge never saturates");
            }
        }
    }
}

/* D-S3-31 regression, as driven: accelerate, corner for 4 s (through large
 * heading changes), release everything. Bounds on roll hold throughout and
 * the four suspension lengths must be still and level afterwards. */
VRX_TEST(suspension_settles_after_corner)
{
    static const int entry_ticks[3] = { 120, 200, 300 }; /* ~10/18/24 m/s */
    static const int steer[4] = { 1024, -1024, 2048, -2048 };
    int e, k, i, w;

    for (e = 0; e < 3; e++) {
        for (k = 0; k < 4; k++) {
            vrx_sim_state s;
            vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };
            fx32 lo[4], hi[4];
            int peak_roll = 0;

            vrx_fx32_clear_flag();
            vrx_sim_reset(&s);
            for (i = 0; i < entry_ticks[e]; i++) {
                vrx_sim_step(&s, &in);
            }
            in.throttle = VRX_ZERO;
            in.steering = (fx32)steer[k];
            for (i = 0; i < 240 + 600; i++) { /* 4 s corner, 10 s release */
                int roll;
                float py;
                if (i == 240) in.steering = VRX_ZERO;
                vrx_sim_step(&s, &in);
                roll = abs((int16_t)s.vehicle.rotation[2]);
                if (roll > peak_roll) peak_roll = roll;
                py = fx32_to_float(s.vehicle.position[1]);
                VRX_CHECK(py > 0.43f && py < 0.48f,
                          "ride height holds through and after the corner");
                for (w = 0; w < 4; w++) { /* window: the last second */
                    fx32 len = s.vehicle.suspension_length[w];
                    if (i == 780 || (i > 780 && len < lo[w])) lo[w] = len;
                    if (i == 780 || (i > 780 && len > hi[w])) hi[w] = len;
                }
            }
            VRX_CHECK(peak_roll < 1092, "peak roll stays under 6 deg");
            VRX_CHECK(abs((int16_t)s.vehicle.rotation[2]) <= 18,
                      "car sits level (0.1 deg) after the corner");
            for (w = 0; w < 4; w++) {
                VRX_CHECK(fx32_to_float(hi[w] - lo[w]) < 0.002f,
                          "suspension is still (<2 mm) after the corner");
            }
            VRX_CHECK(!vrx_fx32_saturated(), "corner never saturates");
        }
    }
}

static float ground_speed_mps(const vrx_sim_state *s)
{
    float vx = fx32_to_float(s->vehicle.velocity[0]);
    float vz = fx32_to_float(s->vehicle.velocity[2]);
    return sqrtf(vx * vx + vz * vz);
}

/* D-S3-32 regression: brake and drag used world vz, so facing 180 deg the
 * brake ACCELERATED the car. Straight runs must match at every heading.
 * Measured 2026-12-19, all 16 headings: 6 s throttle 27.03 m/s, then
 * either 5 s coast -> 22.234 m/s or full brake -> stop in 189 ticks. */
VRX_TEST(brake_and_drag_same_at_every_heading)
{
    int h, i;

    for (h = 0; h < 16; h++) {
        vrx_sim_state s, coast;
        vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };
        float v_prev, v;
        int stop_tick = -1;
        fx32 x, z;

        vrx_fx32_clear_flag();
        vrx_sim_reset(&s);
        s.vehicle.rotation[0] = (fx_turn)(h * 4096);
        for (i = 0; i < 360; i++) vrx_sim_step(&s, &in);
        v_prev = ground_speed_mps(&s);
        VRX_CHECK(v_prev > 26.98f && v_prev < 27.08f,
                  "6 s throttle speed is heading-independent (27.03)");

        coast = s;
        in.throttle = VRX_ZERO;
        for (i = 0; i < 300; i++) vrx_sim_step(&coast, &in);
        v = ground_speed_mps(&coast);
        VRX_CHECK(v > 22.18f && v < 22.28f,
                  "drag is heading-independent (coast to 22.234)");

        in.brake = VRX_ONE;
        for (i = 0; i < 300 && stop_tick < 0; i++) {
            vrx_sim_step(&s, &in);
            v = ground_speed_mps(&s);
            VRX_CHECK(v <= v_prev + 0.001f, "brake never adds speed");
            v_prev = v;
            if (v == 0.0f) stop_tick = i + 1;
        }
        VRX_CHECK(stop_tick >= 186 && stop_tick <= 192,
                  "stop time is heading-independent (189 ticks)");
        x = s.vehicle.position[0];
        z = s.vehicle.position[2];
        for (i = 0; i < 120; i++) vrx_sim_step(&s, &in);
        VRX_CHECK(s.vehicle.position[0] == x && s.vehicle.position[2] == z,
                  "brake hold freezes the car at every heading");
        VRX_CHECK(!vrx_fx32_saturated(), "brake/drag never saturates");
    }
}

/* D-S3-32, as driven: brake hard mid-corner with the wheel still turned. */
VRX_TEST(brake_in_corner_stops_and_holds)
{
    static const int steer[4] = { 1024, -1024, 2048, -2048 };
    int k, i;

    for (k = 0; k < 4; k++) {
        vrx_sim_state s;
        vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };
        float v_prev, v = 1.0f;

        vrx_fx32_clear_flag();
        vrx_sim_reset(&s);
        for (i = 0; i < 200; i++) vrx_sim_step(&s, &in);
        in.throttle = VRX_ZERO;
        in.steering = (fx32)steer[k];
        for (i = 0; i < 120; i++) vrx_sim_step(&s, &in);
        in.brake = VRX_ONE;
        v_prev = ground_speed_mps(&s);
        for (i = 0; i < 300; i++) { /* measured stop: 119..126 ticks */
            vrx_sim_step(&s, &in);
            v = ground_speed_mps(&s);
            VRX_CHECK(v <= v_prev + 0.001f,
                      "brake never adds speed in a corner");
            v_prev = v;
        }
        VRX_CHECK(v == 0.0f, "car stops and holds after a corner brake");
        VRX_CHECK(!vrx_fx32_saturated(), "corner brake never saturates");
    }
}

const vrx_test_case vrx_scenarios_tests[] = {
    { "scenario_accelerate", scenario_accelerate },
    { "scenario_brake", scenario_brake },
    { "scenario_corner", scenario_corner },
    { "scenario_slide", scenario_slide },
    { "handling_balance_steady_state", handling_balance_steady_state },
    { "attitude_settles_at_every_heading", attitude_settles_at_every_heading },
    { "suspension_settles_after_corner", suspension_settles_after_corner },
    { "brake_and_drag_same_at_every_heading",
      brake_and_drag_same_at_every_heading },
    { "brake_in_corner_stops_and_holds", brake_in_corner_stops_and_holds },
};

const int vrx_scenarios_count =
    (int)(sizeof vrx_scenarios_tests / sizeof vrx_scenarios_tests[0]);