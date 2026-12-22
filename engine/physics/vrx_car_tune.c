/* Upgrades of one car (career mode, D-CRR-2). See vrx_car_tune.h. */

#include "physics/vrx_car_tune.h"

/* Per level, first balance: five levels give 12.5 % more top speed, 20 %
 * more acceleration, 15 % more grip. */
#define SPEED_STEP ((fx32)1638) /* 0.025 */
#define ACCEL_STEP ((fx32)2621) /* 0.04 */
#define GRIP_STEP  ((fx32)1966) /* 0.03 */

static int clamp_level(int level)
{
    return level < 0 ? 0 : level > VRX_TUNE_LEVELS ? VRX_TUNE_LEVELS : level;
}

void vrx_car_tune_levels(int speed, int accel, int grip, vrx_car_tune *out)
{
    out->speed = clamp_level(speed) * SPEED_STEP;
    out->accel = clamp_level(accel) * ACCEL_STEP;
    out->grip = clamp_level(grip) * GRIP_STEP;
}
