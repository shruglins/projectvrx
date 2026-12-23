#ifndef VRX_CAREER_VRX_CAREER_H
#define VRX_CAREER_VRX_CAREER_H

/* Career mode (owner task 2026-12-22, D-CRR-1..): three years on the
 * asphalt or the off-road circuits, every circuit twice a year, the second
 * time reversed. Places give
 * points; points buy upgrades and repairs; the rivals upgrade as the career
 * goes on. Rules and state only: no heap, no I/O, integers and fx32. The
 * backends keep the save (vrx_career_save / vrx_career_load). */

#include <stdint.h>

#include "ai/vrx_race.h"
#include "math/fx32.h"
#include "physics/vrx_car_tune.h"
#include "world/vrx_weather.h"

#define VRX_CAREER_YEARS         3
#define VRX_CAREER_CIRCUITS      3 /* per category */
#define VRX_CAREER_ROUNDS        2 /* times each circuit a year */
#define VRX_CAREER_RACES_A_YEAR  (VRX_CAREER_CIRCUITS * VRX_CAREER_ROUNDS)
#define VRX_CAREER_RACES         (VRX_CAREER_YEARS * VRX_CAREER_RACES_A_YEAR)
#define VRX_CAREER_CARS          VRX_RACE_MAX_CARS /* 0 = the player */
#define VRX_CAREER_LAPS          VRX_RACE_LAPS_DEFAULT

typedef enum vrx_career_category {
    VRX_CAREER_ASPHALT = 0,
    VRX_CAREER_OFFROAD,
    VRX_CAREER_CATEGORIES
} vrx_career_category;

typedef enum vrx_career_area {
    VRX_CAREER_SPEED = 0,
    VRX_CAREER_ACCEL,
    VRX_CAREER_GRIP,
    VRX_CAREER_BRAKES, /* D-CRR-9 */
    VRX_CAREER_AREAS
} vrx_career_area;

typedef struct vrx_career {
    uint8_t active;    /* 0 = no career; the rest is then meaningless */
    uint8_t category;  /* vrx_career_category */
    uint8_t car;       /* the player's car (vrx_car_params number) */
    uint8_t damage_on; /* the car damage option */
    uint8_t races;     /* raced so far, 0..VRX_CAREER_RACES */
    uint8_t level[VRX_CAREER_AREAS]; /* 0..VRX_TUNE_LEVELS */
    uint8_t titles;    /* bit y = the player was champion of year y */
    uint8_t last_order[VRX_CAREER_CARS]; /* cars, winner first, last race */
    uint16_t points;   /* to spend */
    uint16_t year_points[VRX_CAREER_CARS];  /* this year's table; the year's
                          * final table stays until the next year's first
                          * race is raced */
    uint16_t total_points[VRX_CAREER_CARS]; /* whole career */
    fx32 damage;       /* 0..VRX_ONE */
    uint32_t weather_seed; /* the weather of every race (D-RAIN-6) */
} vrx_career;

/* A new career. A car the category does not allow becomes its first. */
void vrx_career_new(vrx_career *c, int category, int car, int damage_on);

/* The weather comes from this number, which is saved: a career loaded again
 * has the same. Any number; a new career starts with 0. */
void vrx_career_set_weather_seed(vrx_career *c, uint32_t seed);

/* The vrx_weather of race `race`: 70 % dry, 20 % rain, 10 % heavy rain. */
int vrx_career_weather(const vrx_career *c, int race);

/* Can `car` be picked for the category? Asphalt: the saloons; off-road: the
 * buggy. */
int vrx_career_allows_car(int category, int car);

/* Circuit (vrx_circuit_id) of race `race` (0..VRX_CAREER_RACES-1). */
int vrx_career_circuit(int category, int race);

/* Is race `race` the other way round (D-REV-3)? The second half of every
 * year: all circuits forwards, then all of them reversed. */
int vrx_career_reversed(int race);

int vrx_career_finished(const vrx_career *c);

/* Points for finishing in `place` (1..VRX_CAREER_CARS). */
int vrx_career_place_points(int place);

/* Price of the next level of `area`; 0 when it is at the top. */
int vrx_career_upgrade_cost(const vrx_career *c, int area);
/* 1 when bought. */
int vrx_career_upgrade(vrx_career *c, int area);

/* Price of a full repair; 0 with nothing to repair. */
int vrx_career_repair_cost(const vrx_career *c);
int vrx_career_repair(vrx_career *c);

/* Levels of rival `car` (1..VRX_CAREER_CARS-1) after `races` races. */
void vrx_career_rival_levels(int car, int races,
                             uint8_t level[VRX_CAREER_AREAS]);

/* The next race on the circuit (vrx_career_circuit) loaded in the race's
 * direction (vrx_career_reversed) and weather (vrx_career_weather): grid, cars,
 * everyone's upgrades and the player's damage. */
void vrx_career_race_start(const vrx_career *c, vrx_race *race);

/* Count the race: places from race->order, points for everyone, the
 * player's damage. `retired`: the player gave up and is last. */
void vrx_career_race_end(vrx_career *c, const vrx_race *race, int retired);

/* Table of `points` (year_points or total_points): car numbers, leader
 * first; ties go to the player, then to the lower number. */
void vrx_career_table(const uint16_t points[VRX_CAREER_CARS],
                      uint8_t order[VRX_CAREER_CARS]);

/* Name of a car's driver; "YOU" for car 0. */
const char *vrx_career_driver(int car);

/* The save: a fixed number of bytes, the same on every machine, with a
 * version and a checksum. A version 1 save, from before the brakes, loads
 * with none bought; one from before the rain (version 2) gets its weather
 * from its checksum. Load returns 0 and leaves *c alone when the bytes
 * are not a good save. */
#define VRX_CAREER_SAVE_BYTES 64
void vrx_career_save(const vrx_career *c, uint8_t out[VRX_CAREER_SAVE_BYTES]);
int vrx_career_load(vrx_career *c, const uint8_t in[VRX_CAREER_SAVE_BYTES]);

#endif /* VRX_CAREER_VRX_CAREER_H */
