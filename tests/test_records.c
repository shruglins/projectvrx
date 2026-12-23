#include "test_harness.h"

#include <string.h>

#include "career/vrx_records.h"
#include "graphics/vrx_menu.h"

/* Saved records (D-REC-1..3): lists, names, the save, the two screens. */

static vrx_records g_r, g_loaded;
static vrx_race g_run;

static void press(vrx_menu *m, const char *keys)
{
    for (; *keys != '\0'; keys++) {
        vrx_menu_input in;

        memset(&in, 0, sizeof in);
        in.up = *keys == 'u';
        in.down = *keys == 'd';
        in.left = *keys == 'l';
        in.right = *keys == 'r';
        in.confirm = *keys == 'a';
        in.back = *keys == 'b';
        vrx_menu_update(m, &in);
    }
}

VRX_TEST(records_ranked)
{
    static const uint32_t ticks[] = { 500, 300, 400, 300, 600, 200 };
    static const int place[] = { 1, 1, 2, 2, 5, 1 };
    const vrx_record *e = g_r.entry[VRX_RECORD_ARCADE][2][VRX_RECORD_LAP];
    int i;

    vrx_records_init(&g_r);
    for (i = 0; i < 6; i++) {
        VRX_CHECK(vrx_records_submit_lap(&g_r, VRX_RECORD_ARCADE, 2, i % 4,
                                         ticks[i]) == place[i],
                  "place on the list, the older of equal times first");
    }
    VRX_ASSERT(e[0].ticks == 200 && e[1].ticks == 300 && e[1].car == 1 &&
               e[2].ticks == 300 && e[2].car == 3 && e[4].ticks == 500);
    VRX_ASSERT(vrx_records_submit_lap(&g_r, VRX_RECORD_ARCADE, 2, 0, 500) ==
               0);
    VRX_ASSERT(!vrx_records_submit_lap(&g_r, 0, 2, 0, 0) &&
               !vrx_records_submit_lap(&g_r, 0, VRX_RECORD_COURSES, 0, 9) &&
               !vrx_records_submit_lap(&g_r, 0, -1, 0, 9));
    VRX_CHECK(vrx_records_any(&g_r, 2) && !vrx_records_any(&g_r, 1),
              "other courses untouched");
}

VRX_TEST(records_of_a_race)
{
    vrx_records_new made;

    vrx_records_init(&g_r);
    memset(&g_run, 0, sizeof g_run);
    g_run.laps = VRX_RACE_LAPS_DEFAULT;
    g_run.go_tick = 180;
    VRX_CHECK(!vrx_records_submit_race(&g_r, 0, 0, &g_run, &made),
              "no lap driven");
    g_run.lap[0].best_ticks = 1500;
    VRX_CHECK(vrx_records_submit_race(&g_r, 0, 0, &g_run, &made) &&
                  made.place[VRX_RECORD_LAP] == 1 &&
                  made.place[VRX_RECORD_RACE] == 0,
              "given up: the lap counts, the race does not");
    g_run.finish_place[0] = 6;
    g_run.finish_tick[0] = 5180;
    VRX_ASSERT(vrx_records_submit_race(&g_r, VRX_RECORD_CAREER, 0, &g_run,
                                       &made));
    VRX_CHECK(g_r.entry[VRX_RECORD_CAREER][0][VRX_RECORD_RACE][0].ticks ==
                      5000 &&
                  g_r.entry[VRX_RECORD_ARCADE][0][VRX_RECORD_RACE][0].ticks ==
                      0,
              "from GO, on the career's own list");
    g_run.laps = 1;
    (void)vrx_records_submit_race(&g_r, 0, 1, &g_run, &made);
    VRX_CHECK(made.place[VRX_RECORD_RACE] == 0, "another race length");
}

VRX_TEST(records_save)
{
    static uint8_t bytes[VRX_RECORDS_SAVE_BYTES];
    vrx_records_new made = { VRX_RECORD_CAREER, VRX_RECORD_COURSES - 1,
                             { 0, 0 } };

    vrx_records_init(&g_r);
    made.place[VRX_RECORD_LAP] = (uint8_t)vrx_records_submit_lap(
        &g_r, made.mode, made.course, 3, 70000);
    vrx_records_rename(&g_r, &made, "AB-7");
    (void)vrx_records_submit_lap(&g_r, 0, 0, 1, 1234);
    vrx_records_save(&g_r, bytes);
    vrx_records_init(&g_loaded);
    VRX_ASSERT(vrx_records_load(&g_loaded, bytes, sizeof bytes));
    VRX_ASSERT(memcmp(&g_loaded, &g_r, sizeof g_r) == 0);
    VRX_ASSERT(strcmp(g_loaded.last_name, "AB-7 ") == 0);
    vrx_records_init(&g_loaded);
    VRX_ASSERT(!vrx_records_load(&g_loaded, bytes, sizeof bytes - 1));
    bytes[100] ^= 1;
    VRX_CHECK(!vrx_records_load(&g_loaded, bytes, sizeof bytes) &&
                  !vrx_records_any(&g_loaded, 0),
              "a damaged save is refused");
}

