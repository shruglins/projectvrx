#include "test_harness.h"
#include "fp_ref.h"
#include "core/vrx_sim.h"
#include "physics/vrx_physics.h"

#include <math.h>
#include <string.h>

/* S2b wheel contact points + simplified suspension tests (spec 8.3;
 * docs/physics.md). Unit-level coverage of the vrx_phys_wheel_solve /
 * vrx_phys_suspension_* machinery against double references and hand
 * calculations; system-level coverage (ground tracking, weight transfer,
 * determinism through vrx_sim_step) is in the second section below.
 *
 * Tolerance budget (docs/fixed_point.md): the wheel solve rounds through
 * the body->world mount transform (<= 3 units, TOL_XFORM convention from
 * test_physics.c), one fx32_div for the raw length (<= 0.5), and the load
 * path keeps Q32.32 intermediates in int64 with a single fx32_from_q32
 * rounding - so the load error is dominated by SPRING_RATE * length_error:
 * 30000 N/m * 5 units (~7.6e-5 m) ~ 2.3 N, plus the damper term. Both
 * sides of the load check are newtons (ref_from_fx converts the engine
 * load to N, the reference is N), so TOL_LOAD = 200 N covers it with
 * ~200x margin (measured max engine-vs-ref error < 1 N over the random
 * 64-state loop). */

#define TOL_XFORM 3.0
#define TOL_LOAD  200.0   /* newtons (both sides of CHK_NEAR_D are N) */

#define CHK_NEAR_D(a, b, tol, msg) \
    VRX_CHECK(fabs((double)(a) - (double)(b)) <= (tol), msg)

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


/* ---- mount geometry -------------------------------------------------- */

VRX_TEST(wheel_mount_body_offsets)
{
    /* wheel 0 = front-left, 1 = front-right, 2 = rear-left, 3 = rear-right.
     * Hand calc: track half 0.75 m, front axle +1.2 m, rear axle -1.35 m,
     * mounts 0.2 m below the CoM. */
    static const double want[4][3] = {
        { -0.75, -0.20,  1.20 },   /* FL */
        {  0.75, -0.20,  1.20 },   /* FR */
        { -0.75, -0.20, -1.35 },   /* RL */
        {  0.75, -0.20, -1.35 },   /* RR */
    };
    int wheel;
    for (wheel = 0; wheel < 4; wheel++) {
        fx_vec3 m;
        ref_vec3 rm;
        vrx_phys_wheel_mount_body(wheel, &m);
        rm = ref_phys_wheel_mount_body(wheel);
        CHK_NEAR_D(ref_from_fx(m.x), want[wheel][0], 1e-4,
                   "mount x = +/- track half");
        CHK_NEAR_D(ref_from_fx(m.y), want[wheel][1], 1e-4,
                   "mount y = -0.20 m (below CoM)");
        CHK_NEAR_D(ref_from_fx(m.z), want[wheel][2], 1e-4,
                   "mount z = front/rear wheelbase");
        CHK_NEAR_D(rm.x, want[wheel][0], 1e-4, "ref mount x");
        CHK_NEAR_D(rm.y, want[wheel][1], 1e-4, "ref mount y");
        CHK_NEAR_D(rm.z, want[wheel][2], 1e-4, "ref mount z");
    }
    /* Left/right mirror and front/rear asymmetry (wb_front != wb_rear). */
    {
        fx_vec3 fl, fr, rl, rr;
        vrx_phys_wheel_mount_body(0, &fl);
        vrx_phys_wheel_mount_body(1, &fr);
        vrx_phys_wheel_mount_body(2, &rl);
        vrx_phys_wheel_mount_body(3, &rr);
        VRX_CHECK(fl.x == -fr.x && rl.x == -rr.x && fl.y == fr.y,
                  "left/right mounts mirrored about the XZ plane");
        VRX_CHECK(fl.z > 0 && rl.z < 0, "front mounts ahead, rear behind");
        VRX_CHECK(fl.z != -rl.z, "front/rear wheelbase asymmetric");
    }
}

/* ---- point velocity: reference + power consistency -------------------- */

