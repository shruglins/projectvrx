/* Circuit table (S5-8, D-S5-24). See vrx_circuits.h. */

#include "world/vrx_circuits.h"

#include "core/vrx_slow_ram.h"
#include "physics/vrx_car_params.h"

#include <stddef.h>

#ifndef VRX_NO_PROPS /* tools/track_geom.c: the tables are made from it */
#include "world/props_maple_valley.h"
#include "world/props_test_circuit.h"
#include "world/props_trial_mountain.h"
#define PROPS(name) (&vrx_props_##name)
#else
#define PROPS(name) NULL
#endif
#include "world/track_big_dukes.h"
#include "world/track_circuit_v1.h"
#include "world/track_maple_valley.h"
#include "world/track_offroad_8.h"
#include "world/track_sidewinder.h"
#include "world/track_trial_mountain.h"
#include "world/vrx_scenery.h"

static const vrx_circuit g_circuits[VRX_CIRCUIT_COUNT] = {
    { "test circuit", vrx_track_circuit_v1, NULL,
      VRX_TRACK_CIRCUIT_V1_COUNT, 1, NULL, 0, PROPS(test_circuit) },
    { "off-road figure 8", vrx_track_offroad_8, vrx_track_offroad_8_ext,
      VRX_TRACK_OFFROAD_8_COUNT, 2, NULL, 0, NULL },
    { "sidewinder", vrx_track_sidewinder, vrx_track_sidewinder_ext,
      VRX_TRACK_SIDEWINDER_COUNT, 2, vrx_track_sidewinder_features,
      VRX_TRACK_SIDEWINDER_FEATURES, NULL },
    { "maple valley", vrx_track_maple_valley, vrx_track_maple_valley_ext,
      VRX_TRACK_MAPLE_VALLEY_COUNT, 1, NULL, 0, PROPS(maple_valley) },
    { "trial mountain", vrx_track_trial_mountain,
      vrx_track_trial_mountain_ext, VRX_TRACK_TRIAL_MOUNTAIN_COUNT, 1, NULL,
      0, PROPS(trial_mountain) },
    { "big dukes", vrx_track_big_dukes, vrx_track_big_dukes_ext,
      VRX_TRACK_BIG_DUKES_COUNT, 2, vrx_track_big_dukes_features,
      VRX_TRACK_BIG_DUKES_FEATURES, NULL },
};

const vrx_circuit *vrx_circuit_get(int id)
{
    if (id < 0 || id >= VRX_CIRCUIT_COUNT) {
        return NULL;
    }
    return &g_circuits[id];
}

uint16_t vrx_circuit_load(int id)
{
    return vrx_circuit_load_direction(id, 0);
}

VRX_SLOW_CODE uint16_t vrx_circuit_load_direction(int id, int reversed)
{
    const vrx_circuit *c = vrx_circuit_get(id);
    uint16_t n;

    if (c == NULL) {
        return 0;
    }
    n = reversed ? vrx_track_init_reversed(c->cps, c->ext, c->cp_count,
                                           c->features, c->feature_count)
                 : vrx_track_init_features(c->cps, c->ext, c->cp_count,
                                           c->features, c->feature_count);
    if (n != 0) {
        if (vrx_scenery_init() && c->props != NULL) {
            vrx_scenery_add_props(c->props);
        }
    }
    return n;
}

int vrx_circuit_allows_car(int id, int car)
{
    if (id < 0 || id >= VRX_CIRCUIT_COUNT) {
        return 0;
    }
    if (id == VRX_CIRCUIT_SIDEWINDER || id == VRX_CIRCUIT_BIG_DUKES) {
        return car == VRX_CAR_PARAMS_BUGGY;
    }
    return 1;
}

int vrx_circuit_car_for(int id, int car, int count)
{
    int k;

    for (k = 0; k < count; k++) {
        int c = (car + k) % count;

        if (vrx_circuit_allows_car(id, c)) {
            return c;
        }
    }
    return car;
}

int vrx_circuit_race_cars(int id, int car, int count, uint8_t *cars)
{
    int k, player = vrx_circuit_car_for(id, car, VRX_CAR_PARAMS_COUNT);

    for (k = 0; k < count; k++) {
        cars[k] = (uint8_t)(k == 0 ? player
                            : !vrx_circuit_allows_car(id, 0)
                                ? VRX_CAR_PARAMS_BUGGY
                                : (player + k) % VRX_CAR_PARAMS_BUGGY);
    }
    return player;
}
