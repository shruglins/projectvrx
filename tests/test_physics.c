#include "test_harness.h"
#include "fp_ref.h"
#include "core/vrx_sim.h"
#include "physics/vrx_physics.h"
#include "math/fx_trig.h"

#include <math.h>
#include <stdlib.h> /* abs() - declared here per C99; mingw pulled it in
                     * transitively, strict musl (Linux cross-build) did
                     * not (found by the S3a Linux cross-build) */
#include <string.h>

/* S2a rigid-body chassis integration tests (spec 8.1; docs/physics.md).
 *
 * Tolerances follow the S1b documented budget (docs/fixed_point.md):
 *   - single-rounding composed ops (moment: exact int64 products, one
 *     fx32_from_q32 rounding): <= 1.0 unit;
 *   - rotation delta (fx32_mul + fx32_div, two roundings): <= 1.0 turn unit;
 *   - body->world transform (trig LUT + mat3 xform, composed): <= 3.0 units
 *     for vectors with |component| <= 1.5 (2-unit composed budget plus the
 *     ~0.511-unit LUT error scaled by vector length).
 * Test drivers may use doubles (like fp_ref.c); the engine path stays fx32. */

#define TOL_MOM   1.0   /* one rounding: fx32_from_q32 */
#define TOL_DELTA 1.0   /* two roundings: mul + div */
#define TOL_XFORM 3.0   /* composed: trig LUT + mat3 xform */

#define CHK_NEAR_D(a, b, tol, msg) \
    VRX_CHECK(fabs((double)(a) - (double)(b)) <= (tol), msg)

/* Signed difference of two fx_turn values as an int (portable two's-
 * complement wrap, no implementation-defined casts). */
static int turn_diff(fx_turn a, fx_turn b)
{
    int d = (int)a - (int)b;
    if (d >= 32768) d -= 65536;
    if (d < -32768) d += 65536;
    return d;
}

/* One fx_turn value as a signed angle (-32768..32767). */
static int turn_signed(fx_turn u)
{
    return (u >= 32768) ? (int)u - 65536 : (int)u;
}

static fx_vec3 mkfx(double x, double y, double z)
{
    fx_vec3 v;
    v.x = ref_to_fx(x);
    v.y = ref_to_fx(y);
    v.z = ref_to_fx(z);
    return v;
}

static ref_vec3 mkref(fx_vec3 v)
{
    ref_vec3 r;
    r.x = ref_from_fx(v.x);
    r.y = ref_from_fx(v.y);
    r.z = ref_from_fx(v.z);
    return r;
}

static void zero_input(vrx_sim_input *in)
{
    in->throttle = VRX_ZERO;
    in->brake = VRX_ZERO;
    in->steering = VRX_ZERO;
}

/* ---- moment vs double reference ------------------------------------- */

VRX_TEST(moment_matches_reference)
{
    /* Both sides see the same quantized inputs, so the fx32 result differs
     * from the double reference only by the single fx32_from_q32 rounding. */
    static const double cases[][6] = {
        {    0.0,     0.0, 3000.0,  0.80,  0.00, 0.40 },
        { 1000.0,  -500.0, 2000.0, -1.00,  0.50, 1.50 },
        {-2500.0,  1500.0,-3000.0,  2.00, -1.00, 0.75 },
        {    0.0,     0.0,    0.0,  1.00,  1.00, 1.00 },
        {  750.5, -1250.25, 999.75, -1.5,  1.25,-0.875 },
    };
    size_t i;
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        fx_vec3 F = mkfx(cases[i][0], cases[i][1], cases[i][2]);
        fx_vec3 r = mkfx(cases[i][3], cases[i][4], cases[i][5]);
        fx_vec3 M = vrx_phys_moment(F, r);
        ref_vec3 Mr = ref_phys_moment(mkref(F), mkref(r));
        CHK_NEAR_D(ref_from_fx(M.x), Mr.x, TOL_MOM, "moment x vs ref");
        CHK_NEAR_D(ref_from_fx(M.y), Mr.y, TOL_MOM, "moment y vs ref");
        CHK_NEAR_D(ref_from_fx(M.z), Mr.z, TOL_MOM, "moment z vs ref");
    }
    VRX_CHECK(!vrx_fx32_saturated(), "moment cases never saturate");
}

VRX_TEST(moment_relation_to_cross_product)
{
    /* Pin the generator convention: M = (cross(r,F).x, -cross(r,F).y,
     * cross(r,F).z). The left-handed cross agrees with the rotation
     * generators on pitch/roll but is sign-flipped about yaw. */
    fx_vec3 F = mkfx(1234.5, -678.25, 2500.0);
    fx_vec3 r = mkfx(-1.25, 0.75, 1.5);
    fx_vec3 M = vrx_phys_moment(F, r);
    fx_vec3 c = fx_vec3_cross(r, F);
    CHK_NEAR_D(ref_from_fx(M.x), ref_from_fx(c.x), TOL_MOM,
               "M.x == cross(r,F).x");
    CHK_NEAR_D(ref_from_fx(M.y), -ref_from_fx(c.y), TOL_MOM,
               "M.y == -cross(r,F).y (yaw axis sign-flipped)");
    CHK_NEAR_D(ref_from_fx(M.z), ref_from_fx(c.z), TOL_MOM,
               "M.z == cross(r,F).z");
}