VRX_TEST(point_velocity_matches_reference)
{
    /* The engine form is the velocity dual of vrx_phys_moment: for every
     * (F, omega, r), F . vp_rot == M . omega (power consistency). The
     * reference check pins the component signs; the power check pins the
     * physics. Both run from the same fx32 inputs, so only the engine's
     * single sum3 rounding separates them (<= 1 unit per component). */
    static const ref_vec3 cases[][3] = {
        { { 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0 } },
        { { 5.0, -2.0, 10.0 }, { 0.0, 0.0, 0.0 }, { 1.0, 2.0, 3.0 } },
        { { 0.0, 0.0, 0.0 }, { 1.0, -2.0, 0.5 }, { 0.75, -0.45, 1.2 } },
        { { 30.0, 1.0, 25.0 }, { 0.3, 2.5, -1.2 }, { -0.75, -0.2, 1.35 } },
    };
    fx_vec3 F;
    F.x = fx32_from_int(1000);
    F.y = fx32_from_int(-500);
    F.z = fx32_from_int(2500);
    int i;
    for (i = 0; i < 4; i++) {
        ref_vec3 v = cases[i][0], omega = cases[i][1], r = cases[i][2];
        fx_vec3 vp = vrx_phys_point_velocity(
            mkfx(v.x, v.y, v.z), mkfx(omega.x, omega.y, omega.z),
            mkfx(r.x, r.y, r.z));
        ref_vec3 want = ref_phys_point_velocity(v, omega, r);
        CHK_NEAR_D(ref_from_fx(vp.x), want.x, 1.0, "vp.x vs reference");
        CHK_NEAR_D(ref_from_fx(vp.y), want.y, 1.0, "vp.y vs reference");
        CHK_NEAR_D(ref_from_fx(vp.z), want.z, 1.0, "vp.z vs reference");

        /* Power consistency: F . (vp - v) == M . omega (N*m, double). */
        {
            ref_vec3 vp_rot = { want.x - v.x, want.y - v.y, want.z - v.z };
            ref_vec3 M = ref_phys_moment(mkref(F), r);
            double fd[3] = { ref_from_fx(F.x), ref_from_fx(F.y),
                             ref_from_fx(F.z) };
            double lhs = fd[0] * vp_rot.x + fd[1] * vp_rot.y
                       + fd[2] * vp_rot.z;
            double rhs = M.x * omega.x + M.y * omega.y + M.z * omega.z;
            VRX_CHECK(fabs(lhs - rhs) <= 0.5,
                      "power consistency F.vp_rot == M.omega");
        }
    }
}

/* ---- wheel solve on flat ground --------------------------------------- */

VRX_TEST(wheel_solve_flat_ground_identity)
{
    /* Identity orientation, zero velocity: hand-calculated cases.
     * mount_y_world = pos_y - 0.2; L = (0 - mount_y)/(-1) = mount_y;
     * load = 30000 * (0.35 - L), clamped to [0, 30000]. */
    vrx_vehicle_state v;
    fx_mat3 R = fx_mat3_identity();
    struct { double pos_y; double want_len; double want_load; int want_ic; }
    cases[] = {
        { 0.45, 0.25, 3000.0, 1 },   /* static ride height */
        { 0.55, 0.35,    0.0, 1 },   /* at free length: zero spring force */
        { 0.57, 0.37,    0.0, 1 },   /* past free length: clamped at zero */
        { 0.30, 0.10, 7500.0, 1 },   /* at bump stop: max travel load */
        { 0.25, 0.10, 7500.0, 1 },   /* below bump stop: length clamped */
        { 0.62, 0.40,    0.0, 0 },   /* beyond full droop: airborne */
        { 0.15, 0.10,    0.0, 0 },   /* mount below ground: no contact */
    };
    int i;
    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    for (i = 0; i < (int)(sizeof cases / sizeof cases[0]); i++) {
        vrx_wheel_contact c;
        v.position[1] = ref_to_fx(cases[i].pos_y);
        c = vrx_phys_wheel_solve(&v, R, 0, VRX_PHYS_GROUND_Y);
        VRX_CHECK(c.in_contact == cases[i].want_ic, "in_contact flag");
        CHK_NEAR_D(ref_from_fx(c.length), cases[i].want_len, 1.5,
                   "suspension length (travel-clamped)");
        CHK_NEAR_D(ref_from_fx(c.load), cases[i].want_load, 2.0,
                   "spring load (hand calc)");
        /* Contact point on the ground plane whenever in contact and the
         * raw length was within travel (the 0.25 case clamps below ground). */
        if (c.in_contact && cases[i].pos_y <= 0.55) {
            CHK_NEAR_D(ref_from_fx(c.r_contact.y), 0.0, 1.5,
                       "contact point on the ground plane");
        }
    }
    VRX_CHECK(!vrx_fx32_saturated(), "flat-ground solves never saturate");
}

