/* Career mode rules (D-CRR-1..3). See vrx_career.h. */

#include "career/vrx_career.h"

#include <string.h>

#include "physics/vrx_car_params.h"
#include "world/vrx_circuits.h"

/* ---- Balance: the numbers to tweak (D-CRR-1) ----------------------------
 * 18 wins are 180 points; every upgrade together costs 144. */
static const uint8_t g_place_points[VRX_CAREER_CARS] = { 10, 8, 6, 4, 3, 2 };
static const uint8_t g_level_cost[VRX_TUNE_LEVELS] = { 3, 5, 7, 9, 12 };
/* A repair costs a point for every started fifth of damage. */
#define REPAIR_COST_FULL 5
/* Levels (of 20) each rival would have after all 18 races; they come evenly
 * over the career. Rival 5 is also the fastest driver (vrx_race_start). */
static const uint8_t g_rival_levels[VRX_CAREER_CARS] = { 0, 11, 13, 16, 17,
                                                         20 };

/* Percent of the races in rain and in heavy rain (D-RAIN-6). */
#define RAIN_PERCENT  20
#define HEAVY_PERCENT 10

static const uint8_t g_circuits[VRX_CAREER_CATEGORIES][VRX_CAREER_CIRCUITS] = {
    { VRX_CIRCUIT_TEST, VRX_CIRCUIT_MAPLE_VALLEY,
      VRX_CIRCUIT_TRIAL_MOUNTAIN },
    { VRX_CIRCUIT_OFFROAD_8, VRX_CIRCUIT_SIDEWINDER, VRX_CIRCUIT_BIG_DUKES }
};

static const char *const g_driver[VRX_CAREER_CARS] = {
    "YOU", "MARLOW", "ISHII", "VARGA", "OKORO", "STAHL"
};

int vrx_career_allows_car(int category, int car)
{
    if (car < 0 || car >= VRX_CAR_PARAMS_COUNT) {
        return 0;
    }
    return (category == VRX_CAREER_OFFROAD) == (car == VRX_CAR_PARAMS_BUGGY);
}

void vrx_career_new(vrx_career *c, int category, int car, int damage_on)
{
    int i;

    memset(c, 0, sizeof *c);
    c->active = 1;
    c->category = category == VRX_CAREER_OFFROAD ? VRX_CAREER_OFFROAD
                                                 : VRX_CAREER_ASPHALT;
    if (!vrx_career_allows_car(c->category, car)) {
        car = c->category == VRX_CAREER_OFFROAD ? VRX_CAR_PARAMS_BUGGY : 0;
    }
    c->car = (uint8_t)car;
    c->damage_on = damage_on != 0;
    for (i = 0; i < VRX_CAREER_CARS; i++) {
        c->last_order[i] = (uint8_t)i;
    }
}

void vrx_career_set_weather_seed(vrx_career *c, uint32_t seed)
{
    c->weather_seed = seed;
}

int vrx_career_weather(const vrx_career *c, int race)
{
    /* Every bit of the seed and the race number moves the draw. */
    uint32_t h = c->weather_seed + (uint32_t)(race + 1) * 0x9E3779B9u;
    uint32_t draw;

    h = (h ^ h >> 16) * 0x85EBCA6Bu;
    h = (h ^ h >> 13) * 0xC2B2AE35u;
    draw = (h ^ h >> 16) % 100u;
    return draw < HEAVY_PERCENT                  ? VRX_WEATHER_HEAVY
           : draw < HEAVY_PERCENT + RAIN_PERCENT ? VRX_WEATHER_RAIN
                                                 : VRX_WEATHER_DRY;
}

int vrx_career_circuit(int category, int race)
{
    return g_circuits[category == VRX_CAREER_OFFROAD]
                     [race < 0 ? 0 : race % VRX_CAREER_CIRCUITS];
}

int vrx_career_reversed(int race)
{
    return race >= 0 && race / VRX_CAREER_CIRCUITS % VRX_CAREER_ROUNDS == 1;
}

int vrx_career_finished(const vrx_career *c)
{
    return c->races >= VRX_CAREER_RACES;
}

int vrx_career_place_points(int place)
{
    return place >= 1 && place <= VRX_CAREER_CARS ? g_place_points[place - 1]
                                                  : 0;
}

int vrx_career_upgrade_cost(const vrx_career *c, int area)
{
    if (area < 0 || area >= VRX_CAREER_AREAS ||
        c->level[area] >= VRX_TUNE_LEVELS) {
        return 0;
    }
    return g_level_cost[c->level[area]];
}

int vrx_career_upgrade(vrx_career *c, int area)
{
    int cost = vrx_career_upgrade_cost(c, area);

    if (cost == 0 || c->points < cost) {
        return 0;
    }
    c->points = (uint16_t)(c->points - cost);
    c->level[area]++;
    return 1;
}

