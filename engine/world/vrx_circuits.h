#ifndef VRX_WORLD_VRX_CIRCUITS_H
#define VRX_WORLD_VRX_CIRCUITS_H

/* The circuits the game can load, and loading one (S5-8, D-S5-24). One
 * circuit is loaded at a time (D-S3-16): loading generates the track
 * singleton and places its scenery. The race lines follow at the next
 * vrx_race_start. No heap, no I/O. */

#include <stdint.h>

#include "world/vrx_props.h"
#include "world/vrx_track.h"

typedef enum vrx_circuit_id {
    VRX_CIRCUIT_TEST = 0,     /* circuit v1, asphalt stadium (D-S3-23) */
    VRX_CIRCUIT_OFFROAD_8 = 1, /* off-road figure 8 (D-S5-23) */
    VRX_CIRCUIT_SIDEWINDER = 2, /* arena dirt track (D-SW-1) */
    VRX_CIRCUIT_MAPLE_VALLEY = 3, /* asphalt, with a bridge (D-ASP-1) */
    VRX_CIRCUIT_TRIAL_MOUNTAIN = 4, /* asphalt, gentle hills (D-ASP-1) */
    VRX_CIRCUIT_BIG_DUKES = 5, /* arena track with a level crossing (D-BD-1) */
    VRX_CIRCUIT_COUNT = 6
} vrx_circuit_id;

typedef struct vrx_circuit {
    const char *name;
    const vrx_track_cp *cps;
    const vrx_track_cp_ext *ext; /* NULL = none */
    uint16_t cp_count;
    int road_marks; /* VRX_ROAD_MARKS_*: 1 = asphalt lines, skid marks and
                     * patches (D-MARK-1), 2 = off-road ruts, bumps, kerbs
                     * and bridge (D-OFFM-1) */
    const vrx_track_feature *features; /* terrain (D-SW-2), NULL = none */
    uint16_t feature_count;
    const vrx_props *props; /* large scenery (D-SCN-1), NULL = none */
} vrx_circuit;

/* Circuit `id`, NULL outside 0..VRX_CIRCUIT_COUNT-1. */
const vrx_circuit *vrx_circuit_get(int id);

/* Generate circuit `id` (track + scenery). Returns the segment count, 0 for
 * an unknown id (the loaded circuit is then unchanged). */
uint16_t vrx_circuit_load(int id);

/* The same, raced the other way round when `reversed` is not 0 (D-REV-1):
 * the scenery stands where it does forwards. vrx_track_reversed says which
 * way the loaded one goes. */
uint16_t vrx_circuit_load_direction(int id, int reversed);

/* One number for a circuit and a direction, 0..VRX_COURSE_COUNT-1. */
#define VRX_COURSE_COUNT (2 * VRX_CIRCUIT_COUNT)
#define VRX_COURSE(id, reversed) ((id) + ((reversed) ? VRX_CIRCUIT_COUNT : 0))

/* Can car `car` (vrx_car_params number = car model id) race circuit `id`?
 * buggy-5 (D-BUG-5, owner 2026-12-21): Sidewinder (and Big Dukes) for the buggy only;
 * the buggy may race every circuit, the saloons the others. 0 for an
 * unknown circuit. */
int vrx_circuit_allows_car(int id, int car);

/* The first car from `car` on (wrapping over the `count` cars) that may
 * race circuit `id`; `car` itself when it may. */
int vrx_circuit_car_for(int id, int car, int count);

/* The cars of a race of `count` on circuit `id` (vrx_car_params numbers,
 * as vrx_race_start_cars takes them): cars[0] the player's, `car` or the
 * next one allowed (vrx_circuit_car_for over all models); the opponents
 * the saloons in turn after the player's, or all buggies on the buggy-only
 * circuits (buggy-6, D-BUG-6). Returns cars[0]. */
int vrx_circuit_race_cars(int id, int car, int count, uint8_t *cars);

#endif /* VRX_WORLD_VRX_CIRCUITS_H */