VRX_TEST(wheel_solve_matches_reference)
{
    /* Deterministic pseudo-random states (LCG, documented seed) against
     * the double reference. Mild attitudes (|pitch|,|roll| <= ~22 deg) and
     * CoM heights 0.35..0.55 m keep the raw length inside ~(0.14, 0.38),
     * away from the travel limits, and down.y far from the -0.1 reach
     * cutoff, so the in_contact decision cannot flip on rounding. */
    uint32_t seed = 20261208u;
    vrx_vehicle_state v;
    fx_mat3 R;
    int i, wheel;
#define NEXT ((int)(seed = seed * 1664525u + 1013904223u, seed >> 8))
#define RANGE(lo, hi) \
    ((lo) + ((double)(NEXT % 16777216) / 16777216.0) * ((hi) - (lo)))

    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    for (i = 0; i < 64; i++) {
        ref_vec3 vel, omega;
        ref_wheel_contact want;
        vrx_wheel_contact c;
        v.position[1] = ref_to_fx(RANGE(0.42, 0.52));
        v.rotation[0] = (fx_turn)(NEXT % 65536);            /* yaw: any */
        v.rotation[1] = (fx_turn)(NEXT % 401 - 200);      /* pitch +-22 deg */
        v.rotation[2] = (fx_turn)(NEXT % 401 - 200);      /* roll  +-22 deg */
        vel.x = ref_from_fx(v.velocity[0] = ref_to_fx(RANGE(-10.0, 10.0)));
        vel.y = ref_from_fx(v.velocity[1] = ref_to_fx(RANGE(-5.0, 5.0)));
        vel.z = ref_from_fx(v.velocity[2] = ref_to_fx(RANGE(-10.0, 10.0)));
        omega.x = ref_from_fx(v.angular_velocity[0] = ref_to_fx(RANGE(-2.0, 2.0)));
        omega.y = ref_from_fx(v.angular_velocity[1] = ref_to_fx(RANGE(-2.0, 2.0)));
        omega.z = ref_from_fx(v.angular_velocity[2] = ref_to_fx(RANGE(-2.0, 2.0)));

        R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
        wheel = i & 3;
        c = vrx_phys_wheel_solve(&v, R, wheel, VRX_PHYS_GROUND_Y);
        /* fp_ref angles are double TURN units (1.0 = one full turn,
         * fp_ref.h); fx_turn counts 1/65536 turn per unit, so scale by
         * 1/65536 before the ref call (same convention as test_mat3.c).
         * Passing raw turn counts degenerates the ref rotation to ~identity
         * (cos(int*2pi) ~ 1) and the loads diverge by kN. */
        want = ref_wheel_solve(ref_from_fx(v.position[1]),
                               (double)(int)v.rotation[0] / 65536.0,
                               (double)(int)v.rotation[1] / 65536.0,
                               (double)(int)v.rotation[2] / 65536.0,
                               vel, omega, wheel,
                               ref_from_fx(VRX_PHYS_GROUND_Y));
        VRX_CHECK(c.in_contact == want.in_contact,
                  "in_contact agrees with reference");
        if (c.in_contact) {
            CHK_NEAR_D(ref_from_fx(c.length), want.length, 4.0,
                       "length vs reference");
            CHK_NEAR_D(ref_from_fx(c.load), want.load, TOL_LOAD,
                       "load vs reference");
            CHK_NEAR_D(ref_from_fx(c.r_contact.x), want.r_contact.x, TOL_XFORM,
                       "r_contact.x vs reference");
            CHK_NEAR_D(ref_from_fx(c.r_contact.y), want.r_contact.y, TOL_XFORM,
                       "r_contact.y vs reference");
            CHK_NEAR_D(ref_from_fx(c.r_contact.z), want.r_contact.z, TOL_XFORM,
                       "r_contact.z vs reference");
        }
    }
#undef NEXT
#undef RANGE
    VRX_CHECK(!vrx_fx32_saturated(), "reference-run solves never saturate");
}


/* ---- travel limits, reach cutoff, load clamps ------------------------- */

