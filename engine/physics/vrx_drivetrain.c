#include "physics/vrx_drivetrain.h"

/* S2d drivetrain (spec 8.4, D-S2d-1..D-S2d-6). Pure fx32 - no state,
 * no I/O, no double. Every function is total (inputs clamped where the
 * contract allows) so a mis-fed harness can never inject garbage.
 *
 * Axle split (D-S2d-3, the D-S2c-4 lever rule): front 0.529 / rear
 * 0.471, computed from the wheelbase geometry (single source of truth
 * with vrx_physics.h): front fraction = WB_REAR / (WB_FRONT + WB_REAR)
 * = 1.35 / 2.55. This cancels the yaw couple from the off-centre CoM
 * during straight-line acceleration (the car stays straight without
 * steering input). Open diff per axle: equal torque to both wheels of
 * an axle (D-S2d-3); the wheel-speed difference is already free in the
 * per-wheel wheel_speed state. No torque vectoring / LSD / centre diff. */

/* ---- Engine torque curve (D-S2d-2) ---------------------------------- */

fx32 vrx_drivetrain_torque(fx32 rpm, fx32 throttle)
{
    /* Curve points (rpm, N*m): (800, 150), (3500, 250), (5500, 250),
     * (6500, 170). Raw Q16.16 values (all < 2^31):
     *   800 rpm = 52428800    150 N*m = 9830400
     *   3500 rpm = 229376000  250 N*m = 16384000
     *   5500 rpm = 360448000  170 N*m = 11141120
     *   6500 rpm = 425984000
     * Piecewise linear, 3 segments; rpm clamped to [idle, redline]. */
    const fx32 r_idle  = VRX_DRIVETRAIN_IDLE_RPM;          /* 52428800 */
    const fx32 r_knee  = (fx32)229376000;                  /* 3500 rpm */
    const fx32 r_plate = (fx32)360448000;                  /* 5500 rpm */
    const fx32 r_red   = VRX_DRIVETRAIN_REDLINE_RPM;       /* 425984000 */
    const fx32 t_idle  = (fx32)9830400;                    /* 150 N*m */
    const fx32 t_peak  = (fx32)16384000;                   /* 250 N*m */
    const fx32 t_red   = (fx32)11141120;                   /* 170 N*m */
    fx32 t;

    if (throttle < VRX_ZERO) {
        throttle = VRX_ZERO;
    } else if (throttle > VRX_ONE) {
        throttle = VRX_ONE;
    }
    if (rpm <= r_idle) {
        return fx32_mul(t_idle, throttle);
    }
    if (rpm >= r_red) {
        return fx32_mul(t_red, throttle);
    }
    if (rpm <= r_knee) {
        /* Segment 800 -> 3500: 150 -> 250 N*m. One fx32_div with a
         * constant nonzero denominator (D-S2d-2); the fraction-of-
         * segment form is exact at both endpoints. */
        fx32 frac = fx32_div(fx32_sub(rpm, r_idle), fx32_sub(r_knee, r_idle));
        t = fx32_add(t_idle, fx32_mul(frac, fx32_sub(t_peak, t_idle)));
    } else if (rpm <= r_plate) {
        t = t_peak;                                        /* plateau */
    } else {
        /* Segment 5500 -> 6500: 250 -> 170 N*m. */
        fx32 frac = fx32_div(fx32_sub(rpm, r_plate), fx32_sub(r_red, r_plate));
        t = fx32_sub(t_peak, fx32_mul(frac, fx32_sub(t_peak, t_red)));
    }
    return fx32_mul(t, throttle);
}

/* ---- Gearbox (D-S2d-4) ---------------------------------------------- */

/* Total ratios (gear * final drive), stored pre-multiplied per car in
 * vrx_car_params (buggy-1). The saloon's are fx32-exact (D-S2d-4):
 * 3.0*3.5 = 10.5, 2.0*3.5 = 7.0, 1.5*3.5 = 5.25, 1.0*3.5 = 3.5,
 * 0.75*3.5 = 2.625. */