static void check_layout(vrx_menu *m)
{
    static const int size[3][2] = { { 640, 480 }, { 352, 240 },
                                    { 320, 224 } };
    vrx_menu_draw d[VRX_MENU_MAX_DRAW];
    int s, i, n;

    for (s = 0; s < 3; s++) {
        n = vrx_menu_layout(m, size[s][0], size[s][1], d);
        VRX_ASSERT(n > 5 && n < VRX_MENU_MAX_DRAW);
        for (i = 0; i < n; i++) {
            VRX_CHECK(d[i].x >= 0 && d[i].y >= 0 &&
                          d[i].x + d[i].w <= size[s][0] &&
                          d[i].y + d[i].h <= size[s][1],
                      "item inside the screen");
        }
    }
}

VRX_TEST(records_name_screen)
{
    vrx_records_new made = { VRX_RECORD_ARCADE, 1, { 0, 0 } };
    vrx_menu m;

    vrx_records_init(&g_r);
    vrx_menu_init(&m, 0, 1);
    vrx_menu_set_records(&m, &g_r);
    vrx_menu_race_over(&m, 2, 6);
    vrx_menu_enter_name(&m, &made);
    VRX_CHECK(m.screen == VRX_MENU_RACE_OVER, "nothing new: no name asked");
    made.place[VRX_RECORD_LAP] =
        (uint8_t)vrx_records_submit_lap(&g_r, 0, 1, 2, 2000);
    made.place[VRX_RECORD_RACE] =
        (uint8_t)vrx_records_submit(&g_r, 0, 1, VRX_RECORD_RACE, 2, 7000);
    vrx_menu_enter_name(&m, &made);
    VRX_ASSERT(m.screen == VRX_MENU_NAME && strcmp(m.name, "YOU  ") == 0);
    check_layout(&m);
    press(&m, "ulurdbrrrrrr"); /* Y>Z>0, O>N, back to the first, to the last */
    VRX_ASSERT(m.cursor == VRX_RECORD_NAME - 1);
    press(&m, "d");
    VRX_ASSERT(strcmp(m.name, "0NU -") == 0);
    VRX_ASSERT(m.record_changes == 0);
    press(&m, "a");
    VRX_CHECK(m.screen == VRX_MENU_RACE_OVER && m.record_changes == 1,
              "on to the result");
    VRX_ASSERT(strcmp(g_r.entry[0][1][VRX_RECORD_LAP][0].name, "0NU -") == 0);
    VRX_ASSERT(strcmp(g_r.entry[0][1][VRX_RECORD_RACE][0].name, "0NU -") ==
               0);
    VRX_ASSERT(strcmp(g_r.last_name, "0NU -") == 0);
}

VRX_TEST(records_list_screen)
{
    vrx_menu m;

    vrx_records_init(&g_r);
    vrx_menu_init(&m, 0, 0);
    press(&m, "da");
    VRX_CHECK(m.screen == VRX_MENU_CAR, "greyed out without a table");
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_records(&m, &g_r);
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_RECORDS_LIST && m.cursor == 0);
    press(&m, "l");
    VRX_CHECK(m.cursor == VRX_CIRCUIT_COUNT - 1,
              "no reversed circuits before they have a time");
    (void)vrx_records_submit_lap(&g_r, VRX_RECORD_CAREER,
                                 VRX_CIRCUIT_COUNT + 4, 1, 359999);
    press(&m, "ru");
    VRX_ASSERT(m.cursor == VRX_CIRCUIT_COUNT + 4 &&
               m.records_mode == VRX_RECORD_CAREER);
    check_layout(&m);
    press(&m, "r");
    VRX_ASSERT(m.cursor == 0);
    press(&m, "b");
    VRX_ASSERT(m.screen == VRX_MENU_MAIN && m.cursor == VRX_MENU_RECORDS);
}

const vrx_test_case vrx_records_tests[] = {
    { "records: ranked", records_ranked },
    { "records: of a race", records_of_a_race },
    { "records: save", records_save },
    { "records: name screen", records_name_screen },
    { "records: list screen", records_list_screen },
};
const int vrx_records_count =
    (int)(sizeof vrx_records_tests / sizeof vrx_records_tests[0]);