VRX_TEST(wheel_solve_travel_limits_and_clamps)
{
    vrx_vehicle_state v;
    fx_mat3 R = fx_mat3_identity();

    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;

    /* Reach cutoff: at roll 85 deg the down axis is only 5 deg from
     * horizontal (down.y = -cos(85 deg) ~ -0.087 > -0.1), so the suspension
     * can never reach the ground: no contact regardless of height. */
    v.position[1] = ref_to_fx(0.45);
    v.rotation[0] = 0;
    v.rotation[1] = 0;
    /* 85 deg in raw 16-bit turn units: (int)(85/360*65536) = 15473.
     * Do NOT route through ref_to_fx here - it multiplies by 65536 again,
     * which wraps the value to 50972 = -80 deg: down.y = -0.174 <= -0.1
     * passes the reach cutoff, the mount ends up below the ground plane and
     * the solve returns SUS_MIN instead of the intended no-contact SUS_MAX. */
    v.rotation[2] = (fx_turn)(int)(85.0 / 360.0 * 65536.0);
    R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
    {
        vrx_wheel_contact c = vrx_phys_wheel_solve(&v, R, 0,
                                                   VRX_PHYS_GROUND_Y);
        VRX_CHECK(c.in_contact == 0, "85 deg roll: axis cannot reach ground");
        VRX_CHECK(c.load == VRX_ZERO, "no contact: zero load");
        VRX_CHECK(c.length == VRX_PHYS_SUS_MAX, "no contact: full droop");
    }

    /* Damper clamp at LOAD_MAX: at ride height (spring 3000 N) with the
     * mount moving down at 20 m/s, comp_rate = +20 -> damper 54000 N;
     * total clamps to exactly LOAD_MAX (30000 N). */
    v.rotation[2] = 0;
    R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
    v.velocity[0] = VRX_ZERO;
    v.velocity[2] = VRX_ZERO;
    v.velocity[1] = ref_to_fx(-20.0);
    v.angular_velocity[0] = VRX_ZERO;
    v.angular_velocity[1] = VRX_ZERO;
    v.angular_velocity[2] = VRX_ZERO;
    {
        vrx_wheel_contact c = vrx_phys_wheel_solve(&v, R, 0,
                                                   VRX_PHYS_GROUND_Y);
        VRX_CHECK(c.in_contact == 1, "landing wheel in contact");
        VRX_CHECK(c.load == VRX_PHYS_LOAD_MAX,
                  "damper overshoot clamps to LOAD_MAX exactly");
    }

    /* Damper clamp at zero: mount moving up at 20 m/s, comp_rate = -20 ->
     * spring 3000 - damper 54000 < 0 -> clamps to zero (tyre cannot pull). */
    v.velocity[1] = ref_to_fx(20.0);
    {
        vrx_wheel_contact c = vrx_phys_wheel_solve(&v, R, 0,
                                                   VRX_PHYS_GROUND_Y);
        VRX_CHECK(c.load == VRX_ZERO, "damper rebound clamps load at zero");
    }

    /* Airborne with velocity: beyond full droop the wheel hangs at SUS_MAX
     * with zero load, whatever the velocity. */
    v.position[1] = ref_to_fx(0.70);
    v.velocity[1] = ref_to_fx(-5.0);
    {
        vrx_wheel_contact c = vrx_phys_wheel_solve(&v, R, 0,
                                                   VRX_PHYS_GROUND_Y);
        VRX_CHECK(c.in_contact == 0 && c.load == VRX_ZERO
                      && c.length == VRX_PHYS_SUS_MAX,
                  "airborne: full droop, zero load");
    }
    VRX_CHECK(!vrx_fx32_saturated(), "clamp tests never saturate");
}

/* ---- static equilibrium (lever rule) ----------------------------------- */

VRX_TEST(suspension_static_matches_reference)
{
    vrx_vehicle_state v;
    fx32 lengths[VRX_PHYS_WHEEL_COUNT];
    fx32 loads[VRX_PHYS_WHEEL_COUNT];
    double ref_loads[4], ref_lengths[4];
    int i;

    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;   /* 1200 kg */

    vrx_phys_suspension_static(&v, lengths, loads);
    ref_suspension_static(ref_from_fx(v.mass),
                          ref_from_fx(VRX_PHYS_GRAVITY),
                          ref_from_fx(VRX_PHYS_WB_FRONT),
                          ref_from_fx(VRX_PHYS_WB_REAR),
                          ref_from_fx(VRX_PHYS_SPRING_RATE),
                          ref_from_fx(VRX_PHYS_SUS_FREE),
                          ref_loads, ref_lengths);

    /* Hand calc: mg = 11772 N; front axle = mg*wb_rear/wb = 6231.6 N
     * (3115.8 N/wheel), rear axle = mg*wb_front/wb = 5540.4 N (2770.2).
     * Compression = load/k: front 0.1039 m, rear 0.0923 m. */
    for (i = 0; i < 4; i++) {
        double want_load = (i < 2) ? 3115.8 : 2770.2;
        CHK_NEAR_D(ref_from_fx(loads[i]), want_load, 2.0,
                   "static per-wheel load (hand calc)");
        CHK_NEAR_D(ref_from_fx(lengths[i]),
                   (i < 2) ? 0.35 - 3115.8 / 30000.0 : 0.35 - 2770.2 / 30000.0,
                   2e-4, "static suspension length (hand calc)");
        CHK_NEAR_D(ref_from_fx(loads[i]), ref_loads[i], 4.0,
                   "static load vs reference");
        CHK_NEAR_D(ref_from_fx(lengths[i]), ref_lengths[i], 4.0,
                   "static length vs reference");
        VRX_CHECK(lengths[i] >= VRX_PHYS_SUS_MIN
                      && lengths[i] <= VRX_PHYS_SUS_MAX,
                  "static length within travel limits");
    }
    /* Force balance: sum of the four loads == mg. */
    {
        fx32 sum = fx32_add(fx32_add(loads[0], loads[1]),
                            fx32_add(loads[2], loads[3]));
        fx32 mg = fx32_mul(v.mass, VRX_PHYS_GRAVITY);
        VRX_CHECK(fx32_sub(sum, mg) >= -2 && fx32_sub(sum, mg) <= 2,
                  "static loads sum to weight (within 2 units)");
    }
    /* Moment balance at identity orientation (the lever rule): the pitch
     * moment of the static loads about the CoM is ~zero, and roll is zero
     * by left/right symmetry. Hand calc: 2*3115.8*1.2 - 2*2770.2*1.35
     * = 7477.9 - 7478.5 ~ -0.6 N*m. */
    {
        fx_mat3 R = fx_mat3_identity();
        vrx_wheel_contact contacts[VRX_PHYS_WHEEL_COUNT];
        fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
        fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
        for (i = 0; i < 4; i++) {
            fx_vec3 mb;
            vrx_phys_wheel_mount_body(i, &mb);
            /* Identity orientation: the down axis is (0,-1,0), so the
             * contact sits directly below the mount at the static length. */
            contacts[i].r_contact.x = mb.x;
            contacts[i].r_contact.y = mb.y - lengths[i];
            contacts[i].r_contact.z = mb.z;
            contacts[i].length = lengths[i];
            contacts[i].load = loads[i];
            contacts[i].in_contact = 1;
        }
        vrx_phys_suspension_forces(R, contacts, &force, &moment);
        CHK_NEAR_D(ref_from_fx(moment.x), -0.6, 5.0,
                   "static pitch moment ~0 (lever rule)");
        VRX_CHECK(moment.y == VRX_ZERO && moment.z == VRX_ZERO,
                  "static yaw/roll moments exactly zero by symmetry");
        VRX_CHECK(!vrx_fx32_saturated(), "static force sum never saturates");
    }
}