VRX_TEST(moment_signs_tank_rule_pitch_roll)
{
    /* Physical semantics (docs/coordinate_system.md + docs/physics.md):
     * left-handed frame, +X right, +Y up, +Z forward, yaw + = right turn,
     * pitch + = nose up, roll + = right side down. */
    fx_vec3 up3000 = mkfx(0.0, 0.0, 3000.0);   /* forward force */
    fx_vec3 right3000 = mkfx(3000.0, 0.0, 0.0);/* rightward force */

    /* Tank rule: thrust on the LEFT side yaws the car RIGHT (+yaw). */
    VRX_CHECK(vrx_phys_moment(up3000, mkfx(-0.5, 0.0, 0.0)).y > VRX_ZERO,
              "forward force left of CoM -> positive yaw moment (right turn)");
    VRX_CHECK(vrx_phys_moment(up3000, mkfx(0.5, 0.0, 0.0)).y < VRX_ZERO,
              "forward force right of CoM -> negative yaw moment (left turn)");
    VRX_CHECK(vrx_phys_moment(mkfx(0.0, 0.0, -3000.0), mkfx(0.5, 0.0, 0.0)).y
                  > VRX_ZERO,
              "rearward force right of CoM -> positive yaw moment");

    /* Forward force above/below the CoM pitches nose down/up. */
    VRX_CHECK(vrx_phys_moment(up3000, mkfx(0.0, 0.5, 0.0)).x < VRX_ZERO,
              "forward force above CoM -> negative pitch rate (nose down)");
    VRX_CHECK(vrx_phys_moment(up3000, mkfx(0.0, -0.5, 0.0)).x > VRX_ZERO,
              "forward force below CoM -> positive pitch rate (nose up)");

    /* Rightward force above the CoM rolls right-side-down; a rightward
     * force at the front yaws right (and pitches/rolls nothing). */
    VRX_CHECK(vrx_phys_moment(right3000, mkfx(0.0, 0.5, 0.0)).z > VRX_ZERO,
              "rightward force above CoM -> positive roll moment");
    VRX_CHECK(vrx_phys_moment(right3000, mkfx(0.0, 0.0, 1.0)).y > VRX_ZERO,
              "rightward force at front -> positive yaw moment");
    VRX_CHECK(vrx_phys_moment(right3000, mkfx(0.0, 0.0, 1.0)).x == VRX_ZERO
                  && vrx_phys_moment(right3000, mkfx(0.0, 0.0, 1.0)).z
                     == VRX_ZERO,
              "horizontal force at CoM height: no pitch/roll moment");
    VRX_CHECK(!vrx_fx32_saturated(), "sign cases never saturate");
}

/* ---- body -> world transform ---------------------------------------- */

VRX_TEST(body_to_world_matches_reference)
{
    static const double eulers[][3] = {
        { 0.0,     0.0,     0.0    },
        { 16384.0, 0.0,     0.0    },  /* quarter turn right */
        { 6554.0, -3277.0,  4588.0 },  /* arbitrary mixed orientation */
        { 49152.0, 16384.0, -16384.0 },
    };
    static const double vecs[][3] = {
        { 1.0, -0.25, 1.5 },
        { -1.25, 0.5, -1.0 },
        { 0.0, 0.0, 1.0 },
    };
    size_t i, j;
    for (i = 0; i < sizeof eulers / sizeof eulers[0]; i++) {
        fx_turn yaw = (fx_turn)(int)eulers[i][0];
        fx_turn pitch = (fx_turn)(int)eulers[i][1];
        fx_turn roll = (fx_turn)(int)eulers[i][2];
        for (j = 0; j < sizeof vecs / sizeof vecs[0]; j++) {
            fx_vec3 vb = mkfx(vecs[j][0], vecs[j][1], vecs[j][2]);
            fx_vec3 vw = vrx_phys_body_to_world(yaw, pitch, roll, vb);
            ref_mat3 R = ref_mat3_from_euler(eulers[i][0], eulers[i][1],
                                              eulers[i][2]);
            ref_vec3 vr = ref_mat3_xform(R, mkref(vb));
            CHK_NEAR_D(ref_from_fx(vw.x), vr.x, TOL_XFORM, "b2w x vs ref");
            CHK_NEAR_D(ref_from_fx(vw.y), vr.y, TOL_XFORM, "b2w y vs ref");
            CHK_NEAR_D(ref_from_fx(vw.z), vr.z, TOL_XFORM, "b2w z vs ref");
        }
    }
    /* Identity orientation maps the vector to itself. */
    {
        fx_vec3 vb = mkfx(0.75, -1.25, 1.5);
        fx_vec3 vw = vrx_phys_body_to_world(0, 0, 0, vb);
        VRX_CHECK(vw.x == vb.x && vw.y == vb.y && vw.z == vb.z,
                  "identity rotation is the identity map");
    }
    VRX_CHECK(!vrx_fx32_saturated(), "transform cases never saturate");
}

