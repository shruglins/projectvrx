#include <stdio.h>
#include <string.h>
#include "math/fx32.h"
#include "math/fx_vec3.h"
#include "math/fx_mat3.h"
#include "core/vrx_sim.h"
#include "physics/vrx_physics.h"
#include "fp_ref.h"

/* Scratch probe for the 4 failing S2b tests (debug_s2b.c). */

static void case_85deg_roll(void)
{
    vrx_vehicle_state v;
    fx_mat3 R;
    fx_vec3 mb, mount, down;
    fx32 dy, L_raw;
    vrx_wheel_contact c;

    printf("== A: wheel_solve_travel_limits_and_clamps, 85 deg roll ==\n");
    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    v.position[1] = ref_to_fx(0.45);
    v.rotation[0] = 0;
    v.rotation[1] = 0;
    v.rotation[2] = (fx_turn)(int)ref_to_fx(85.0 / 360.0 * 65536.0);
    printf("roll = %u turn units (%.4f deg)\n", (unsigned)v.rotation[2],
           (double)v.rotation[2] / 65536.0 * 360.0);
    R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
    vrx_phys_wheel_mount_body(0, &mb);
    mount = fx_mat3_xform(R, mb);
    down.x = VRX_ZERO; down.y = -VRX_ONE; down.z = VRX_ZERO;
    down = fx_mat3_xform(R, down);
    printf("mount_body = %d %d %d\n", mb.x, mb.y, mb.z);
    printf("mount      = %d %d %d\n", mount.x, mount.y, mount.z);
    printf("down       = %d %d %d\n", down.x, down.y, down.z);
    printf("down.y = %d  (cutoff -6554)  down_ok = %d\n", down.y,
           down.y <= -6554);
    dy = fx32_sub(VRX_PHYS_GROUND_Y, fx32_add(v.position[1], mount.y));
    L_raw = fx32_div(dy, down.y);
    printf("pos_y=%d dy=%d L_raw=%d (SUS_MAX=%d SUS_MIN=%d)\n",
           v.position[1], dy, L_raw, (int)VRX_PHYS_SUS_MAX,
           (int)VRX_PHYS_SUS_MIN);
    c = vrx_phys_wheel_solve(&v, R, 0, VRX_PHYS_GROUND_Y);
    printf("solve: in_contact=%d length=%d load=%d\n", c.in_contact,
           c.length, c.load);
    printf("check length==SUS_MAX: %s\n",
           c.length == VRX_PHYS_SUS_MAX ? "PASS" : "FAIL");
    printf("\n");
}

static void case_hand_calc(void)
{
    fx_mat3 R = fx_mat3_identity();
    vrx_wheel_contact contacts[VRX_PHYS_WHEEL_COUNT];
    fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    double wb_f = ref_from_fx(VRX_PHYS_WB_FRONT);
    double wb_r = ref_from_fx(VRX_PHYS_WB_REAR);
    int i;

    printf("== B: suspension_forces_hand_calc ==\n");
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
    contacts[3].in_contact = 0; /* as in the test */
    vrx_phys_suspension_forces(R, contacts, &force, &moment);
    printf("force  = %d %d %d  -> (%.4f %.4f %.4f) N\n",
           force.x, force.y, force.z, ref_from_fx(force.x),
           ref_from_fx(force.y), ref_from_fx(force.z));
    printf("moment = %d %d %d  -> (%.4f %.4f %.4f) N*m\n",
           moment.x, moment.y, moment.z, ref_from_fx(moment.x),
           ref_from_fx(moment.y), ref_from_fx(moment.z));
    printf("test expects moment.x ~= 2000*wb_f - 3000*wb_r = %.4f\n",
           2000.0 * wb_f - 3000.0 * wb_r);
    printf("4-wheel hand calc  2*2000*wb_f - 2*3000*wb_r = %.4f\n",
           2 * 2000.0 * wb_f - 2 * 3000.0 * wb_r);
    printf("3-wheel (w3 out)   2*2000*wb_f - 1*3000*wb_r = %.4f\n",
           2 * 2000.0 * wb_f - 1 * 3000.0 * wb_r);
    printf("roll moment from lone rear-left wheel: -3000*(-0.75) = %.4f\n",
           3000.0 * 0.75);
    printf("\n");
}