/* ---- force accumulation ----------------------------------------------- */

VRX_TEST(suspension_forces_hand_calc)
{
    /* Two hand-built contact sets at identity orientation: front pair
     * 2000 N at z = +1.2, rear pair 3000 N at z = -1.35 (asymmetric load =
     * weight transfer preview). Call 1 keeps all four wheels in contact
     * (perfect left/right symmetry); call 2 then marks wheel 3 airborne
     * with a stale nonzero load, which the accumulator must ignore - that
     * breaks the symmetry and leaves a lone rear-left wheel. */
    fx_mat3 R = fx_mat3_identity();
    vrx_wheel_contact contacts[VRX_PHYS_WHEEL_COUNT];
    fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    double wb_f = ref_from_fx(VRX_PHYS_WB_FRONT);
    double wb_r = ref_from_fx(VRX_PHYS_WB_REAR);
    int i;

    for (i = 0; i < 4; i++) {
        fx_vec3 mb;
        vrx_phys_wheel_mount_body(i, &mb);
        contacts[i].r_contact.x = mb.x;
        contacts[i].r_contact.y = VRX_ZERO;
        contacts[i].r_contact.z = mb.z;
        contacts[i].length = VRX_PHYS_SUS_FREE;
        contacts[i].load = (i < 2) ? fx32_from_int(2000) : fx32_from_int(3000);
        contacts[i].in_contact = 1;
    }
    /* Call 1 - all four wheels in contact. */
    vrx_phys_suspension_forces(R, contacts, &force, &moment);

    VRX_CHECK(force.x == VRX_ZERO && force.z == VRX_ZERO,
              "no lateral/longitudinal suspension force at identity");
    CHK_NEAR_D(ref_from_fx(force.y),
               2000.0 + 2000.0 + 3000.0 + 3000.0, 1.0,
               "force.y = sum of in-contact loads (4 wheels)");
    CHK_NEAR_D(ref_from_fx(moment.x),
               2.0 * (2000.0 * wb_f - 3000.0 * wb_r), 0.5,
               "pitch moment = 2*(front*wb_f - rear*wb_r) (hand calc)");
    VRX_CHECK(moment.y == VRX_ZERO && moment.z == VRX_ZERO,
              "yaw/roll moments exactly zero (left/right symmetry, Fz=0)");
    VRX_CHECK(moment.x < VRX_ZERO,
              "aft-biased load -> nose-down pitch moment (weight transfer)");

    /* Call 2 - airborne extra: wheel 3 gets in_contact=0 but keeps a stale
     * load (the solver would never produce this; the accumulator must ignore
     * non-contact wheels regardless of load). Remaining: 2x2000 N front at
     * z = +1.2, one 3000 N rear-LEFT at z = -1.35. Hand calc: F.y = 7000;
     * M.x = 2*2000*wb_f - 3000*wb_r = +750 N*m (net NOSE-UP: the removed
     * rear-right wheel carried the nose-down half); M.y = 0; M.z =
     * -r.x*load = +0.75*3000 = +2250 N*m (the lone rear wheel sits off the
     * XZ centerline, so the roll moment is NOT zero by symmetry). */
    contacts[3].in_contact = 0;
    force.x = force.y = force.z = VRX_ZERO;
    moment.x = moment.y = moment.z = VRX_ZERO;
    vrx_phys_suspension_forces(R, contacts, &force, &moment);

    CHK_NEAR_D(ref_from_fx(force.y), 2000.0 + 2000.0 + 3000.0, 1.0,
               "airborne wheel contributes nothing (force.y = 7000 N)");
    CHK_NEAR_D(ref_from_fx(moment.x),
               2.0 * 2000.0 * wb_f - 3000.0 * wb_r, 0.5,
               "3-wheel pitch moment = +750 N*m (nose-up)");
    VRX_CHECK(moment.y == VRX_ZERO,
              "yaw moment still zero (no Fz, forces along +Y)");
    CHK_NEAR_D(ref_from_fx(moment.z), 0.75 * 3000.0, 0.5,
               "roll moment = +2250 N*m from the lone rear-left wheel");
    VRX_CHECK(moment.x > VRX_ZERO,
              "front-heavy 3-wheel set -> net nose-up pitch moment");
    VRX_CHECK(!vrx_fx32_saturated(), "hand-calc force sum never saturates");
}