/* ---- rotation update (rad/s -> turn units) --------------------------- */

VRX_TEST(rotation_update_matches_reference)
{
    vrx_vehicle_state v;
    double dt_s = (double)VRX_SIM_DT / 65536.0;
    double want;

    memset(&v, 0, sizeof v);
    /* yaw <- omega_y: +2.5 rad/s for one tick. rotation[] is plain turn
     * units, so compare the raw count against the reference (ref_from_fx
     * would reinterpret it as a Q16.16 radian value). */
    v.angular_velocity[1] = ref_to_fx(2.5);
    vrx_phys_integrate_positions(&v, VRX_SIM_DT);
    want = ref_angle_delta_turns(2.5, dt_s);
    CHK_NEAR_D((double)v.rotation[0], want, TOL_DELTA,
               "yaw delta vs ref (positive omega)");

    /* pitch <- omega_x, negative omega: fx_turn wraps below zero. */
    memset(&v, 0, sizeof v);
    v.angular_velocity[0] = ref_to_fx(-1.25);
    vrx_phys_integrate_positions(&v, VRX_SIM_DT);
    want = ref_angle_delta_turns(-1.25, dt_s);
    CHK_NEAR_D((double)turn_signed(v.rotation[1]), want, TOL_DELTA,
               "pitch delta vs ref (negative omega, wrapped)");

    /* roll <- omega_z. */
    memset(&v, 0, sizeof v);
    v.angular_velocity[2] = ref_to_fx(0.375);
    vrx_phys_integrate_positions(&v, VRX_SIM_DT);
    want = ref_angle_delta_turns(0.375, dt_s);
    CHK_NEAR_D((double)v.rotation[2], want, TOL_DELTA,
               "roll delta vs ref");
    VRX_CHECK(!vrx_fx32_saturated(), "rotation deltas never saturate");
}

/* ---- off-centre force through the harness ---------------------------- */

