
/* scratch probe: measure S2b wiring behaviour for test tolerances. DELETE AFTER USE. */
#include <stdio.h>
#include <math.h>
#include "core/vrx_sim.h"
#include "physics/vrx_physics.h"

static void zero_in(vrx_sim_input *in) { in->throttle = in->brake = in->steering = 0; }

static void solve_loads(vrx_sim_state *s, double loads[4], int contact[4])
{
    vrx_wheel_contact c[4];
    vrx_phys_suspension_solve(&s->vehicle, VRX_PHYS_GROUND_Y, c);
    for (int i = 0; i < 4; i++) {
        loads[i] = fx32_to_float(c[i].load);
        contact[i] = c[i].in_contact;
    }
}

int main(void)
{
    vrx_sim_state s, a;
    vrx_sim_input in;
    double loads[4];
    int contact[4];
    fx32 L[4]; fx32 LS[4];
    int i;

    /* 1. reset state */
    vrx_sim_reset(&s);
    { fx32 lds0[4]; vrx_phys_suspension_static(&s.vehicle, LS, lds0); }
    printf("RESET: h=%.6f pitch=%d turns (%.4f deg)\n",
           fx32_to_float(s.vehicle.position[1]),
           (int)s.vehicle.rotation[1],
           (double)(int)s.vehicle.rotation[1] / 65536.0 * 360.0);
    printf("RESET static lengths:");
    for (i = 0; i < 4; i++) printf(" %.6f", fx32_to_float(LS[i]));
    printf("\nRESET state  lengths:");
    for (i = 0; i < 4; i++) printf(" %.6f", fx32_to_float(s.vehicle.suspension_length[i]));
    printf("\nRESET static loads:");
    /* recompute properly */
    {
        fx32 lds[4];
        vrx_phys_suspension_static(&s.vehicle, L, lds);
        printf("\nRESET static loads:");
        for (i = 0; i < 4; i++) printf(" %.1f", fx32_to_float(lds[i]));
        solve_loads(&s, loads, contact);
        printf("\nRESET solved  loads:");
        for (i = 0; i < 4; i++) printf(" %.1f", loads[i]);
        printf("\nRESET contact: %d%d%d%d  sat=%d\n", contact[0], contact[1],
               contact[2], contact[3], vrx_fx32_saturated());
    }

    /* 2. idle 300 ticks */
    vrx_sim_reset(&s);
    zero_in(&in);
    {
        fx32 h0 = s.vehicle.position[1];
        int p0 = s.vehicle.rotation[1];
        float maxvy = 0, maxdy = 0; int maxdp = 0; int allc = 1;
        vrx_fx32_clear_flag();
        for (i = 0; i < 300; i++) {
            vrx_sim_step(&s, &in);
            float vy = fabsf(fx32_to_float(s.vehicle.velocity[1]));
            float dy = fabsf(fx32_to_float(s.vehicle.position[1] - h0));
            int dp = (int)((unsigned)(s.vehicle.rotation[1] - (fx_turn)p0));
            if ((int)dp > 32768) dp -= 65536;
            if (vy > maxvy) maxvy = vy;
            if (dy > maxdy) maxdy = dy;
            if (abs(dp) > maxdp) maxdp = abs(dp);
            if (i % 30 == 29) {
                solve_loads(&s, loads, contact);
                for (int w = 0; w < 4; w++) if (!contact[w]) allc = 0;
            }
        }
        printf("IDLE 300t: max|vy|=%.6f max|dy|=%.6f max|dpitch|=%d turns allcontact=%d sat=%d\n",
               maxvy, maxdy, maxdp, allc, vrx_fx32_saturated());
        printf("IDLE end: pos=(%.4f,%.4f,%.4f) vel=(%.5f,%.5f,%.5f) pitch=%d\n",
               fx32_to_float(s.vehicle.position[0]), fx32_to_float(s.vehicle.position[1]),
               fx32_to_float(s.vehicle.position[2]),
               fx32_to_float(s.vehicle.velocity[0]), fx32_to_float(s.vehicle.velocity[1]),
               fx32_to_float(s.vehicle.velocity[2]), (int)s.vehicle.rotation[1]);
        /* telemetry at rest */
        char buf[256];
        vrx_sim_reset(&a);
        for (i = 0; i < 60; i++) vrx_sim_step(&a, &in);
        vrx_sim_telemetry_format(&a, buf, sizeof buf);
        printf("IDLE telemetry: %s\n", buf);
    }

    /* 3. full throttle 120 ticks */
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE; in.brake = 0; in.steering = 0;
    {
        int p0 = s.vehicle.rotation[1];
        vrx_fx32_clear_flag();
        for (i = 0; i < 120; i++) vrx_sim_step(&s, &in);
        solve_loads(&s, loads, contact);
        printf("ACCEL 120t: vz=%.2f pitch delta=%d turns (end=%d) loads F=%.0f R=%.0f contact=%d%d%d%d sat=%d\n",
               fx32_to_float(s.vehicle.velocity[2]),
               (int)((unsigned)(s.vehicle.rotation[1] - (fx_turn)p0) > 32768 ?
                    (int)(s.vehicle.rotation[1] - (fx_turn)p0) - 65536 :
                    (int)(s.vehicle.rotation[1] - (fx_turn)p0)),
               (int)s.vehicle.rotation[1],
               (loads[0] + loads[1]) / 2, (loads[2] + loads[3]) / 2,
               contact[0], contact[1], contact[2], contact[3],
               vrx_fx32_saturated());
        printf("ACCEL: vy=%.5f wx=%.4f pos=(%.3f,%.3f,%.3f)\n",
               fx32_to_float(s.vehicle.velocity[1]), fx32_to_float(s.vehicle.angular_velocity[0]),
               fx32_to_float(s.vehicle.position[0]), fx32_to_float(s.vehicle.position[1]),
               fx32_to_float(s.vehicle.position[2]));
    }

    /* 4. brake from speed */
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE;
    for (i = 0; i < 120; i++) vrx_sim_step(&s, &in);
    {
        int p0 = s.vehicle.rotation[1];
        float v_before = fx32_to_float(s.vehicle.velocity[2]);
        in.throttle = 0; in.brake = VRX_ONE;
        for (i = 0; i < 60; i++) vrx_sim_step(&s, &in);
        solve_loads(&s, loads, contact);
        printf("BRAKE 60t: v %.2f -> %.2f pitch delta=%d loads F=%.0f R=%.0f sat=%d\n",
               v_before, fx32_to_float(s.vehicle.velocity[2]),
               (int)((unsigned)(s.vehicle.rotation[1] - (fx_turn)p0) > 32768 ?
                    (int)(s.vehicle.rotation[1] - (fx_turn)p0) - 65536 :
                    (int)(s.vehicle.rotation[1] - (fx_turn)p0)),
               (loads[0] + loads[1]) / 2, (loads[2] + loads[3]) / 2,
               vrx_fx32_saturated());
    }

    /* 5. straight-line 360 ticks (S1c reproduction bounds) */
    vrx_sim_reset(&s);
    in.throttle = VRX_ONE; in.brake = 0;
    vrx_fx32_clear_flag();
    for (i = 0; i < 360; i++) vrx_sim_step(&s, &in);
    printf("STRAIGHT 360t: vz=%.2f z=%.2f vy=%.5f pitch=%d sat=%d\n",
           fx32_to_float(s.vehicle.velocity[2]), fx32_to_float(s.vehicle.position[2]),
           fx32_to_float(s.vehicle.velocity[1]), (int)s.vehicle.rotation[1],
           vrx_fx32_saturated());

    /* 6. 60 s full throttle range test (sane_ranges_long_run) */
    vrx_sim_reset(&s);
    vrx_fx32_clear_flag();
    for (i = 0; i < 3600; i++) vrx_sim_step(&s, &in);
    solve_loads(&s, loads, contact);
    printf("LONG 3600t: vz=%.2f z=%.1f vy=%.5f wx=%.4f pitch=%d loads F=%.0f R=%.0f sat=%d\n",
           fx32_to_float(s.vehicle.velocity[2]), fx32_to_float(s.vehicle.position[2]),
           fx32_to_float(s.vehicle.velocity[1]), fx32_to_float(s.vehicle.angular_velocity[0]),
           (int)s.vehicle.rotation[1], (loads[0]+loads[1])/2, (loads[2]+loads[3])/2,
           vrx_fx32_saturated());

    /* 7. off-centre force (test_physics offcentre_force_yaws_car scenario):
     * 3000 N +Z at (-0.8, 0, 0), 60 ticks. */
    vrx_sim_reset(&s);
    zero_in(&in);
    {
        fx_vec3 F = { 0, 0, (fx32)(3000 * 65536) };
        fx_vec3 off = { (fx32)(-0.8 * 65536), 0, 0 };
        vrx_sim_set_external_force(&s, F, off);
        vrx_fx32_clear_flag();
        for (i = 0; i < 60; i++) vrx_sim_step(&s, &in);
        printf("OFFCENTRE 60t: vx=%.4f vy=%.4f vz=%.3f wx=%.4f wy=%.4f wz=%.4f\n",
               fx32_to_float(s.vehicle.velocity[0]), fx32_to_float(s.vehicle.velocity[1]),
               fx32_to_float(s.vehicle.velocity[2]), fx32_to_float(s.vehicle.angular_velocity[0]),
               fx32_to_float(s.vehicle.angular_velocity[1]), fx32_to_float(s.vehicle.angular_velocity[2]));
        printf("OFFCENTRE: px=%.4f py=%.4f pz=%.3f yaw=%d pitch=%d roll=%d sat=%d\n",
               fx32_to_float(s.vehicle.position[0]), fx32_to_float(s.vehicle.position[1]),
               fx32_to_float(s.vehicle.position[2]), (int)s.vehicle.rotation[0],
               (int)s.vehicle.rotation[1], (int)s.vehicle.rotation[2],
               vrx_fx32_saturated());
        /* max deviations over the run */
    }

    /* 8. near-range-limits scenario (16000 N at (2,0,0), 20 ticks) */
    vrx_sim_reset(&s);
    zero_in(&in);
    {
        fx_vec3 F = { 0, 0, (fx32)(16000 * 65536) };
        fx_vec3 off = { (fx32)(2.0 * 65536), 0, 0 };
        vrx_sim_set_external_force(&s, F, off);
        vrx_fx32_clear_flag();
        for (i = 0; i < 20; i++) vrx_sim_step(&s, &in);
        printf("NEARLIMIT 20t: wy=%.3f vz=%.3f sat=%d\n",
               fx32_to_float(s.vehicle.angular_velocity[1]),
               fx32_to_float(s.vehicle.velocity[2]), vrx_fx32_saturated());
    }
    /* SECTION 7: straight-line 360t accel - vertical trajectory detail */
    {
        vrx_sim_state s; vrx_sim_input in; int i;
        fx32 h0;
        vrx_sim_reset(&s); h0 = s.vehicle.position[1];
        in.throttle = VRX_ONE; in.brake = VRX_ZERO; in.steering = VRX_ZERO;
        for (i = 0; i < 360; i++) {
            vrx_sim_step(&s, &in);
            if (i % 20 == 0 || i == 359)
                printf("SL t=%3d vy=%9.5f dy_mm=%7.3f pitch=%6d\n", i + 1,
                       fx32_to_float(s.vehicle.velocity[1]),
                       fx32_to_float(fx32_sub(s.vehicle.position[1], h0)) * 1000.0,
                       (int)s.vehicle.rotation[1]);
        }
    }
    /* SECTION 8: 60 s full throttle - settled vertical offset? */
    {
        vrx_sim_state s2; vrx_sim_input in2; int i, w;
        vrx_wheel_contact wc[VRX_PHYS_WHEEL_COUNT];
        fx32 h0;
        double dy, lf = 0.0, lr = 0.0;
        vrx_sim_reset(&s2); h0 = s2.vehicle.position[1];
        in2.throttle = VRX_ONE; in2.brake = VRX_ZERO; in2.steering = VRX_ZERO;
        for (i = 0; i < 3600; i++) vrx_sim_step(&s2, &in2);
        vrx_phys_suspension_solve(&s2.vehicle, VRX_ZERO, wc);
        for (w = 0; w < 2; w++) lf += fx32_to_float(wc[w].load);
        for (w = 2; w < 4; w++) lr += fx32_to_float(wc[w].load);
        dy = fx32_to_float(fx32_sub(s2.vehicle.position[1], h0)) * 1000.0;
        printf("LONG60: dy_mm=%.2f pitch=%d vy=%.6f loads F=%.0f R=%.0f sat=%d\n",
               dy, (int)s2.vehicle.rotation[1],
               fx32_to_float(s2.vehicle.velocity[1]),
               lf, lr,
               vrx_fx32_saturated());
        printf("LONG60 lengths:");
        for (w = 0; w < 4; w++)
            printf(" L=%d.%03d load=%d N con=%d",
                   (int)(wc[w].length / 65536),
                   (int)((wc[w].length % 65536) * 1000 / 65536),
                   (int)(wc[w].load / 65536), wc[w].in_contact);
        printf("\n");
        printf("LONG60 state lengths:");
        for (w = 0; w < 4; w++) printf(" %d.%03d",
                   (int)(s2.vehicle.suspension_length[w] / 65536),
                   (int)((s2.vehicle.suspension_length[w] % 65536) * 1000 / 65536));
        printf("\n");
    }
    /* SECTION 9: idle detail + brake-after-stop detail */
    {
        vrx_sim_state s3; vrx_sim_input in3; int i;
        vrx_sim_reset(&s3);
        in3.throttle = VRX_ZERO; in3.brake = VRX_ZERO; in3.steering = VRX_ZERO;
        printf("IDLE detail:\n");
        for (i = 0; i < 300; i++) {
            vrx_sim_step(&s3, &in3);
            if (i % 60 == 59)
                printf("  t=%3d vz=%d vy=%d pitch=%d z=%d\n", i + 1,
                       s3.vehicle.velocity[2], s3.vehicle.velocity[1],
                       (int)s3.vehicle.rotation[1], s3.vehicle.position[2]);
        }
        vrx_sim_reset(&s3);
        in3.throttle = VRX_ONE;
        for (i = 0; i < 360; i++) vrx_sim_step(&s3, &in3);
        in3.throttle = VRX_ZERO; in3.brake = VRX_ONE;
        printf("BRAKE->stop detail:\n");
        for (i = 0; i < 360; i++) {
            fx32 prevv = s3.vehicle.velocity[2];
            vrx_sim_step(&s3, &in3);
            fx32 v = s3.vehicle.velocity[2];
            if (v > prevv && i < 300)
                printf("  t=%3d v UP: %d -> %d (pitch=%d)\n", i + 1,
                       (int)prevv, (int)v, (int)s3.vehicle.rotation[1]);
            if (i == 209 || i == 359)
                printf("  t=%3d v=%d z=%d pitch=%d\n", i + 1, (int)v,
                       s3.vehicle.position[2], (int)s3.vehicle.rotation[1]);
        }
    }
    return 0;
}