VRX_TEST(suspension_forces_no_saturation_extreme)
{
    /* Extreme attitude and loads: the accumulator must stay within fx32
     * range (no sticky flag) and match the double reference. r_contact is
     * set directly in world frame, so the expected force/moment is computed
     * from the very same values (no solver, no matrix round-trip). Loads
     * are ~1.6x the quasi-static maximum yet keep |sum F| and |moment|
     * inside fx32 range; the point is to stress the accumulator well past
     * normal operation without tripping saturation. */
    vrx_wheel_contact contacts[4];
    fx_mat3 R = fx_mat3_from_euler((fx_turn)10923, (fx_turn)21845,
                                   (fx_turn)3277);
    /* fp_ref takes DOUBLE turn units (1.0 = one full turn), so the ref
     * angles must be scaled by 1/65536 like every other ref call; raw turn
     * counts degenerate Rr to ~identity. */
    ref_mat3 Rr = ref_mat3_from_euler(10923.0 / 65536.0, 21845.0 / 65536.0,
                                      3277.0 / 65536.0);
    ref_vec3 up = ref_mat3_xform(Rr, (ref_vec3){ 0.0, 1.0, 0.0 });
    fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    double ref_force[3] = { 0.0, 0.0, 0.0 };
    double ref_moment[3] = { 0.0, 0.0, 0.0 };
    static const double loads_d[4] = { 5000.0, 5000.0, 5000.0, 5000.0 };
    /* World-frame contact offsets (m): wide spread for large moment arms. */
    static const double rc_d[4][3] = {
        { -0.7, 0.0,  1.2 }, {  0.7, 0.0,  1.2 },
        { -0.7, 0.0, -1.2 }, {  0.7, 0.0, -1.2 },
    };
    int i, j;

    vrx_fx32_clear_flag();
    for (i = 0; i < 4; i++) {
        contacts[i].in_contact = 1;
        contacts[i].load = ref_to_fx(loads_d[i]);
        contacts[i].length = VRX_PHYS_SUS_FREE;
        for (j = 0; j < 3; j++) {
            double d = rc_d[i][j];
            fx32 q = ref_to_fx(d);
            if (j == 0) contacts[i].r_contact.x = q;
            else if (j == 1) contacts[i].r_contact.y = q;
            else contacts[i].r_contact.z = q;
        }
    }
    vrx_phys_suspension_forces(R, contacts, &force, &moment);

    /* Double reference from the identical (rounded) inputs. */
    for (i = 0; i < 4; i++) {
        ref_vec3 F, M, rc;
        double load = ref_from_fx(contacts[i].load);
        rc.x = ref_from_fx(contacts[i].r_contact.x);
        rc.y = ref_from_fx(contacts[i].r_contact.y);
        rc.z = ref_from_fx(contacts[i].r_contact.z);
        F.x = load * up.x; F.y = load * up.y; F.z = load * up.z;
        ref_force[0] += F.x; ref_force[1] += F.y; ref_force[2] += F.z;
        M = ref_phys_moment(F, rc);
        ref_moment[0] += M.x; ref_moment[1] += M.y; ref_moment[2] += M.z;
    }

    VRX_CHECK(!vrx_fx32_saturated(),
              "extreme-load accumulator never saturates");
    CHK_NEAR_D(ref_from_fx(force.x), ref_force[0], 5.0, "force.x vs ref");
    CHK_NEAR_D(ref_from_fx(force.y), ref_force[1], 5.0, "force.y vs ref");
    CHK_NEAR_D(ref_from_fx(force.z), ref_force[2], 5.0, "force.z vs ref");
    CHK_NEAR_D(ref_from_fx(moment.x), ref_moment[0], 8.0, "moment.x vs ref");
    CHK_NEAR_D(ref_from_fx(moment.y), ref_moment[1], 8.0, "moment.y vs ref");
    CHK_NEAR_D(ref_from_fx(moment.z), ref_moment[2], 8.0, "moment.z vs ref");

    /* Sanity: all four loads act along the SAME unit up axis, so the
     * accumulated force magnitude equals the sum of the loads regardless of
     * attitude. (At this extreme attitude - pitch 120 deg - up.y = -0.4755,
     * so the vertical component (9510 N) does NOT dominate and no "|up.y|
     * large" expectation is possible here; the roll/yaw moments still cancel
     * because sum(r_contact) = 0, which the ref moment checks above pin.) */
    {
        double fx_ = ref_from_fx(force.x), fy_ = ref_from_fx(force.y),
               fz_ = ref_from_fx(force.z);
        double fmag = sqrt(fx_ * fx_ + fy_ * fy_ + fz_ * fz_);
        CHK_NEAR_D(fmag, 5000.0 * 4.0, 5.0,
                   "force magnitude = sum of loads (unit up axis)");
    }
}

