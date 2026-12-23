#include "test_harness.h"

#include <string.h>

#include "career/vrx_career.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_menu.h"
#include "graphics/vrx_palette.h"
#include "physics/vrx_car_params.h"
#include "world/vrx_circuits.h"

/* Career mode (suite 27, D-CRR-1..4): calendar, points, shop, rivals, the
 * save, and the screens. */

/* A race over in this order. */
static void finish(vrx_career *c, const char *order, fx32 damage)
{
    static vrx_race r;
    int i;

    memset(&r, 0, sizeof r);
    r.car_count = VRX_RACE_MAX_CARS;
    for (i = 0; i < VRX_RACE_MAX_CARS; i++) {
        r.order[i] = (uint8_t)(order[i] - '0');
    }
    vrx_race_set_damage(&r, c->damage_on, damage);
    vrx_career_race_end(c, &r, 0);
}

VRX_TEST(career_calendar)
{
    int cat, race, id;

    VRX_ASSERT(VRX_CAREER_RACES == 18);
    for (cat = 0; cat < VRX_CAREER_CATEGORIES; cat++) {
        int seen[VRX_CIRCUIT_COUNT] = { 0 };

        for (race = 0; race < VRX_CAREER_RACES_A_YEAR; race++) {
            id = vrx_career_circuit(cat, race);
            seen[id]++;
            VRX_ASSERT(vrx_circuit_get(id)->road_marks == cat + 1);
            VRX_ASSERT(vrx_circuit_allows_car(
                id, cat == VRX_CAREER_OFFROAD ? VRX_CAR_PARAMS_BUGGY : 0));
        }
        for (id = 0; id < VRX_CIRCUIT_COUNT; id++) {
            VRX_CHECK(seen[id] ==
                          (vrx_circuit_get(id)->road_marks == cat + 1 ? 2 : 0),
                      "every circuit of the category twice a year");
        }
    }
}

VRX_TEST(career_points_and_years)
{
    vrx_career c;
    static vrx_race r;
    int i;

    vrx_career_new(&c, VRX_CAREER_ASPHALT, VRX_CAR_PARAMS_BUGGY, 0);
    VRX_CHECK(c.car == 0, "no buggy on asphalt");
    finish(&c, "120345", 0);
    VRX_ASSERT(c.races == 1 && c.points == 6 && c.year_points[0] == 6 &&
               c.year_points[1] == 10 && c.year_points[5] == 2);
    memset(&r, 0, sizeof r);
    for (i = 0; i < 6; i++) {
        r.order[i] = (uint8_t)i;
    }
    vrx_career_race_end(&c, &r, 1);
    VRX_CHECK(c.points == 8 && c.last_order[5] == 0 && c.last_order[0] == 1,
              "retired: last, though leading");
    for (i = 2; i < 6; i++) {
        finish(&c, i % 2 ? "021345" : "012345", 0);
    }
    VRX_CHECK(c.titles == 1 && c.year_points[0] == 48 &&
                  c.year_points[1] == 48,
              "level with rival 1: champion; the table stays");
    finish(&c, "543210", 0);
    VRX_CHECK(c.year_points[0] == 2 && c.year_points[5] == 10 &&
                  c.total_points[0] == 50,
              "a new table in the second year");
    for (i = 7; i < 18; i++) {
        finish(&c, "543210", 0);
    }
    VRX_ASSERT(vrx_career_finished(&c) && c.titles == 1);
    finish(&c, "012345", 0);
    VRX_CHECK(c.races == 18, "nothing after the last race");
}