fx32 vrx_drivetrain_ratio_car(const vrx_car_params *p, int gear)
{
    if (gear < 1) {
        gear = 1;
    } else if (gear > VRX_DRIVETRAIN_GEARS) {
        gear = VRX_DRIVETRAIN_GEARS;
    }
    return p->ratio_total[gear - 1];
}

fx32 vrx_drivetrain_ratio(int gear)
{
    return vrx_drivetrain_ratio_car(vrx_car_params_get(0), gear);
}

/* rpm_per_mps = 60 / (2 pi r_w) (VRX_DRIVETRAIN_RPM_PER_MPS for the
 * saloon). Algebraically identical to the decision's
 * v_mean / r_w * ratio * 60 / (2 pi), but division-free and with the
 * division folded into the constant (D-S2d-2 division discipline).
 * Range check (D-S2d-4): v_mean = 30 m/s in 1st (ratio 10.5) gives
 * 10026 rpm (raw 657M < 2^31); reachable states stay <= ~7000 rpm. */
fx32 vrx_drivetrain_kinematic_rpm_car(const vrx_car_params *p, fx32 v_mean,
                                      fx32 ratio_total)
{
    fx32 rpm = fx32_mul(fx32_mul(v_mean, p->rpm_per_mps), ratio_total);
    if (rpm < VRX_DRIVETRAIN_IDLE_RPM) {
        return VRX_DRIVETRAIN_IDLE_RPM;
    }
    return rpm;
}

fx32 vrx_drivetrain_kinematic_rpm(fx32 v_mean, fx32 ratio_total)
{
    return vrx_drivetrain_kinematic_rpm_car(vrx_car_params_get(0), v_mean,
                                            ratio_total);
}

int vrx_drivetrain_shift(int gear, fx32 rpm)
{
    if (gear < 1) {
        gear = 1;
    } else if (gear > VRX_DRIVETRAIN_GEARS) {
        gear = VRX_DRIVETRAIN_GEARS;
    }
    /* At most one change per tick (D-S2d-4). Up at >= 5500, down at
     * <= 2000; every transition lands strictly inside (2000, 5500):
     * up-shifts land at 5500 * ratio_new/ratio_old (3667 / 4125 /
     * 3667 / 4125), down-shifts at 2000 * ratio_new/ratio_old (3000 /
     * 2667 / 3000 / 2667) - no hunting, no re-trigger. */
    if (rpm >= VRX_DRIVETRAIN_UPSHIFT_RPM && gear < VRX_DRIVETRAIN_GEARS) {
        return gear + 1;
    }
    if (rpm <= VRX_DRIVETRAIN_DOWNSHIFT_RPM && gear > 1) {
        return gear - 1;
    }
    return gear;
}

int vrx_drivetrain_shift_manual(const vrx_car_params *p, int gear, int step,
                                fx32 v_mean)
{
    if (gear < 1) { /* out of reverse */
        return 1;
    }
    if (step > 0 && gear < VRX_DRIVETRAIN_GEARS) {
        return gear + 1;
    }
    if (step < 0 && gear > 1 &&
        vrx_drivetrain_kinematic_rpm_car(
            p, v_mean, vrx_drivetrain_ratio_car(p, gear - 1)) <=
            VRX_DRIVETRAIN_REDLINE_RPM) {
        return gear - 1;
    }
    return gear;
}

/* ---- Wheel request assembly (D-S2d-1/3/5) ---------------------------- */

