/* Per-car physics numbers (buggy-1, D-BUG-2). See vrx_car_params.h. */

#include "physics/vrx_car_params.h"

#include "core/vrx_sim.h"
#include "physics/vrx_drivetrain.h"
#include "physics/vrx_physics.h"

/* The saloon: the constants every car used before the table (D-CAR-1),
 * unchanged, so the three saloons drive bit for bit as before. */
#define VRX_SALOON_PARAMS                                                   \
    {                                                                       \
        VRX_SIM_MASS,                                                       \
        VRX_PHYS_YAW_INERTIA_DEFAULT,                                       \
        VRX_PHYS_PITCH_INERTIA_DEFAULT,                                     \
        VRX_PHYS_ROLL_INERTIA_DEFAULT,                                      \
        VRX_PHYS_TRACK_HALF,                                                \
        VRX_PHYS_WB_FRONT,                                                  \
        VRX_PHYS_WB_REAR,                                                   \
        VRX_PHYS_MOUNT_DROP,                                                \
        VRX_PHYS_CG_HEIGHT,                                                 \
        VRX_PHYS_SUS_FREE,                                                  \
        VRX_PHYS_SUS_MIN,                                                   \
        VRX_PHYS_SUS_MAX,                                                   \
        VRX_PHYS_SPRING_RATE,                                               \
        VRX_PHYS_DAMPING,                                                   \
        VRX_PHYS_DAMPING,         /* rebound = bump */                      \
        0, 0,                     /* no cushioned bump stop */              \
        VRX_PHYS_CORNER_STIFF,                                              \
        VRX_PHYS_SLIP_STIFF,                                                \
        { VRX_PHYS_WHEEL_RADIUS, VRX_PHYS_WHEEL_RADIUS },                   \
        { VRX_PHYS_WHEEL_INERTIA, VRX_PHYS_WHEEL_INERTIA },                 \
        VRX_DRIVETRAIN_RPM_PER_MPS,                                         \
        VRX_ONE,                                                            \
        VRX_CAR_SPLIT_LEVER,                                                \
        { (fx32)688128, (fx32)458752, (fx32)344064, (fx32)229376,           \
          (fx32)172032 }, /* 10.5 7.0 5.25 3.5 2.625 (D-S2d-4) */           \
        VRX_SIM_DRAG_C,                                                     \
        VRX_DRIVETRAIN_BRAKE_MAX,                                           \
        0,                        /* no landing assist */                   \
        (fx32)229376,             /* opponent: VRX_OPP_ACCEL 3.5 m/s^2 */   \
        (fx32)85197,              /* VRX_OPP_GRIP_MARGIN 1.3 */             \
        VRX_ONE,                  /* line speed as planned */               \
        0                         /* opponent glued to the ground */        \
    }

/* The buggy (buggy-2, D-BUG-3): first guess from the owner's brief, to be
 * tuned on his drives. A 1969 VW dune buggy: ~800 kg, wheelbase 2.0 m with
 * the engine behind the rear axle (CoM 0.90 m ahead of it), wide track for
 * its high CoM (0.50 m: 0.60 rolled it over on the probe laps), ~0.30 m
 * ground clearance, long soft suspension
 * (18 kN/m, ~0.27 m of travel each way from ride height), rebound damping
 * well above bump, a cushioned bump stop, bigger rear wheels, rear drive. */
#define FX(x) ((fx32)((x) * 65536.0 + ((x) >= 0 ? 0.5 : -0.5)))
#define VRX_BUGGY_PARAMS                                                    \
    {                                                                       \
        FX(800), FX(1300), FX(1000), FX(450),   /* kg, yaw pitch roll */     \
        FX(0.72),                              /* track 1.44 m */           \
        FX(1.10), FX(0.90),                    /* wheelbase 2.0 m */        \
        FX(0.0),                               /* mount at CoM height */    \
        FX(0.50),                              /* CoM height */             \
        FX(0.61), FX(0.24), FX(0.78),          /* free, min, max */         \
        FX(18000),                             /* N/m */                    \
        FX(1800), FX(4500),                    /* bump, rebound N s/m */    \
        FX(0.08), FX(32000),                   /* bump stop zone, rate */   \
        (fx32)188496,          /* 30000 N/rad as N per turn unit */         \
        FX(25000),                             /* N per m/s */              \
        { FX(0.30), FX(0.36) },                /* wheel radius f, r */      \
        { FX(1.0), FX(1.6) },                  /* wheel inertia f, r */     \
        FX(26.5258238),        /* 60 / (2 pi 0.36) rpm per m/s */           \
        FX(0.6),               /* torque: 150 N m peak */                   \
        0,                     /* rear drive */                             \
        { FX(12.6), FX(8.4), FX(6.3), FX(4.2), FX(3.15) },                  \
        FX(2.4),                                /* drag */                  \
        FX(9000),                               /* brake N */               \
        FX(1.0),                                /* landing assist */        \
        FX(4.0),                 /* opponent accel m/s^2 */                 \
        FX(1.3),                 /* steering grip / a_lat */                \
        FX(1.0),                 /* line speed scale */                     \
        VRX_ONE                  /* opponent flies off jumps */             \
    }

static const vrx_car_params g_cars[VRX_CAR_PARAMS_COUNT] = {
    VRX_SALOON_PARAMS, /* 0 Autobahn 3 */
    VRX_SALOON_PARAMS, /* 1 Henry F */
    VRX_SALOON_PARAMS, /* 2 Bird Roadster */
    VRX_BUGGY_PARAMS   /* 3 Buggy */
};

const vrx_car_params *vrx_car_params_get(int car)
{
    if (car < 0 || car >= VRX_CAR_PARAMS_COUNT) {
        car = 0;
    }
    return &g_cars[car];
}
