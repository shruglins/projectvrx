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
        VRX_PHYS_CORNER_STIFF,                                              \
        VRX_PHYS_SLIP_STIFF,                                                \
        { VRX_PHYS_WHEEL_RADIUS, VRX_PHYS_WHEEL_RADIUS },                   \
        { VRX_PHYS_WHEEL_INERTIA, VRX_PHYS_WHEEL_INERTIA },                 \
        VRX_DRIVETRAIN_RPM_PER_MPS,                                         \
        VRX_ONE,                                                            \
        { (fx32)688128, (fx32)458752, (fx32)344064, (fx32)229376,           \
          (fx32)172032 }, /* 10.5 7.0 5.25 3.5 2.625 (D-S2d-4) */           \
        VRX_SIM_DRAG_C,                                                     \
        VRX_DRIVETRAIN_BRAKE_MAX                                            \
    }

static const vrx_car_params g_cars[VRX_CAR_PARAMS_COUNT] = {
    VRX_SALOON_PARAMS, /* 0 Autobahn 3 */
    VRX_SALOON_PARAMS, /* 1 Henry F */
    VRX_SALOON_PARAMS  /* 2 Bird Roadster */
};

const vrx_car_params *vrx_car_params_get(int car)
{
    if (car < 0 || car >= VRX_CAR_PARAMS_COUNT) {
        car = 0;
    }
    return &g_cars[car];
}
