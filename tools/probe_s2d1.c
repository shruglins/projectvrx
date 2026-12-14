/* Throwaway probe: S2d-1 re-pin measurements (straight-line bands, gear
 * trace, brake hold at rest, launch, 60 s asymptote). Delete after use;
 * findings go into test comments. Build:
 *   zig-cc -Iengine tools/probe_s2d1.c engine/core/*.c engine/math/*.c \
 *     engine/physics/*.c -o build/probe_s2d1.exe */
#include <stdio.h>
#include "core/vrx_sim.h"

static float f(fx32 x) { return fx32_to_float(x); }
static void zero_input(vrx_sim_input *in)
{
    in->throttle = VRX_ZERO; in->brake = VRX_ZERO; in->steering = VRX_ZERO;
}
static int gear_of(const vrx_sim_state *s) { return (int32_t)(s->vehicle.gear) >> 16; }
static int wheels_zero(const vrx_sim_state *s)
{
    int i;
    for (i = 0; i < 4; i++)
        if (s->vehicle.wheel_speed[i] != VRX_ZERO) return 0;
    return 1;
}

int main(void)
{
    vrx_sim_state s;
    vrx_sim_input in;
    int i;

    /* 1) straight line, full throttle, 360 ticks */
    float vy_max = 0.0f; int vy_tick = -1;
    vrx_sim_reset(&s);
    zero_input(&in);
    in.throttle = VRX_ONE;
    for (i = 0; i < 360; i++) {
        float vy;
        vrx_sim_step(&s, &in);
        vy = f(s.vehicle.velocity[1]); if (vy < 0) vy = -vy;
        if (vy > vy_max) { vy_max = vy; vy_tick = i; }
        if (i % 30 == 0)
            printf("SL tick %3d  v=%7.3f  z=%8.3f  gear=%d  rpm=%7.0f\n",
                   i, f(s.vehicle.velocity[2]), f(s.vehicle.position[2]),
                   gear_of(&s), f(s.vehicle.engine_rpm));
    }
    printf("SL end: v=%.4f m/s  z=%.3f m  vx=%.6f  px=%.6f  vy_peak=%.4f @%d"
           "  yaw=%.6f roll=%.6f  sat=%d\n",
           f(s.vehicle.velocity[2]), f(s.vehicle.position[2]),
           f(s.vehicle.velocity[0]), f(s.vehicle.position[0]),
           vy_max, vy_tick, f(s.vehicle.rotation[1]), f(s.vehicle.rotation[2]),
           (int)vrx_fx32_saturated());

    /* 2) gear trace + 60 s asymptote */
    vrx_sim_reset(&s);
    zero_input(&in);
    in.throttle = VRX_ONE;
    for (i = 0; i < 3600; i++) {
        int g0 = gear_of(&s);
        vrx_sim_step(&s, &in);
        if (gear_of(&s) != g0)
            printf("GEAR %d -> %d at tick %d  v=%.2f m/s  rpm=%.0f\n",
                   g0, gear_of(&s), i, f(s.vehicle.velocity[2]),
                   f(s.vehicle.engine_rpm));
    }
    printf("60 s asymptote: v=%.3f m/s  z=%.1f m  gear=%d  rpm=%.0f  sat=%d\n",
           f(s.vehicle.velocity[2]), f(s.vehicle.position[2]),
           gear_of(&s), f(s.vehicle.engine_rpm), (int)vrx_fx32_saturated());

    /* 3) brake-only hold at rest */
    vrx_sim_reset(&s);
    zero_input(&in);
    in.brake = VRX_ONE;
    {
        fx32 z0 = s.vehicle.position[2];
        for (i = 0; i < 120; i++) vrx_sim_step(&s, &in);
        printf("BRAKE-only hold: vz=%.9f  z=%s  wheels=%s  gear=%d\n",
               f(s.vehicle.velocity[2]),
               s.vehicle.position[2] == z0 ? "unchanged" : "MOVED",
               wheels_zero(&s) ? "zero" : "MOVING", gear_of(&s));
    }

    /* 4) throttle + brake at rest: brake must still win */
    vrx_sim_reset(&s);
    zero_input(&in);
    in.throttle = VRX_ONE; in.brake = VRX_ONE;
    {
        fx32 z0 = s.vehicle.position[2];
        for (i = 0; i < 120; i++) vrx_sim_step(&s, &in);
        printf("BRK+THR hold:    vz=%.9f  z=%s  gear=%d\n",
               f(s.vehicle.velocity[2]),
               s.vehicle.position[2] == z0 ? "unchanged" : "MOVED",
               gear_of(&s));
    }

    /* 5) launch from rest: first 4 s */
    vrx_sim_reset(&s);
    zero_input(&in);
    in.throttle = VRX_ONE;
    for (i = 0; i < 240; i++) {
        vrx_sim_step(&s, &in);
        if (i % 20 == 0)
            printf("LAUNCH tick %3d  v=%7.3f  gear=%d  rpm=%7.0f\n",
                   i, f(s.vehicle.velocity[2]), gear_of(&s),
                   f(s.vehicle.engine_rpm));
    }

    /* 6) rolling brake to standstill, then hold */
    vrx_sim_reset(&s);
    zero_input(&in);
    in.throttle = VRX_ONE;
    for (i = 0; i < 300; i++) vrx_sim_step(&s, &in);   /* ~5 m/s */
    {
        float v_pre = f(s.vehicle.velocity[2]);
        in.throttle = VRX_ZERO; in.brake = VRX_ONE;
        for (i = 0; i < 600; i++) vrx_sim_step(&s, &in);
        printf("ROLL-BRAKE: v_pre=%.3f  after 10 s: vz=%.9f  gear=%d  sat=%d\n",
               v_pre, f(s.vehicle.velocity[2]), gear_of(&s),
               (int)vrx_fx32_saturated());
    }
    return 0;
}