static void case_no_saturation(void)
{
    vrx_wheel_contact contacts[4];
    fx_mat3 R = fx_mat3_from_euler((fx_turn)10923, (fx_turn)21845,
                                   (fx_turn)3277);
    ref_mat3 Rr = ref_mat3_from_euler(10923.0, 21845.0, 3277.0);
    ref_vec3 up_ref = ref_mat3_xform(Rr, (ref_vec3){ 0.0, 1.0, 0.0 });
    fx_vec3 up_fx;
    fx_vec3 force = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    fx_vec3 moment = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    double ref_force[3] = { 0.0, 0.0, 0.0 };
    double ref_moment[3] = { 0.0, 0.0, 0.0 };
    static const double loads_d[4] = { 5000.0, 5000.0, 5000.0, 5000.0 };
    static const double rc_d[4][3] = {
        { -0.7, 0.0,  1.2 }, {  0.7, 0.0,  1.2 },
        { -0.7, 0.0, -1.2 }, {  0.7, 0.0, -1.2 },
    };
    int i, j;

    printf("== C: suspension_forces_no_saturation_extreme ==\n");
    up_fx.x = VRX_ZERO; up_fx.y = VRX_ONE; up_fx.z = VRX_ZERO;
    up_fx = fx_mat3_xform(R, up_fx);
    printf("R vs Rr element diffs (units):\n");
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            double d = ref_from_fx(R.m[i][j]) - Rr.m[i][j];
            if (d > 1.5 || d < -1.5)
                printf("  m[%d][%d]: fx=%d ref=%.6f diff=%.6f\n", i, j,
                       R.m[i][j], Rr.m[i][j], d);
        }
    }
    printf("up: fx = (%d %d %d) -> (%.6f %.6f %.6f)\n", up_fx.x, up_fx.y,
           up_fx.z, ref_from_fx(up_fx.x), ref_from_fx(up_fx.y),
           ref_from_fx(up_fx.z));
    printf("up: ref = (%.6f %.6f %.6f)\n", up_ref.x, up_ref.y, up_ref.z);
    printf("up diff (N per 5000 N load): x=%.6f y=%.6f z=%.6f\n",
           ref_from_fx(up_fx.x) - up_ref.x, ref_from_fx(up_fx.y) - up_ref.y,
           ref_from_fx(up_fx.z) - up_ref.z);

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
    for (i = 0; i < 4; i++) {
        ref_vec3 F, M, rc;
        double load = ref_from_fx(contacts[i].load);
        rc.x = ref_from_fx(contacts[i].r_contact.x);
        rc.y = ref_from_fx(contacts[i].r_contact.y);
        rc.z = ref_from_fx(contacts[i].r_contact.z);
        F.x = load * up_ref.x; F.y = load * up_ref.y; F.z = load * up_ref.z;
        ref_force[0] += F.x; ref_force[1] += F.y; ref_force[2] += F.z;
        M = ref_phys_moment(F, rc);
        ref_moment[0] += M.x; ref_moment[1] += M.y; ref_moment[2] += M.z;
    }
    printf("force fx = (%.4f %.4f %.4f)  ref = (%.4f %.4f %.4f)\n",
           ref_from_fx(force.x), ref_from_fx(force.y), ref_from_fx(force.z),
           ref_force[0], ref_force[1], ref_force[2]);
    printf("force diff  = (%.4f %.4f %.4f)  (tol 5.0)\n",
           ref_from_fx(force.x) - ref_force[0],
           ref_from_fx(force.y) - ref_force[1],
           ref_from_fx(force.z) - ref_force[2]);
    printf("moment fx = (%.4f %.4f %.4f)  ref = (%.4f %.4f %.4f)\n",
           ref_from_fx(moment.x), ref_from_fx(moment.y),
           ref_from_fx(moment.z), ref_moment[0], ref_moment[1], ref_moment[2]);
    printf("moment diff = (%.4f %.4f %.4f)  (tol 8.0)\n",
           ref_from_fx(moment.x) - ref_moment[0],
           ref_from_fx(moment.y) - ref_moment[1],
           ref_from_fx(moment.z) - ref_moment[2]);
    printf("saturated = %d\n", vrx_fx32_saturated());
    printf("\n");
}