/* ---- S2b system level: the wiring (D-S2b-6/7/8) exercised through
 * vrx_sim_step the way the game will use it. The unit tests above verify
 * the machinery against references and hand calculations; these tests
 * verify the car as a whole: ground tracking at the static-equilibrium
 * ride height, axle weight transfer under throttle/brake, and
 * bit-identical determinism through mixed inputs. */

/* Solve all four wheels of a sim state against the ground plane. */
static void sys_solve_all(const vrx_sim_state *s,
                          vrx_wheel_contact out[VRX_PHYS_WHEEL_COUNT])
{
    vrx_phys_suspension_solve(&s->vehicle, VRX_PHYS_GROUND_Y, out);
}

/* Axle load sums in newtons (front = wheels 0/1, rear = wheels 2/3). */
static float sys_axle_loads_N(const vrx_wheel_contact wc[VRX_PHYS_WHEEL_COUNT],
                              float *front_out, float *rear_out)
{
    float f = 0.0f, r = 0.0f;
    int w;
    for (w = 0; w < 2; w++) f += fx32_to_float(wc[w].load);
    for (w = 2; w < 4; w++) r += fx32_to_float(wc[w].load);
    *front_out = f;
    *rear_out = r;
    return f + r;
}

VRX_TEST(system_ground_tracking)
{
    vrx_sim_state s;
    vrx_sim_input in;
    vrx_wheel_contact wc[VRX_PHYS_WHEEL_COUNT];
    fx32 h0;
    int i, w;

    vrx_sim_reset(&s);
    h0 = s.vehicle.position[1];
    VRX_CHECK(h0 > VRX_ZERO, "reset places the car above the ground");
    sys_solve_all(&s, wc);
    for (w = 0; w < VRX_PHYS_WHEEL_COUNT; w++)
        VRX_CHECK(wc[w].in_contact, "reset: all four wheels on the ground");

    /* 5 s idle: the equilibrium pose holds. The documented creep
     * (D-S2b-7) drifts the car forward; the ride height must not move. */
    in.throttle = VRX_ZERO;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 300; i++) {
        vrx_sim_step(&s, &in);
        sys_solve_all(&s, wc);
        for (w = 0; w < VRX_PHYS_WHEEL_COUNT; w++)
            VRX_CHECK(wc[w].in_contact, "idle: all four wheels on the ground");
        VRX_CHECK(fabs(fx32_to_float(fx32_sub(s.vehicle.position[1], h0)))
                      < 0.01f,
                  "idle: ride height holds at the static equilibrium");
    }

    /* 10 s full throttle: contact and height under sustained load
     * transfer and thrust-moment pitch (measured excursion < 3 mm). */
    in.throttle = VRX_ONE;
    for (i = 0; i < 600; i++) {
        vrx_sim_step(&s, &in);
        sys_solve_all(&s, wc);
        for (w = 0; w < VRX_PHYS_WHEEL_COUNT; w++)
            VRX_CHECK(wc[w].in_contact, "accel: all four wheels on the ground");
        VRX_CHECK(fabs(fx32_to_float(fx32_sub(s.vehicle.position[1], h0)))
                      < 0.01f,
                  "accel: ride height holds under load transfer");
    }

    VRX_CHECK(s.tick == 900, "ground-tracking run stepped every tick");
    VRX_CHECK(!vrx_fx32_saturated(), "ground tracking never saturated");
}