VRX_TEST(career_shop)
{
    vrx_career c;
    int area, i, all = 0;

    vrx_career_new(&c, VRX_CAREER_OFFROAD, 0, 1);
    VRX_ASSERT(c.car == VRX_CAR_PARAMS_BUGGY);
    VRX_CHECK(!vrx_career_upgrade(&c, VRX_CAREER_GRIP), "no points");
    c.points = 200;
    for (area = 0; area < VRX_CAREER_AREAS; area++) {
        for (i = 0; i < VRX_TUNE_LEVELS; i++) {
            all += vrx_career_upgrade_cost(&c, area);
            VRX_ASSERT(vrx_career_upgrade(&c, area));
        }
        VRX_ASSERT(vrx_career_upgrade_cost(&c, area) == 0 &&
                   !vrx_career_upgrade(&c, area));
    }
    VRX_CHECK(all == 144 && c.points == 56, "every upgrade, 144 points");

    VRX_ASSERT(vrx_career_repair_cost(&c) == 0 && !vrx_career_repair(&c));
    c.damage = VRX_ONE / 4;
    VRX_ASSERT(vrx_career_repair_cost(&c) == 2);
    c.points = 1;
    VRX_ASSERT(!vrx_career_repair(&c) && c.damage != 0);
    c.points = 5;
    VRX_ASSERT(vrx_career_repair(&c) && c.damage == 0 && c.points == 3);
    finish(&c, "012345", VRX_ONE / 2);
    VRX_CHECK(c.damage == VRX_ONE / 2, "damage stays after the race");
}

VRX_TEST(career_rivals_upgrade)
{
    int car, races, k;

    for (car = 1; car < VRX_CAREER_CARS; car++) {
        int before = 0;

        for (races = 0; races <= VRX_CAREER_RACES; races++) {
            uint8_t level[VRX_CAREER_AREAS];
            int n = 0;

            vrx_career_rival_levels(car, races, level);
            for (k = 0; k < VRX_CAREER_AREAS; k++) {
                VRX_ASSERT(level[k] <= VRX_TUNE_LEVELS);
                n += level[k];
            }
            VRX_ASSERT(n >= before && (races > 0 || n == 0));
            before = n;
        }
        VRX_CHECK(before >= 11, "well upgraded at the end");
    }
}

VRX_TEST(career_race_setup)
{
    static vrx_race r;
    vrx_career c;
    int i;

    vrx_career_new(&c, VRX_CAREER_OFFROAD, VRX_CAR_PARAMS_BUGGY, 1);
    c.damage = VRX_ONE / 5;
    VRX_ASSERT(vrx_circuit_load(vrx_career_circuit(c.category, 0)) != 0);
    vrx_career_race_start(&c, &r);
    VRX_ASSERT(r.phase == VRX_RACE_COUNTDOWN && r.car_count == 6 &&
               r.position[0] == 6);
    for (i = 0; i < 6; i++) {
        VRX_CHECK(vrx_race_body(&r, i)->car == VRX_CAR_PARAMS_BUGGY,
                  "buggies all round, on the figure 8 too");
    }
    VRX_ASSERT(vrx_race_damage_on(&r) && vrx_race_damage(&r) == c.damage);
}

VRX_TEST(career_race_goes_on_by_itself)
{
    static vrx_race r;

    memset(&r, 0, sizeof r);
    r.phase = VRX_RACE_RUNNING;
    r.player.tick = 9000;
    VRX_ASSERT(!vrx_race_over(&r));
    r.phase = VRX_RACE_FINISHED;
    r.finish_tick[0] = 9000;
    VRX_ASSERT(!vrx_race_over(&r));
    r.player.tick = 9299;
    VRX_ASSERT(!vrx_race_over(&r));
    r.player.tick = 9300;
    VRX_CHECK(vrx_race_over(&r), "5 s after the finish");
}