int vrx_career_repair_cost(const vrx_career *c)
{
    if (!c->damage_on || c->damage <= 0) {
        return 0;
    }
    return (int)(((int64_t)c->damage * REPAIR_COST_FULL + VRX_ONE - 1) >> 16);
}

int vrx_career_repair(vrx_career *c)
{
    int cost = vrx_career_repair_cost(c);

    if (cost == 0 || c->points < cost) {
        return 0;
    }
    c->points = (uint16_t)(c->points - cost);
    c->damage = 0;
    return 1;
}

void vrx_career_rival_levels(int car, int races,
                             uint8_t level[VRX_CAREER_AREAS])
{
    int i, n;

    memset(level, 0, VRX_CAREER_AREAS);
    if (car < 1 || car >= VRX_CAREER_CARS) {
        return;
    }
    races = races < 0 ? 0 : races > VRX_CAREER_RACES ? VRX_CAREER_RACES
                                                     : races;
    n = races * g_rival_levels[car] / VRX_CAREER_RACES;
    /* In turn, each rival beginning with another area. */
    for (i = 0; i < n; i++) {
        level[(car + i) % VRX_CAREER_AREAS]++;
    }
}

void vrx_career_race_start(const vrx_career *c, vrx_race *race)
{
    uint8_t cars[VRX_RACE_MAX_CARS];
    vrx_car_tune tune;
    int i;

    cars[0] = c->car;
    for (i = 1; i < VRX_CAREER_CARS; i++) {
        /* Buggies off-road, the saloons in turn on asphalt. */
        cars[i] = (uint8_t)(c->category == VRX_CAREER_OFFROAD
                                ? VRX_CAR_PARAMS_BUGGY
                                : (c->car + i) % VRX_CAR_PARAMS_BUGGY);
    }
    vrx_race_start_cars(race, VRX_CAREER_CARS, VRX_CAREER_CARS - 1,
                        VRX_CAREER_LAPS, cars);
    vrx_car_tune_levels(c->level[VRX_CAREER_SPEED],
                        c->level[VRX_CAREER_ACCEL],
                        c->level[VRX_CAREER_GRIP],
                        c->level[VRX_CAREER_BRAKES], &tune);
    vrx_race_tune_car(race, 0, &tune);
    for (i = 1; i < VRX_CAREER_CARS; i++) {
        uint8_t level[VRX_CAREER_AREAS];

        vrx_career_rival_levels(i, c->races, level);
        vrx_car_tune_levels(level[VRX_CAREER_SPEED], level[VRX_CAREER_ACCEL],
                            level[VRX_CAREER_GRIP], level[VRX_CAREER_BRAKES],
                            &tune);
        vrx_race_tune_car(race, i, &tune);
    }
    vrx_race_set_damage(race, c->damage_on, c->damage);
}

void vrx_career_race_end(vrx_career *c, const vrx_race *race, int retired)
{
    uint8_t order[VRX_CAREER_CARS];
    int i, n = 0;

    if (!c->active || vrx_career_finished(c)) {
        return;
    }
    for (i = 0; i < VRX_CAREER_CARS; i++) {
        if (race->order[i] != 0 || !retired) {
            order[n++] = race->order[i];
        }
    }
    if (retired) {
        order[n] = 0;
    }
    if (c->races % VRX_CAREER_RACES_A_YEAR == 0) {
        memset(c->year_points, 0, sizeof c->year_points);
    }
    for (i = 0; i < VRX_CAREER_CARS; i++) {
        int car = order[i], points = g_place_points[i];

        c->last_order[i] = order[i];
        c->year_points[car] = (uint16_t)(c->year_points[car] + points);
        c->total_points[car] = (uint16_t)(c->total_points[car] + points);
        if (car == 0) {
            c->points = (uint16_t)(c->points + points);
        }
    }
    if (c->damage_on) {
        c->damage = vrx_race_damage(race);
    }
    c->races++;
    if (c->races % VRX_CAREER_RACES_A_YEAR == 0) {
        vrx_career_table(c->year_points, order);
        if (order[0] == 0) {
            c->titles |= (uint8_t)(1u << (c->races / VRX_CAREER_RACES_A_YEAR -
                                          1));
        }
    }
}

void vrx_career_table(const uint16_t points[VRX_CAREER_CARS],
                      uint8_t order[VRX_CAREER_CARS])
{
    int i, j;

    for (i = 0; i < VRX_CAREER_CARS; i++) { /* insertion sort, stable */
        for (j = i; j > 0 && points[order[j - 1]] < points[i]; j--) {
            order[j] = order[j - 1];
        }
        order[j] = (uint8_t)i;
    }
}

const char *vrx_career_driver(int car)
{
    return g_driver[car < 0 || car >= VRX_CAREER_CARS ? 0 : car];
}