VRX_TEST(offcentre_force_yaws_car)
{
    vrx_sim_state s;
    vrx_sim_input in;
    fx_vec3 force = mkfx(0.0, 0.0, 3000.0);   /* 3000 N forward, world */
    fx_vec3 off_left = mkfx(-0.8, 0.0, 0.0);  /* 0.8 m left of the CoM */
    fx_vec3 M;
    fx_turn pitch0;
    int i;

    /* Expected yaw moment at the start: identity orientation, so the world
     * offset equals the body offset and M.y = -Fz*rx = +2400 N*m. */
    M = vrx_phys_moment(force,
            vrx_phys_body_to_world(0, 0, 0, off_left));
    CHK_NEAR_D(ref_from_fx(M.y), 2400.0, TOL_MOM,
               "off-centre forward force left -> +2400 N*m yaw moment");
    VRX_CHECK(M.x == VRX_ZERO && M.z == VRX_ZERO,
              "XZ-plane offset + Z force: no pitch/roll moment");

    /* Run the harness: the car must yaw right (tank rule). Note the run is
     * limited to 60 ticks (~1 s, ~0.1 turns of yaw): the force is fixed in
     * the world but the offset is fixed in the body, so the lever arm
     * projection shrinks like cos(yaw) - a swinging-door effect. The moment
     * stays positive while |yaw| < 90 deg, which is all this test needs;
     * sustained cornering with a body-following force is the next test.
     * Beyond 90 deg the moment would (physically) reverse.
     *
     * S2c (measured 2026-12-13): with tyres acting, the aligning moment
     * balances the external one; wy settles on a ~0.02 rad/s plateau
     * instead of growing linearly, so the per-tick check is now a
     * direction check, not monotonicity. */
    vrx_sim_reset(&s);
    pitch0 = s.vehicle.rotation[1];
    vrx_sim_set_external_force(&s, force, off_left);
    zero_input(&in);
    vrx_fx32_clear_flag();
    for (i = 0; i < 60; i++) {
        fx_turn prev_rot = s.vehicle.rotation[0];
        vrx_sim_step(&s, &in);
        VRX_CHECK(s.vehicle.angular_velocity[1] > VRX_ZERO,
                  "yaw rate stays positive (S2c tyre moment balances)");
        VRX_CHECK(turn_diff(s.vehicle.rotation[0], prev_rot) > 0,
                  "yaw angle keeps increasing (turn units)");
        /* S2b/S2c residuals: the world-fixed +Z force produces no direct
         * lateral force, but the car rides on its (tilted, nose-down)
         * suspension equilibrium and the tyre axes rotate with the yaw.
         * Measured at 60 ticks (2026-12-13): v_x = 0.041 m/s (tyre axes
         * rotate with yaw; bound 0.05), |v_y| < 0.001 m/s,
         * |omega_x|,|omega_z| < 0.004 rad/s, |pitch - pitch0| = 0,
         * |roll| = 7 turn units. */
        VRX_CHECK(fx32_to_float(s.vehicle.velocity[0]) > -0.05f
                      && fx32_to_float(s.vehicle.velocity[0]) < 0.05f
                      && fx32_to_float(s.vehicle.velocity[1]) > -0.05f
                      && fx32_to_float(s.vehicle.velocity[1]) < 0.05f,
                  "velocity stays near world +Z (tiny suspension residuals)");
        VRX_CHECK(fx32_to_float(s.vehicle.position[0]) > -0.25f
                      && fx32_to_float(s.vehicle.position[0]) < 0.25f
                      && fx32_to_float(s.vehicle.position[1]) > 0.40f
                      && fx32_to_float(s.vehicle.position[1]) < 0.50f,
                  "path stays straight, ride height held");
        VRX_CHECK(fx32_to_float(s.vehicle.angular_velocity[0]) > -0.05f
                      && fx32_to_float(s.vehicle.angular_velocity[0]) < 0.05f
                      && fx32_to_float(s.vehicle.angular_velocity[2]) > -0.05f
                      && fx32_to_float(s.vehicle.angular_velocity[2]) < 0.05f,
                  "no sustained pitch/roll rate (residuals tiny)");
        /* Roll compared via turn_signed: the raw <= bound is wrong for
         * wrapped angles (key fact, S2b); S2c tyre forces leave roll at
         * -7 turn units (measured 2026-12-13). */
        VRX_CHECK(turn_diff(s.vehicle.rotation[1], pitch0) >= -5
                      && turn_diff(s.vehicle.rotation[1], pitch0) <= 5
                      && turn_signed(s.vehicle.rotation[2]) > -10
                      && turn_signed(s.vehicle.rotation[2]) < 10,
                  "pitch holds equilibrium, roll stays tiny");
    }
    /* S2c (measured 2026-12-13, C_alpha = 40 kN/rad placeholder): the tyre
     * aligning moment balances the ~2400 N*m external moment, so wy sits on
     * a plateau (~0.02 rad/s at 1 s) instead of the rigid-body ~1.16, and
     * the heading after 1 s is 187 turn units (not ~0.1 turns). Bands are
     * order-of-magnitude until S2c-0 retunes the tyre parameters - re-pin
     * them then. The speed check anchors the force magnitude (the
     * rigid-body value 3000/1200 = 2.5 m/s still holds; measured 2.39). */
    VRX_CHECK(fx32_to_float(s.vehicle.angular_velocity[1]) > 0.005f
                  && fx32_to_float(s.vehicle.angular_velocity[1]) < 0.1f,
              "yaw rate after 1 s: tyre-limited plateau (S2c)");
    VRX_CHECK(s.vehicle.rotation[0] > 50 && s.vehicle.rotation[0] < 600,
              "heading rotated right (S2c, order of magnitude)");
    VRX_CHECK(fx32_to_float(s.vehicle.velocity[2]) > 2.0f
                  && fx32_to_float(s.vehicle.velocity[2]) < 2.8f,
              "forward speed after 1 s ~ 2.5 m/s (3000 N / 1200 kg)");
    VRX_CHECK(!vrx_fx32_saturated(), "yaw scenario never saturates");

    /* Mirror case: offset right -> yaw rate negative, fx_turn wraps. */
    vrx_sim_reset(&s);
    vrx_sim_set_external_force(&s, force, mkfx(0.8, 0.0, 0.0));
    zero_input(&in);
    for (i = 0; i < 60; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(s.vehicle.angular_velocity[1] < VRX_ZERO,
              "mirror: yaw rate negative (left turn)");
    VRX_CHECK(s.vehicle.rotation[0] > 32768,
              "mirror: yaw angle wraps below zero in turn units");
    VRX_CHECK(!vrx_fx32_saturated(), "mirror scenario never saturates");
}

/* Cornering preview: the external force follows the body heading (as a
 * driven wheel would push), applied left of the CoM so the moment keeps
 * pushing the yaw the same way. The test driver recomputes the force
 * direction from the pre-update yaw each tick with engine fx32 trig -
 * deterministic, no doubles in the driven path.
 *
 * Known S2a artefact (docs/physics.md): with no lateral tyre force, the
 * velocity vector lags the spinning heading, so speed does not grow
 * monotonically. Smooth cornering arcs land with S2c. */
static void run_corner_scenario(vrx_sim_state *s, int ticks, int *total_yaw_turns)
{
    vrx_sim_input in;
    fx_vec3 off = mkfx(-0.8, 0.0, 0.4);
    int i;
    int yaw_turns = 0;

    vrx_sim_reset(s);
    zero_input(&in);
    for (i = 0; i < ticks; i++) {
        fx_vec3 F;
        fx_turn yaw = s->vehicle.rotation[0];
        F.x = fx32_mul(fx_sin(yaw), fx32_from_int(4000));
        F.y = VRX_ZERO;
        F.z = fx32_mul(fx_cos(yaw), fx32_from_int(4000));
        vrx_sim_set_external_force(s, F, off);
        {
            fx_turn prev = s->vehicle.rotation[0];
            vrx_sim_step(s, &in);
            yaw_turns += turn_diff(s->vehicle.rotation[0], prev);
        }
    }
    if (total_yaw_turns != NULL) {
        *total_yaw_turns = yaw_turns;
    }
}

VRX_TEST(offcentre_force_corners_car)
{
    vrx_sim_state a;
    vrx_sim_state b;
    int yaw_turns_a = 0;
    int yaw_turns_b = 0;
    float speed, om_y;

    vrx_fx32_clear_flag();
    run_corner_scenario(&a, 180, &yaw_turns_a);
    /* S2c (measured 2026-12-13): the tyre aligning moment limits the yaw
     * (cumulative 1841 turn units in 3 s; the rigid-body estimate was
     * > 1 full turn). Re-pin after S2c-0 retunes the tyre parameters. */
    VRX_CHECK(yaw_turns_a > 1000,
              "car corners: cumulative yaw substantial (S2c tyre-limited)");
    om_y = fx32_to_float(a.vehicle.angular_velocity[1]);
    VRX_CHECK(om_y > 0.05f && om_y < 0.5f,
              "yaw rate after 3 s: tyre-limited (measured 0.11 rad/s)");
    {
        fx_vec3 vel = { a.vehicle.velocity[0], a.vehicle.velocity[1],
                        a.vehicle.velocity[2] };
        speed = fx32_to_float(fx_vec3_len(vel));
    }
    VRX_CHECK(speed > 2.0f && speed < 12.0f,
              "speed stays sane (lags heading: no lateral force yet)");
    VRX_CHECK(fx32_to_float(a.vehicle.position[0]) > 0.5f,
              "path curves toward +X (right turn; measured 1.28 m, S2c)");
    VRX_CHECK(fx32_to_float(a.vehicle.position[2]) > 4.0f,
              "path advances along +Z");
    /* S2b/S2c: "pure yaw" means "no sustained pitch/roll RATE". The XZ-plane
     * offset produces no direct pitch/roll moment; the tilted suspension
     * equilibrium leaves tiny rate residuals, and cornering generates
     * sustained tyre lateral force -> a standing roll angle. Measured
     * 2026-12-13: |omega_x|, |omega_z| < 0.004 rad/s, pitch -51 turn units
     * (equilibrium ~-47), roll -84 turn units. Roll compared via
     * turn_signed (raw <= bounds are wrong for wrapped angles). */
    VRX_CHECK(fx32_to_float(a.vehicle.angular_velocity[0]) > -0.1f
                  && fx32_to_float(a.vehicle.angular_velocity[0]) < 0.1f
                  && fx32_to_float(a.vehicle.angular_velocity[2]) > -0.1f
                  && fx32_to_float(a.vehicle.angular_velocity[2]) < 0.1f
                  && turn_signed(a.vehicle.rotation[1]) > -200
                  && turn_signed(a.vehicle.rotation[1]) < 200
                  && turn_signed(a.vehicle.rotation[2]) > -150
                  && turn_signed(a.vehicle.rotation[2]) < 150,
              "pure yaw: pitch/roll rates tiny, roll from cornering force");
    VRX_CHECK(!vrx_fx32_saturated(), "cornering scenario never saturates");

    /* Determinism: identical scenario twice -> bit-identical state. */
    run_corner_scenario(&b, 180, &yaw_turns_b);
    VRX_CHECK(memcmp(&a, &b, sizeof a) == 0,
              "cornering runs are bit-identical");
    VRX_CHECK(yaw_turns_a == yaw_turns_b, "cumulative yaw matches");
}

/* ---- straight-line reproduction of S1c ------------------------------- */

VRX_TEST(straight_line_invariants_unchanged)
{
    vrx_sim_state s;
    vrx_sim_input in;
    fx32 h0;
    int i;

    /* No external force: the rigid-body integrator must still reproduce the
     * S1c straight-line Z motion, and yaw/roll must stay exactly zero (no
     * yaw moment, symmetric roll). S2b adds: gravity + suspension settle at
     * the equilibrium attitude (tiny vertical motion, ride height ~0.45 m),
     * and the ground-level thrust lever arm pitches the car as thrust falls
     * off with drag (bounded, tracks the thrust-moment equilibrium). */
    vrx_sim_reset(&s);
    h0 = s.vehicle.position[1];
    zero_input(&in);
    in.throttle = VRX_ONE;
    vrx_fx32_clear_flag();
    for (i = 0; i < 360; i++) {
        vrx_sim_step(&s, &in);
        VRX_CHECK(s.vehicle.velocity[0] == VRX_ZERO, "no lateral velocity");
        /* S2c (measured 2026-12-13): drive force now acts along the wheel
         * fwd axis; with pitch != 0 a small vertical component leaks
         * (Fx*sin(pitch), ~128 N peak). Measured |vy| peak 0.0134 m/s
         * around tick 13, decaying as pitch settles - bound widened from
         * the S2b 0.01 (horizontal ground-level thrust). */
        VRX_CHECK(fx32_to_float(s.vehicle.velocity[1]) > -0.02f
                      && fx32_to_float(s.vehicle.velocity[1]) < 0.02f,
                  "vertical motion tiny (S2c pitch-coupled thrust)");
        VRX_CHECK(s.vehicle.position[0] == VRX_ZERO, "no lateral position");
        VRX_CHECK(fx32_to_float(fx32_sub(s.vehicle.position[1], h0)) > -0.01f
                      && fx32_to_float(fx32_sub(s.vehicle.position[1], h0)) < 0.01f,
                  "ride height holds");
        VRX_CHECK(s.vehicle.angular_velocity[1] == VRX_ZERO
                      && s.vehicle.angular_velocity[2] == VRX_ZERO,
                  "no yaw/roll rate");
        VRX_CHECK(fx32_to_float(s.vehicle.angular_velocity[0]) > -0.5f
                      && fx32_to_float(s.vehicle.angular_velocity[0]) < 0.5f,
                  "pitch rate bounded (thrust lever arm)");
        VRX_CHECK(s.vehicle.rotation[0] == 0 && s.vehicle.rotation[2] == 0,
                  "no yaw/roll rotation");
        VRX_CHECK(turn_signed(s.vehicle.rotation[1]) > -200
                      && turn_signed(s.vehicle.rotation[1]) < 400,
                  "pitch tracks the thrust-moment equilibrium (bounded)");
    }
    /* S2d-1 re-pin (measured 2026-12-14, probe_s2d1): the drivetrain
     * replaces the S1c 8000 N placeholder - 6 s of full throttle reaches
     * 27.03 m/s / 89.8 m (torque curve + 5sp AT, D-S2d-2..4). */
    VRX_CHECK(fx32_to_float(s.vehicle.velocity[2]) > 25.0f
                  && fx32_to_float(s.vehicle.velocity[2]) < 30.0f,
              "6 s throttle speed ~27 m/s (S2d measured 27.03)");
    VRX_CHECK(fx32_to_float(s.vehicle.position[2]) > 80.0f
                  && fx32_to_float(s.vehicle.position[2]) < 100.0f,
              "6 s distance ~90 m (S2d measured 89.8)");
    VRX_CHECK(!vrx_fx32_saturated(), "straight-line run never saturates");
}

/* ---- range limits ----------------------------------------------------- */

VRX_TEST(near_range_limits_no_saturation)
{
    /* 16000 N at a 2.0 m lever -> 32000 N*m: inside the fx32 force/moment
     * range (+/-32767.99) and inside int64 for the Q32.32 products. If any
     * range assumption were wrong this would set the sticky flag (and trap
     * in a VRX_FP_CHECK_OVERFLOW build). */
    vrx_sim_state s;
    vrx_sim_input in;
    int i;

    vrx_sim_reset(&s);
    vrx_sim_set_external_force(&s, mkfx(0.0, 0.0, 16000.0),
                               mkfx(2.0, 0.0, 0.0));
    /* The initial moment is exactly -32000 N*m (int64-exact product, one
     * rounding): inside the fx32 range. A wrong range assumption would
     * saturate here. */
    {
        fx_vec3 M = vrx_phys_moment(mkfx(0.0, 0.0, 16000.0),
                                    vrx_phys_body_to_world(0, 0, 0,
                                        mkfx(2.0, 0.0, 0.0)));
        VRX_CHECK(ref_from_fx(M.y) == -32000.0,
                  "initial yaw moment exactly -32000 N*m");
    }
    zero_input(&in);
    vrx_fx32_clear_flag();
    /* 20 ticks: the body offset rotates away from the world-fixed force
     * (cos(yaw) lever shrinkage), so the run stays inside the first
     * quadrant where the moment keeps its sign. */
    for (i = 0; i < 20; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(!vrx_fx32_saturated(),
              "near-limit force/moment never saturates");
    /* S2c (measured 2026-12-13): the rigid-body estimate (~-4.9 rad/s,
     * alpha ~ -32000/2000 reduced by cos(yaw)) no longer holds - the tyre
     * aligning moment limits the yaw rate to -2.82 rad/s after 20 ticks.
     * Re-pin after S2c-0 retunes the tyre parameters. */
    VRX_CHECK(fx32_to_float(s.vehicle.angular_velocity[1]) > -4.5f
                  && fx32_to_float(s.vehicle.angular_velocity[1]) < -1.5f,
              "yaw rate after 0.33 s: tyre-limited (S2c, measured -2.82)");
    VRX_CHECK(fx32_to_float(s.vehicle.velocity[2]) > 3.5f
                  && fx32_to_float(s.vehicle.velocity[2]) < 5.5f,
              "speed ~4.4 m/s after 0.33 s (16000/1200 m/s^2)");
    VRX_CHECK(!vrx_fx32_saturated(), "still no saturation at the end");
}

VRX_TEST(reset_sets_inertias_and_clears_force)
{
    vrx_sim_state s;
    fx_vec3 F = mkfx(1000.0, 0.0, 0.0);
    fx_vec3 off = mkfx(1.0, 0.0, 0.0);

    vrx_sim_reset(&s);
    VRX_CHECK(s.vehicle.mass == VRX_SIM_MASS, "mass set by reset");
    VRX_CHECK(s.vehicle.yaw_inertia == VRX_PHYS_YAW_INERTIA_DEFAULT
                  && s.vehicle.pitch_inertia
                     == VRX_PHYS_PITCH_INERTIA_DEFAULT
                  && s.vehicle.roll_inertia
                     == VRX_PHYS_ROLL_INERTIA_DEFAULT,
              "diagonal inertias set to non-zero defaults");
    VRX_CHECK(s.vehicle.yaw_inertia != VRX_ZERO
                  && s.vehicle.pitch_inertia != VRX_ZERO
                  && s.vehicle.roll_inertia != VRX_ZERO,
              "inertias guaranteed non-zero (no division by zero)");
    VRX_CHECK(s.ext_force_world.x == VRX_ZERO
                  && s.ext_force_world.y == VRX_ZERO
                  && s.ext_force_world.z == VRX_ZERO,
              "reset clears the external force");

    vrx_sim_set_external_force(&s, F, off);
    VRX_CHECK(s.ext_force_world.x == F.x
                  && s.ext_offset_body.x == off.x,
              "setter stores force + offset");
    vrx_sim_reset(&s);
    VRX_CHECK(s.ext_force_world.x == VRX_ZERO
                  && s.ext_offset_body.x == VRX_ZERO,
              "reset clears a previously set force");
}

/* ---- S2c tyre low-speed blend (D-S2c-5) ------------------------------
 * Direct vrx_phys_tyre_solve coverage. The blend scales Fy by
 * min(1, |v_p| / V_LOW) before the friction circle; the reproduction
 * property (its absence produced the ~0.5 m/s 2-tick limit cycle, see
 * vrx_physics.h): at a fixed slip angle Fy is proportional to patch
 * speed inside the blend region and constant above V_LOW.
 *
 * Setup: identity attitude, zero omega, wheel 0 the only contact (the
 * others are airborne -> skipped), zero slip velocity (wheel_speed =
 * v_long, fx_req = 0) so fx = 0 exactly and the friction circle never
 * activates - the blend scaling is isolated. All cases share the slip
 * ratio v_lat/v_long = -0.1, so alpha is identical and only the blend
 * factor changes. Hand calc: alpha = atan2(-0.1, 1) = -0.099669 rad =
 * -1039.8 turn units; unblended Fy = 40000 N/rad * 0.099669 rad =
 * +3986.7 N (positive: opposes the leftward slip, D-S2c-3 sign). */

static double tyre_blend_case(double v_lat, double v_long,
                              int *alpha_tu, fx32 *fx_raw)
{
    vrx_vehicle_state v;
    vrx_wheel_contact contacts[VRX_PHYS_WHEEL_COUNT];
    vrx_wheel_tire tyres[VRX_PHYS_WHEEL_COUNT];
    fx32 steer[VRX_PHYS_WHEEL_COUNT];
    fx32 fx_req[VRX_PHYS_WHEEL_COUNT];
    fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    int i;

    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    v.velocity[0] = ref_to_fx(v_lat);     /* body +X = right */
    v.velocity[2] = ref_to_fx(v_long);    /* body +Z = fwd */
    v.wheel_speed[0] = ref_to_fx(v_long); /* zero slip velocity */
    memset(contacts, 0, sizeof contacts);
    contacts[0].in_contact = 1;
    contacts[0].load = ref_to_fx(5000.0);   /* friction budget 5 kN */
    contacts[0].r_contact = mkfx(-0.75, -0.20, 1.20); /* FL mount */
    for (i = 0; i < VRX_PHYS_WHEEL_COUNT; i++) {
        steer[i] = VRX_ZERO;
        fx_req[i] = VRX_ZERO;
    }

    vrx_fx32_clear_flag();
    vrx_phys_tyre_solve(&v, VRX_SIM_DT, VRX_PHYS_MU_DEFAULT, steer, fx_req,
                        contacts, tyres, &force, &moment);
    *alpha_tu = (int)tyres[0].alpha;
    *fx_raw = tyres[0].fx;
    /* Identity attitude + steer 0: the force lands on the body axes. */
    CHK_NEAR_D(ref_from_fx(force.x), ref_from_fx(tyres[0].fy), 1.0,
               "force accumulates along the wheel lat axis");
    CHK_NEAR_D(ref_from_fx(force.y), 0.0, 1.0,
               "identity attitude: no vertical tyre force");
    return ref_from_fx(tyres[0].fy);       /* newtons */
}

VRX_TEST(tyre_low_speed_blend_scales_fy)
{
    /* cases: (v_lat, v_long) -> |v_p| -> blend = min(1, |v_p| / 2) */
    int alpha_a = 0, alpha_a2 = 0, alpha_b = 0, alpha_c = 0;
    int fx_a = 0, fx_a2 = 0, fx_b = 0, fx_c = 0;
    double fy_a, fy_a2, fy_b, fy_c;

    fy_a2 = tyre_blend_case(-0.05, 0.5, &alpha_a2, &fx_a2); /* |vp| 0.5025 */
    fy_a  = tyre_blend_case(-0.1,  1.0, &alpha_a,  &fx_a);  /* |vp| 1.0050 */
    fy_b  = tyre_blend_case(-0.2,  2.0, &alpha_b,  &fx_b);  /* |vp| 2.0100 */
    fy_c  = tyre_blend_case(-0.5,  5.0, &alpha_c,  &fx_c);  /* |vp| 5.0250 */

    /* Blend region: Fy proportional to patch speed (same alpha). */
    CHK_NEAR_D(fy_a / fy_a2, 2.0, 0.06, "blend linear in |v_p| (0.5 -> 1 m/s)");
    /* Cap: |v_p| 2.01 vs 1.005 -> full force = 1/0.5025 = 1.990x case A. */
    CHK_NEAR_D(fy_b / fy_a, 1.990, 0.06, "blend caps at V_LOW = 2 m/s");
    /* Above V_LOW the blend is exactly 1: both cases get full Fy. */
    CHK_NEAR_D(fy_b, fy_c, 3.0, "blend == 1 above V_LOW (2 vs 5 m/s)");
    /* Sign per D-S2c-3: Fy opposes the (leftward, alpha < 0) slip. */
    VRX_CHECK(fy_a > 0.0 && fy_a2 > 0.0 && fy_b > 0.0 && fy_c > 0.0,
              "Fy positive against leftward slip (D-S2c-3 sign)");
    /* Slip angle sanity: atan2(-0.1, 1) = -1039.8 turn units (all cases
     * share the ratio, so all alphas agree within rounding). */
    CHK_NEAR_D(alpha_a, -1040, 6, "alpha = atan2(v_lat, |v_long|), turn units");
    VRX_CHECK(abs(alpha_b + 1040) <= 6 && abs(alpha_c + 1040) <= 6
                  && abs(alpha_a2 + 1040) <= 6,
              "same slip ratio -> same alpha across cases");
    /* Zero slip velocity -> zero longitudinal force; the blend does not
     * fabricate fx (the fx path is exercised via the friction circle). */
    VRX_CHECK(fx_a == VRX_ZERO && fx_a2 == VRX_ZERO && fx_b == VRX_ZERO
                  && fx_c == VRX_ZERO,
              "fx = 0 at zero slip velocity");
    /* Friction budget (5 kN) not reached: the blend is tested isolated. */
    VRX_CHECK(fabs(fy_b) < 5000.0, "forces stay below the friction budget");
    VRX_CHECK(!vrx_fx32_saturated(), "blend cases never saturate");
}

const vrx_test_case vrx_physics_tests[] = {
    { "moment_matches_reference", moment_matches_reference },
    { "moment_relation_to_cross_product", moment_relation_to_cross_product },
    { "moment_signs_tank_rule_pitch_roll", moment_signs_tank_rule_pitch_roll },
    { "body_to_world_matches_reference", body_to_world_matches_reference },
    { "rotation_update_matches_reference", rotation_update_matches_reference },
    { "offcentre_force_yaws_car", offcentre_force_yaws_car },
    { "offcentre_force_corners_car", offcentre_force_corners_car },
    { "straight_line_invariants_unchanged", straight_line_invariants_unchanged },
    { "near_range_limits_no_saturation", near_range_limits_no_saturation },
    { "reset_sets_inertias_and_clears_force",
      reset_sets_inertias_and_clears_force },
    { "tyre_low_speed_blend_scales_fy", tyre_low_speed_blend_scales_fy },
};

const int vrx_physics_count =
    (int)(sizeof vrx_physics_tests / sizeof vrx_physics_tests[0]);