VRX_TEST(career_save)
{
    uint8_t bytes[VRX_CAREER_SAVE_BYTES];
    vrx_career c, d;
    int i;

    vrx_career_new(&c, VRX_CAREER_ASPHALT, 2, 1);
    finish(&c, "210345", 12345);
    c.points = 700;
    vrx_career_set_weather_seed(&c, 0x89ABCDEFu);
    c.level[1] = 4;
    vrx_career_save(&c, bytes);
    memset(&d, 0, sizeof d);
    VRX_ASSERT(vrx_career_load(&d, bytes));
    VRX_ASSERT(d.active && d.car == 2 && d.damage_on && d.races == 1 &&
               d.points == 700 && d.level[1] == 4 && d.damage == 12345 &&
               d.weather_seed == 0x89ABCDEFu &&
               memcmp(d.last_order, c.last_order, 6) == 0 &&
               memcmp(d.year_points, c.year_points,
                      sizeof c.year_points) == 0 &&
               memcmp(d.total_points, c.total_points,
                      sizeof c.total_points) == 0);
    for (i = 0; i < VRX_CAREER_SAVE_BYTES; i++) {
        bytes[i] ^= 0x10;
        VRX_ASSERT(!vrx_career_load(&d, bytes));
        bytes[i] ^= 0x10;
    }
    memset(bytes, 0, sizeof bytes);
    VRX_CHECK(!vrx_career_load(&d, bytes), "an empty file is no career");
}

/* A save made before the brakes (version 1) goes on with none bought. */
VRX_TEST(career_save_version_1)
{
    uint8_t now[VRX_CAREER_SAVE_BYTES], old[VRX_CAREER_SAVE_BYTES];
    uint32_t h = 0x811C9DC5u;
    vrx_career c, d;
    int i;

    vrx_career_new(&c, VRX_CAREER_ASPHALT, 1, 1);
    finish(&c, "102345", 23456);
    c.level[VRX_CAREER_SPEED] = 2;
    c.level[VRX_CAREER_GRIP] = 3;
    vrx_career_save(&c, now);
    memset(old, 0, sizeof old);
    memcpy(old, now, 13); /* up to the third level */
    old[4] = 1;
    memcpy(old + 13, now + 14, 60 - 14); /* no fourth one */
    for (i = 0; i < 60; i++) {
        h = (h ^ old[i]) * 16777619u;
    }
    for (i = 0; i < 4; i++) {
        old[60 + i] = (uint8_t)(h >> (24 - 8 * i));
    }
    memset(&d, 0xFF, sizeof d);
    VRX_ASSERT(vrx_career_load(&d, old));
    VRX_CHECK(d.level[VRX_CAREER_SPEED] == 2 &&
                  d.level[VRX_CAREER_ACCEL] == 0 &&
                  d.level[VRX_CAREER_GRIP] == 3 &&
                  d.level[VRX_CAREER_BRAKES] == 0,
              "the levels bought, no brakes");
    VRX_CHECK(d.races == 1 && d.points == c.points && d.damage == 23456 &&
                  d.car == 1 && d.damage_on &&
                  memcmp(d.last_order, c.last_order, 6) == 0 &&
                  memcmp(d.total_points, c.total_points,
                         sizeof c.total_points) == 0,
              "everything else as it was");
}

/* D-RAIN-6: mostly dry, another draw for every career, and the same again
 * after a reload; a save from before the rain gets a draw that stays. */
VRX_TEST(career_weather)
{
    uint8_t bytes[VRX_CAREER_SAVE_BYTES];
    int count[VRX_WEATHER_COUNT] = { 0, 0, 0 }, other = 0, i, r;
    uint32_t h = 0x811C9DC5u;
    vrx_career c, d;

    vrx_career_new(&c, VRX_CAREER_ASPHALT, 0, 0);
    d = c;
    for (i = 0; i < 1000; i++) {
        vrx_career_set_weather_seed(&c, (uint32_t)i);
        vrx_career_set_weather_seed(&d, (uint32_t)i + 1u);
        for (r = 0; r < VRX_CAREER_RACES; r++) {
            count[vrx_career_weather(&c, r)]++;
            other += vrx_career_weather(&c, r) != vrx_career_weather(&d, r);
        }
    }
    VRX_CHECK(count[VRX_WEATHER_DRY] > 12300 &&
                  count[VRX_WEATHER_DRY] < 12900 &&
                  count[VRX_WEATHER_RAIN] > 3400 &&
                  count[VRX_WEATHER_RAIN] < 3800,
              "70 % dry, 20 % rain, 10 % heavy rain");
    VRX_CHECK(other > 7000, "neighbouring seeds have nothing in common");

    /* Version 2: the seed's four bytes were zeros. */
    vrx_career_save(&c, bytes);
    bytes[4] = 2;
    memset(bytes + 50, 0, 4);
    for (i = 0; i < 60; i++) {
        h = (h ^ bytes[i]) * 16777619u;
    }
    for (i = 0; i < 4; i++) {
        bytes[60 + i] = (uint8_t)(h >> (24 - 8 * i));
    }
    VRX_ASSERT(vrx_career_load(&d, bytes));
    VRX_ASSERT(d.weather_seed == h && d.car == c.car);
    vrx_career_save(&d, bytes);
    VRX_ASSERT(vrx_career_load(&c, bytes) && c.weather_seed == h);
}