VRX_TEST(system_weight_transfer)
{
    vrx_sim_state s;
    vrx_sim_input in;
    vrx_wheel_contact wc[VRX_PHYS_WHEEL_COUNT];
    float front, rear, sum;
    float mg = fx32_to_float(fx32_mul(VRX_SIM_MASS, VRX_PHYS_GRAVITY));
    int i, w;

    /* Static: the lever-rule split (front-heavy by design, ~53/47). */
    vrx_sim_reset(&s);
    sys_solve_all(&s, wc);
    sum = sys_axle_loads_N(wc, &front, &rear);
    VRX_CHECK(front > rear, "static split is nose-heavy (front > rear)");
    VRX_CHECK(fabs(sum - mg) < 100.0f, "static loads sum to the vehicle weight");
    VRX_CHECK(fabs(front - 6232.0f) < 250.0f
                  && fabs(rear - 5540.0f) < 250.0f,
              "static split matches the lever rule (53/47 of weight)");

    /* 2 s full throttle: the thrust moment pitches the nose up and the
     * rear axle takes over the load (measured 4878 N front / 6896 N rear). */
    in.throttle = VRX_ONE;
    in.brake = VRX_ZERO;
    in.steering = VRX_ZERO;
    for (i = 0; i < 120; i++) vrx_sim_step(&s, &in);
    sys_solve_all(&s, wc);
    sum = sys_axle_loads_N(wc, &front, &rear);
    VRX_CHECK(rear > front, "throttle: load transfers rearward (crossover)");
    VRX_CHECK(fabs(sum - mg) < 300.0f,
              "throttle: axle sums still balance the weight");
    for (w = 0; w < VRX_PHYS_WHEEL_COUNT; w++)
        VRX_CHECK(wc[w].in_contact, "throttle: all four wheels on the ground");

    /* 2 s brake: the load slams back onto the nose (measured ~8400/~3400
     * N at 60 ticks; at 120 ticks the car is stopped or creeping). */
    in.throttle = VRX_ZERO;
    in.brake = VRX_ONE;
    for (i = 0; i < 120; i++) vrx_sim_step(&s, &in);
    sys_solve_all(&s, wc);
    sum = sys_axle_loads_N(wc, &front, &rear);
    VRX_CHECK(front > rear, "brake: load transfers forward");
    VRX_CHECK(fabs(sum - mg) < 400.0f,
              "brake: axle sums still balance the weight (creep ticks)");
    VRX_CHECK(!vrx_fx32_saturated(), "weight-transfer run never saturated");
}

VRX_TEST(system_determinism_mixed_inputs)
{
    vrx_sim_state a, b;
    vrx_sim_input in;
    static const fx32 thr[4] = { VRX_ONE, VRX_ZERO, VRX_ZERO, VRX_ONE };
    static const fx32 brk[4] = { VRX_ZERO, VRX_ZERO, VRX_ONE, VRX_ZERO };
    static const fx32 str[4] = { VRX_ZERO, VRX_ZERO, VRX_ZERO, 32768 };
    static const int len[4] = { 120, 60, 120, 120 };
    int phase, i, run;

    for (run = 0; run < 2; run++) {
        vrx_sim_reset(run == 0 ? &a : &b);
        for (phase = 0; phase < 4; phase++) {
            in.throttle = thr[phase];
            in.brake = brk[phase];
            in.steering = str[phase];
            for (i = 0; i < len[phase]; i++)
                vrx_sim_step(run == 0 ? &a : &b, &in);
        }
    }

    VRX_CHECK(a.tick == 420, "all four phases stepped");
    VRX_CHECK(memcmp(&a, &b, sizeof a) == 0,
              "mixed-input run is bit-identical across resets");
    VRX_CHECK(!vrx_fx32_saturated(), "mixed-input run never saturated");
}

/* ---- system-level tests (vrx_sim wiring) are added with the wiring ---- */

const vrx_test_case vrx_suspension_tests[] = {
    { "wheel_mount_body_offsets", wheel_mount_body_offsets },
    { "point_velocity_matches_reference", point_velocity_matches_reference },
    { "wheel_solve_flat_ground_identity", wheel_solve_flat_ground_identity },
    { "wheel_solve_matches_reference", wheel_solve_matches_reference },
    { "wheel_solve_travel_limits_and_clamps", wheel_solve_travel_limits_and_clamps },
    { "suspension_static_matches_reference", suspension_static_matches_reference },
    { "suspension_forces_hand_calc", suspension_forces_hand_calc },
    { "suspension_forces_no_saturation_extreme", suspension_forces_no_saturation_extreme },
    { "system_ground_tracking", system_ground_tracking },
    { "system_weight_transfer", system_weight_transfer },
    { "system_determinism_mixed_inputs", system_determinism_mixed_inputs },
};

const int vrx_suspension_count =
    (int)(sizeof vrx_suspension_tests / sizeof vrx_suspension_tests[0]);