/* ---- The save ----------------------------------------------------------
 * "VRXC", version, the fields one by one (16 and 32 bits big endian), zeros,
 * and an FNV-1a checksum in the last four bytes. Version 1 had no brakes:
 * one level byte less (D-CRR-9). Version 2 had no weather (D-RAIN-6). */

#define SAVE_VERSION 3
#define SAVE_AREAS_1 3 /* levels in a version 1 save */
#define SAVE_CHECK   (VRX_CAREER_SAVE_BYTES - 4)

static const uint8_t g_magic[4] = { 'V', 'R', 'X', 'C' };

static uint32_t checksum(const uint8_t *p)
{
    uint32_t h = 0x811C9DC5u;
    int i;

    for (i = 0; i < SAVE_CHECK; i++) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

static uint8_t *put16(uint8_t *p, unsigned x)
{
    p[0] = (uint8_t)(x >> 8);
    p[1] = (uint8_t)x;
    return p + 2;
}

static unsigned get16(const uint8_t *p)
{
    return (unsigned)p[0] << 8 | p[1];
}

void vrx_career_save(const vrx_career *c, uint8_t out[VRX_CAREER_SAVE_BYTES])
{
    uint8_t *p = out;
    uint32_t h;
    int i;

    memset(out, 0, VRX_CAREER_SAVE_BYTES);
    memcpy(p, g_magic, sizeof g_magic);
    p += sizeof g_magic;
    *p++ = SAVE_VERSION;
    *p++ = c->active;
    *p++ = c->category;
    *p++ = c->car;
    *p++ = c->damage_on;
    *p++ = c->races;
    for (i = 0; i < VRX_CAREER_AREAS; i++) {
        *p++ = c->level[i];
    }
    *p++ = c->titles;
    for (i = 0; i < VRX_CAREER_CARS; i++) {
        *p++ = c->last_order[i];
    }
    p = put16(p, c->points);
    for (i = 0; i < VRX_CAREER_CARS; i++) {
        p = put16(p, c->year_points[i]);
    }
    for (i = 0; i < VRX_CAREER_CARS; i++) {
        p = put16(p, c->total_points[i]);
    }
    p = put16(p, (uint32_t)c->damage >> 16);
    p = put16(p, (uint32_t)c->damage & 0xFFFFu);
    p = put16(p, c->weather_seed >> 16);
    (void)put16(p, c->weather_seed & 0xFFFFu);
    h = checksum(out);
    p = put16(out + SAVE_CHECK, h >> 16);
    (void)put16(p, h & 0xFFFFu);
}

int vrx_career_load(vrx_career *c, const uint8_t in[VRX_CAREER_SAVE_BYTES])
{
    const uint8_t *p = in + sizeof g_magic + 1;
    const uint8_t *check = in + SAVE_CHECK;
    vrx_career s;
    unsigned seen = 0;
    int version = in[sizeof g_magic];
    int areas = version == 1 ? SAVE_AREAS_1 : VRX_CAREER_AREAS;
    int i;

    if (memcmp(in, g_magic, sizeof g_magic) != 0 || version < 1 ||
        version > SAVE_VERSION ||
        checksum(in) != ((uint32_t)get16(check) << 16 | get16(check + 2))) {
        return 0;
    }
    memset(&s, 0, sizeof s);
    s.active = *p++;
    s.category = *p++;
    s.car = *p++;
    s.damage_on = *p++;
    s.races = *p++;
    for (i = 0; i < areas; i++) {
        s.level[i] = *p++;
        if (s.level[i] > VRX_TUNE_LEVELS) {
            return 0;
        }
    }
    s.titles = *p++;
    for (i = 0; i < VRX_CAREER_CARS; i++) {
        s.last_order[i] = *p++;
        if (s.last_order[i] >= VRX_CAREER_CARS) {
            return 0;
        }
        seen |= 1u << s.last_order[i];
    }
    s.points = (uint16_t)get16(p);
    p += 2;
    for (i = 0; i < VRX_CAREER_CARS; i++, p += 2) {
        s.year_points[i] = (uint16_t)get16(p);
    }
    for (i = 0; i < VRX_CAREER_CARS; i++, p += 2) {
        s.total_points[i] = (uint16_t)get16(p);
    }
    s.damage = (fx32)((uint32_t)get16(p) << 16 | get16(p + 2));
    p = version < 3 ? check : p + 4;
    s.weather_seed = (uint32_t)get16(p) << 16 | get16(p + 2);
    if (seen != (1u << VRX_CAREER_CARS) - 1u ||
        s.category >= VRX_CAREER_CATEGORIES || s.races > VRX_CAREER_RACES ||
        !vrx_career_allows_car(s.category, s.car) || s.damage < 0 ||
        s.damage > VRX_ONE) {
        return 0;
    }
    *c = s;
    return 1;
}