/* ---- Screens ------------------------------------------------------------ */

static int press(vrx_menu *m, const char *keys)
{
    int started = 0;

    for (; *keys != '\0'; keys++) {
        vrx_menu_input in;

        memset(&in, 0, sizeof in);
        in.up = *keys == 'u';
        in.down = *keys == 'd';
        in.left = *keys == 'l';
        in.right = *keys == 'r';
        in.confirm = *keys == 'a';
        in.back = *keys == 'b';
        started = vrx_menu_update(m, &in);
    }
    return started;
}

/* Every item inside the screen; no text over the text beside it. */
static void check_screen(vrx_menu *m)
{
    static const int size[3][2] = { { 640, 480 }, { 352, 240 },
                                    { 320, 224 } };
    static vrx_menu_draw d[VRX_MENU_MAX_DRAW];
    int s, i, k;

    for (s = 0; s < 3; s++) {
        int w = size[s][0], h = size[s][1];
        int n = vrx_menu_layout(m, w, h, d);

        VRX_ASSERT(n > 3 && n < VRX_MENU_MAX_DRAW);
        for (i = 0; i < n; i++) {
            VRX_CHECK(d[i].x >= 0 && d[i].y >= 0 && d[i].x + d[i].w <= w &&
                          d[i].y + d[i].h <= h,
                      "item inside the screen");
            for (k = 0; k < i && d[i].kind == VRX_MENU_TEXT; k++) {
                VRX_CHECK(d[k].kind != VRX_MENU_TEXT ||
                              d[i].x >= d[k].x + d[k].w ||
                              d[k].x >= d[i].x + d[i].w ||
                              d[i].y >= d[k].y + d[k].h ||
                              d[k].y >= d[i].y + d[i].h,
                          "texts apart");
            }
        }
    }
}

