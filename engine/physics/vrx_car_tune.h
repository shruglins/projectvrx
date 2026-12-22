#ifndef VRX_PHYSICS_VRX_CAR_TUNE_H
#define VRX_PHYSICS_VRX_CAR_TUNE_H

/* Upgrades of one car on top of its vrx_car_params (career mode, D-CRR-2):
 * how much more top speed, acceleration and tyre grip it has, as a fraction
 * (0 = as built, 0.10 = 10 % more). All zeros is the car as built, bit for
 * bit. fx32 only, no I/O. */

#include "math/fx32.h"

#define VRX_TUNE_LEVELS 5 /* levels to buy per area; 0 = as built */

typedef struct vrx_car_tune {
    fx32 speed; /* top speed */
    fx32 accel; /* acceleration, the top speed unchanged */
    fx32 grip;  /* tyre grip */
    fx32 brake; /* braking: brake force and the grip while braking, as the
                 * brakes as built already use all the tyres have (D-CRR-9) */
} vrx_car_tune;

/* The tune of a car with these levels, each clamped to
 * 0..VRX_TUNE_LEVELS. */
void vrx_car_tune_levels(int speed, int accel, int grip, int brake,
                         vrx_car_tune *out);

#endif /* VRX_PHYSICS_VRX_CAR_TUNE_H */