void vrx_drivetrain_wheel_requests_car(const vrx_car_params *p, fx32 rpm,
                                       fx32 throttle, fx32 brake,
                                       fx32 v_fwd, int gear, fx32 drive,
                                       fx32 out[VRX_PHYS_WHEEL_COUNT])
{
    /* Drive chain (D-S2d-1/3): torque -> wheel torque -> axle split ->
     * open diff (halve) -> force (fx_req = T_wheel / r_w). */
    fx32 torque = vrx_drivetrain_torque(rpm, throttle);
    /* torque scale (buggy-1): 1.0 for the saloon, skipped so its numbers
     * stay bit for bit */
    fx32 t_wheel = fx32_mul(p->torque_scale == VRX_ONE
                                ? torque : fx32_mul(torque, p->torque_scale),
                            vrx_drivetrain_ratio_car(p, gear)); /* N*m */
    /* upgrades and damage (D-CRR-2), 1.0 skipped the same way */
    fx32 t_drive = drive == VRX_ONE ? t_wheel : fx32_mul(t_wheel, drive);
    fx32 wb_sum = fx32_add(p->wb_front, p->wb_rear);
    fx32 split_f = fx32_div(p->wb_rear, wb_sum);   /* ~0.529 */
    fx32 split_r = fx32_div(p->wb_front, wb_sum);  /* ~0.471 */
    const fx32 half = fx32_from_int(2);
    const fx32 r_wf = p->wheel_radius[0], r_wr = p->wheel_radius[1];
    /* Open diff: each axle's share is split between its two wheels, so
     * the per-wheel request DIVIDES by half (D-S2d-3; the header's
     * ~2312/2063 N per-wheel peaks at the 8750 N total). First S2d-1
     * run had fx32_mul here instead - the doubled request tripped the
     * friction circle at launch (a = mu*g exactly) and doubled the
     * mid-range force; caught 2026-12-14 by the straight-line probe
     * before any band was pinned to it. */
    /* drive split (buggy-2, D-BUG-3): the load split for the saloon
     * (VRX_CAR_SPLIT_LEVER), else the car's own front share */
    fx32 drv_f = p->drive_front == VRX_CAR_SPLIT_LEVER ? split_f
                                                       : p->drive_front;
    fx32 drv_r = p->drive_front == VRX_CAR_SPLIT_LEVER
                     ? split_r : fx32_sub(VRX_ONE, p->drive_front);
    fx32 drive_f = fx32_div(fx32_div(fx32_mul(t_drive, drv_f), half), r_wf);
    fx32 drive_r = fx32_div(fx32_div(fx32_mul(t_drive, drv_r), half), r_wr);

    /* Brake (D-S2d-5): capability * brake input, same split, halved
     * per wheel, signed to oppose v_fwd (speed along the heading,
     * D-S3-32), zero inside the standstill epsilon (the static hold in vrx_sim_step takes over there). */
    fx32 brake_f = VRX_ZERO;
    fx32 brake_r = VRX_ZERO;
    if (v_fwd > VRX_DRIVETRAIN_V_EPS_BRAKE ||
        v_fwd < fx32_sub(VRX_ZERO, VRX_DRIVETRAIN_V_EPS_BRAKE)) {
        fx32 cap = fx32_mul(brake, p->brake_max);
        fx32 mag_f = fx32_div(fx32_mul(cap, split_f), half);
        fx32 mag_r = fx32_div(fx32_mul(cap, split_r), half);
        /* The request OPPOSES v_fwd: a negative fx_req brakes the wheel in
         * the backwards-Euler dynamics (the retired placeholder
         * subtracted the brake magnitude the same way). Sign flipped
         * 2026-12-14 during S2d-1 first-run diagnosis: the original
         * sgn = +1 for v_fwd > 0 accelerated the car under brake and
         * broke brake_monotonic_to_stop / system_weight_transfer. */
        fx32 sgn = (v_fwd > VRX_ZERO) ? fx32_sub(VRX_ZERO, VRX_ONE)
                                      : VRX_ONE;
        brake_f = fx32_mul(sgn, mag_f);
        brake_r = fx32_mul(sgn, mag_r);
    }

    /* Net request per wheel; the friction circle in tyre_solve caps
     * what the patch actually delivers (D-S2d-5). */
    out[0] = out[1] = fx32_add(drive_f, brake_f);
    out[2] = out[3] = fx32_add(drive_r, brake_r);
}
void vrx_drivetrain_wheel_requests(fx32 rpm, fx32 throttle, fx32 brake,
                                   fx32 v_fwd, int gear,
                                   fx32 out[VRX_PHYS_WHEEL_COUNT])
{
    vrx_drivetrain_wheel_requests_car(vrx_car_params_get(0), rpm, throttle,
                                      brake, v_fwd, gear, VRX_ONE, out);
}