VRX_TEST(career_screens)
{
    vrx_career c;
    vrx_menu m;
    uint32_t saved;
    int i;

    memset(&c, 0, sizeof c);
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_career(&m, &c);
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_CATEGORY);
    check_screen(&m);
    press(&m, "a");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_CAR);
    check_screen(&m);
    press(&m, "ra");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_DAMAGE && !c.active);
    check_screen(&m);
    saved = m.career_changes;
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_HUB && c.active && c.damage_on &&
               c.car == 1 && m.career_changes != saved);
    check_screen(&m);
    VRX_ASSERT(press(&m, "a") == 1);
    VRX_ASSERT(m.career_race && m.car == 1 &&
               m.circuit == VRX_CIRCUIT_TEST);

    /* After the race: the result, then the hub and its shop. */
    finish(&c, "012345", VRX_ONE);
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_career(&m, &c);
    vrx_menu_career_result(&m);
    check_screen(&m);
    press(&m, "a");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_HUB &&
               m.circuit == VRX_CIRCUIT_MAPLE_VALLEY);
    check_screen(&m);
    saved = m.career_changes;
    press(&m, "da");
    VRX_ASSERT(c.level[VRX_CAREER_SPEED] == 1 && c.points == 7 &&
               m.accepted && m.career_changes == saved + 1);
    press(&m, "dddda");
    VRX_ASSERT(c.damage == 0 && c.points == 2);
    press(&m, "a");
    VRX_CHECK(!m.accepted && m.career_changes == saved + 2,
              "nothing left to repair");
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_STANDINGS);
    check_screen(&m);
    press(&m, "bbda");
    VRX_ASSERT(m.screen == VRX_MENU_MAIN || m.screen == VRX_MENU_CAREER_OPEN);
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_career(&m, &c);
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_OPEN);
    check_screen(&m);
    press(&m, "daa");
    VRX_CHECK(c.races == 1, "the old career stays until the new one is made");

    /* End of a year and of the career, the widest numbers. */
    for (i = 0; i < 5; i++) {
        finish(&c, "012345", VRX_ONE);
    }
    vrx_menu_career_result(&m);
    press(&m, "a");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_YEAR);
    check_screen(&m);
    for (i = 0; i < 12; i++) {
        finish(&c, "012345", VRX_ONE);
    }
    vrx_menu_career_result(&m);
    check_screen(&m);
    press(&m, "a");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_END && c.titles == 7);
    check_screen(&m);
    press(&m, "a");
    VRX_ASSERT(m.screen == VRX_MENU_MAIN);

    /* After an arcade race (D-CRR-10): again, the replay, the menu. */
    vrx_menu_init(&m, 2, VRX_CIRCUIT_TRIAL_MOUNTAIN);
    vrx_menu_set_career(&m, &c);
    vrx_menu_race_over(&m, 3, 6);
    check_screen(&m);
    VRX_ASSERT(press(&m, "a") == 1 && !m.replay && !m.career_race &&
               m.car == 2 && m.circuit == VRX_CIRCUIT_TRIAL_MOUNTAIN);
    vrx_menu_race_over(&m, 3, 6);
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_MAIN); /* no replay: skipped */
    vrx_menu_race_over(&m, 6, 6);
    vrx_menu_set_replay(&m, 1);
    check_screen(&m);
    VRX_ASSERT(press(&m, "da") == 1 && m.replay &&
               m.circuit == VRX_CIRCUIT_TRIAL_MOUNTAIN);

    /* The career's result with a replay. */
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_career(&m, &c);
    vrx_menu_career_result(&m);
    vrx_menu_set_replay(&m, 1);
    check_screen(&m);
    VRX_ASSERT(press(&m, "ra") == 1 && m.replay && !m.career_race);
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_career(&m, &c);
    vrx_menu_career_result(&m);
    vrx_menu_set_replay(&m, 1);
    VRX_ASSERT(press(&m, "a") == 0 && m.screen == VRX_MENU_CAREER_END);
    press(&m, "a");

    /* Without the damage option there is no repair row; off-road there is
     * no car to pick. */
    press(&m, "adara");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_DAMAGE);
    press(&m, "a");
    VRX_ASSERT(c.category == VRX_CAREER_OFFROAD && !c.damage_on &&
               c.car == VRX_CAR_BUGGY && c.races == 0);
    press(&m, "ddddda");
    VRX_ASSERT(m.screen == VRX_MENU_CAREER_STANDINGS);
}

const vrx_test_case vrx_career_tests[] = {
    { "career: calendar", career_calendar },
    { "career: points and years", career_points_and_years },
    { "career: upgrades and repairs", career_shop },
    { "career: rivals upgrade", career_rivals_upgrade },
    { "career: race setup", career_race_setup },
    { "career: on after 5 seconds", career_race_goes_on_by_itself },
    { "career: save", career_save },
    { "career: save of version 1", career_save_version_1 },
    { "career: weather", career_weather },
    { "career: screens", career_screens },
};
const int vrx_career_count =
    (int)(sizeof vrx_career_tests / sizeof vrx_career_tests[0]);