static void case_matches_reference(void)
{
    uint32_t seed = 20261208u;
    vrx_vehicle_state v;
    fx_mat3 R;
    int i, wheel;
    int n_fail = 0, n_contact = 0;
    double worst = 0.0;
#define NEXT ((int)(seed = seed * 1664525u + 1013904223u, seed >> 8))
#define RANGE(lo, hi) \
    ((lo) + ((double)(NEXT % 16777216) / 16777216.0) * ((hi) - (lo)))

    printf("== D: wheel_solve_matches_reference ==\n");
    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    for (i = 0; i < 64; i++) {
        ref_vec3 vel, omega;
        ref_wheel_contact want;
        vrx_wheel_contact c;
        double load_err, len_err;
        v.position[1] = ref_to_fx(RANGE(0.42, 0.52));
        v.rotation[0] = (fx_turn)(NEXT % 65536);
        v.rotation[1] = (fx_turn)(NEXT % 401 - 200);
        v.rotation[2] = (fx_turn)(NEXT % 401 - 200);
        vel.x = ref_from_fx(v.velocity[0] = ref_to_fx(RANGE(-10.0, 10.0)));
        vel.y = ref_from_fx(v.velocity[1] = ref_to_fx(RANGE(-5.0, 5.0)));
        vel.z = ref_from_fx(v.velocity[2] = ref_to_fx(RANGE(-10.0, 10.0)));
        omega.x = ref_from_fx(v.angular_velocity[0] = ref_to_fx(RANGE(-2.0, 2.0)));
        omega.y = ref_from_fx(v.angular_velocity[1] = ref_to_fx(RANGE(-2.0, 2.0)));
        omega.z = ref_from_fx(v.angular_velocity[2] = ref_to_fx(RANGE(-2.0, 2.0)));

        R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
        wheel = i & 3;
        c = vrx_phys_wheel_solve(&v, R, wheel, VRX_PHYS_GROUND_Y);
        want = ref_wheel_solve(ref_from_fx(v.position[1]),
                               (double)(int)v.rotation[0],
                               (double)(int)v.rotation[1],
                               (double)(int)v.rotation[2],
                               vel, omega, wheel,
                               ref_from_fx(VRX_PHYS_GROUND_Y));
        if (c.in_contact != want.in_contact) {
            printf("  i=%d IN_CONTACT MISMATCH engine=%d ref=%d\n", i,
                   c.in_contact, want.in_contact);
            continue;
        }
        if (!c.in_contact) continue;
        n_contact++;
        len_err = ref_from_fx(c.length) - want.length;
        load_err = ref_from_fx(c.load) - want.load;
        if (load_err < 0) load_err = -load_err;
        if (load_err > worst) worst = load_err;
        if (load_err > 200.0) {
            n_fail++;
            if (n_fail <= 8)
                printf("  i=%d wheel=%d pos_y=%.4f pitch=%d roll=%d "
                       "len_err=%.6f load_err=%.4f N (ref load=%.2f)\n",
                       i, wheel, ref_from_fx(v.position[1]),
                       (int)v.rotation[1], (int)v.rotation[2], len_err,
                       load_err, want.load);
        }
    }
    printf("  in-contact iterations: %d, load fails (>200 N): %d, worst load err: %.4f N\n",
           n_contact, n_fail, worst);
#undef NEXT
#undef RANGE
    printf("\n");
}

int main(void)
{
    case_85deg_roll();
    case_hand_calc();
    case_no_saturation();
    case_matches_reference();
    return 0;
}
