#include "test_harness.h"

#include <string.h>

#include "graphics/vrx_car_models.h"
#include "graphics/vrx_menu.h"
#include "graphics/vrx_menu_render.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_pause.h"
#include "graphics/vrx_render.h"
#include "world/vrx_circuits.h"

/* Menu tests (suite 20, D-MENU-1..3): the pre-race screens, their
 * navigation, the layout on the PC and Saturn screens, the track lines and
 * the PC picture. */

static vrx_menu_input key(char c)
{
    vrx_menu_input in;

    memset(&in, 0, sizeof in);
    in.up = c == 'u';
    in.down = c == 'd';
    in.left = c == 'l';
    in.right = c == 'r';
    in.confirm = c == 'a';
    in.back = c == 'b';
    return in;
}

/* Presses in order; returns what the last update returned. */
static int press(vrx_menu *m, const char *keys)
{
    int started = 0;

    for (; *keys != '\0'; keys++) {
        vrx_menu_input in = key(*keys);
        started = vrx_menu_update(m, &in);
    }
    return started;
}

VRX_TEST(menu_names)
{
    VRX_ASSERT(strcmp(vrx_car_model_name(VRX_CAR_BMW_323CI), "Autobahn 3") ==
               0);
    VRX_ASSERT(strcmp(vrx_car_model_name(VRX_CAR_FORD_FOCUS), "Henry F") ==
               0);
    VRX_ASSERT(strcmp(vrx_car_model_name(VRX_CAR_MAZDA_MX5),
                      "Bird Roadster") == 0);
}

VRX_TEST(menu_main_screen)
{
    vrx_menu m;

    vrx_menu_init(&m, 0, 0);
    VRX_ASSERT(m.screen == VRX_MENU_MAIN && m.cursor == VRX_MENU_ARCADE);
    VRX_CHECK(!vrx_menu_enabled(VRX_MENU_MAIN, VRX_MENU_CAREER) &&
                  !vrx_menu_enabled(VRX_MENU_MAIN, VRX_MENU_RECORDS) &&
                  !vrx_menu_enabled(VRX_MENU_MAIN, VRX_MENU_OPTIONS),
              "options cannot be picked, career only with vrx_menu_set_career");
    press(&m, "dd");
    VRX_CHECK(m.cursor == VRX_MENU_ARCADE, "down skips what is not there");
    press(&m, "b");
    VRX_CHECK(m.screen == VRX_MENU_MAIN, "back on the main screen stays");
    press(&m, "a");
    VRX_ASSERT(m.screen == VRX_MENU_CAR);
}

VRX_TEST(menu_car_and_circuit)
{
    vrx_menu m;

    vrx_menu_init(&m, 0, 0);
    VRX_ASSERT(press(&m, "arrrr") == 0);
    VRX_CHECK(m.screen == VRX_MENU_CAR && m.cursor == 3,
              "four cars (buggy-5), no wrap");
    press(&m, "ll");
    VRX_ASSERT(m.cursor == 1);
    press(&m, "a");
    VRX_ASSERT(m.screen == VRX_MENU_CIRCUIT && m.car == 1);
    press(&m, "rr");
    VRX_CHECK(m.cursor == VRX_CIRCUIT_MAPLE_VALLEY,
              "a saloon skips the Sidewinder (greyed, D-BUG-5)");
    press(&m, "rrr");
    VRX_CHECK(m.cursor == VRX_CIRCUIT_TRIAL_MOUNTAIN, "a saloon stops before Big Dukes");
    press(&m, "u");
    VRX_CHECK(m.cursor == 1, "up: the row above, same column (D-ASP-3)");
    press(&m, "l");
    press(&m, "d");
    VRX_CHECK(m.cursor == VRX_CIRCUIT_MAPLE_VALLEY, "down: the row below");
    press(&m, "d");
    VRX_CHECK(m.cursor == VRX_CIRCUIT_MAPLE_VALLEY, "no third row");
    /* The third square is the Sidewinder (D-SW-1), shown. */
    VRX_ASSERT(vrx_menu_enabled(VRX_MENU_CIRCUIT, 2));
    press(&m, "b");
    VRX_CHECK(m.screen == VRX_MENU_CAR && m.cursor == 1,
              "back to the car picked");
    VRX_ASSERT(press(&m, "araa") == 1);
    VRX_ASSERT(m.screen == VRX_MENU_START && m.car == 1 &&
               m.circuit == VRX_CIRCUIT_OFFROAD_8);

    /* The buggy may race every circuit. */
    vrx_menu_init(&m, 0, 0);
    press(&m, "arrra");
    VRX_ASSERT(m.screen == VRX_MENU_CIRCUIT && m.car == VRX_CAR_BUGGY);
    press(&m, "rr");
    VRX_CHECK(m.cursor == 2, "the buggy reaches the Sidewinder");
    press(&m, "d");
    VRX_CHECK(m.cursor == VRX_CIRCUIT_BIG_DUKES,
              "down from the third column: Big Dukes (D-BD-2)");
    press(&m, "lll");
    VRX_CHECK(m.cursor == 2, "left from the second row: back up");
    VRX_ASSERT(press(&m, "aa") == 1);
    VRX_ASSERT(m.circuit == VRX_CIRCUIT_SIDEWINDER);
    vrx_menu_init(&m, 0, 0);
    press(&m, "arrrarrrrrr");
    VRX_CHECK(m.cursor == 5, "and Big Dukes, the last square");
    VRX_ASSERT(press(&m, "aa") == 1);
    VRX_ASSERT(m.circuit == VRX_CIRCUIT_BIG_DUKES);

    /* A saloon opening the circuit screen on the Sidewinder lands on a
     * circuit it can race. */
    vrx_menu_init(&m, 0, VRX_CIRCUIT_SIDEWINDER);
    press(&m, "aa");
    VRX_CHECK(m.screen == VRX_MENU_CIRCUIT && m.cursor == 0,
              "cursor moved off the greyed Sidewinder");
    press(&m, "aaa");
    VRX_CHECK(m.screen == VRX_MENU_START &&
              m.circuit == VRX_CIRCUIT_TEST, "picked the test circuit");
}

/* Day or night after an asphalt circuit, not after an off-road one
 * (D-NGT-5). */
VRX_TEST(menu_day_or_night)
{
    vrx_menu m;

    vrx_menu_init(&m, 0, VRX_CIRCUIT_MAPLE_VALLEY);
    VRX_ASSERT(press(&m, "aaa") == 0);
    VRX_CHECK(m.screen == VRX_MENU_TIME && m.cursor == 0, "day first");
    press(&m, "lb");
    VRX_CHECK(m.screen == VRX_MENU_CIRCUIT &&
              m.cursor == VRX_CIRCUIT_MAPLE_VALLEY, "back to the circuit");
    VRX_ASSERT(press(&m, "arra") == 1);
    VRX_CHECK(m.screen == VRX_MENU_START && m.night == 1 &&
              m.circuit == VRX_CIRCUIT_MAPLE_VALLEY, "a night race");

    /* The next time the menu opens on the last choice. */
    vrx_menu_init(&m, 0, VRX_CIRCUIT_TRIAL_MOUNTAIN);
    m.night = 1;
    press(&m, "aaa");
    VRX_CHECK(m.screen == VRX_MENU_TIME && m.cursor == 1, "night first");
    VRX_ASSERT(press(&m, "la") == 0);
    VRX_CHECK(m.screen == VRX_MENU_WEATHER && m.night == 0,
              "by day the weather is next (D-NGT-7)");
    press(&m, "b");
    VRX_CHECK(m.screen == VRX_MENU_TIME && m.cursor == 0, "back to the time");
    VRX_ASSERT(press(&m, "aa") == 1);
    VRX_CHECK(m.night == 0, "a day race");

    vrx_menu_init(&m, 0, VRX_CIRCUIT_OFFROAD_8);
    m.night = 1;
    VRX_ASSERT(press(&m, "aaa") == 0);
    VRX_CHECK(m.screen == VRX_MENU_WEATHER && m.night == 0,
              "off-road: by day, straight to the weather");
}

/* D-RAIN-6: the weather is picked after the circuit. */
VRX_TEST(menu_weather)
{
    vrx_menu m;

    vrx_menu_init(&m, 0, 0);
    VRX_ASSERT(press(&m, "aara") == 0);
    VRX_ASSERT(m.screen == VRX_MENU_WEATHER && m.cursor == VRX_WEATHER_DRY &&
               m.circuit == VRX_CIRCUIT_OFFROAD_8);
    press(&m, "ud");
    VRX_ASSERT(m.cursor == VRX_WEATHER_RAIN);
    press(&m, "b");
    VRX_CHECK(m.screen == VRX_MENU_CIRCUIT &&
                  m.cursor == VRX_CIRCUIT_OFFROAD_8, "back to the circuit");
    press(&m, "a");
    VRX_CHECK(m.cursor == VRX_WEATHER_RAIN, "the choice is kept");
    VRX_ASSERT(press(&m, "dda") == 1);
    VRX_ASSERT(m.screen == VRX_MENU_START && m.weather == VRX_WEATHER_HEAVY &&
               !m.career_race);
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_weather(&m, VRX_WEATHER_HEAVY);
    VRX_ASSERT(press(&m, "aaaaa") == 1 && m.weather == VRX_WEATHER_HEAVY);
}

/* Every item inside the screen, squares black or yellow as the owner asked. */
static void check_layout(int w, int h)
{
    static const char *const keys[5] = { "", "a", "aa", "aaa",
                                          "aaaa" };
    vrx_menu_draw d[VRX_MENU_MAX_DRAW];
    int s, i, n;

    for (s = 0; s < 5; s++) {
        vrx_menu m;
        int frames = 0, yellow = 0;

        vrx_menu_init(&m, 0, 0);
        press(&m, keys[s]);
        n = vrx_menu_layout(&m, w, h, d);
        VRX_ASSERT(n > 3 && n < VRX_MENU_MAX_DRAW);
        for (i = 0; i < n; i++) {
            VRX_CHECK(d[i].x >= 0 && d[i].y >= 0 && d[i].x + d[i].w <= w &&
                          d[i].y + d[i].h <= h,
                      "item inside the screen");
            if (d[i].kind == VRX_MENU_FRAME) {
                frames++;
                yellow += d[i].color == VRX_COLOR_MENU_YELLOW;
                VRX_ASSERT(d[i].color == VRX_COLOR_MENU_YELLOW ||
                           d[i].color == VRX_COLOR_MENU_BLACK);
            }
        }
        VRX_CHECK(frames == (s == 0   ? VRX_MENU_MAIN_ITEMS
                             : s == 1 ? 4
                             : s == 2 ? 6
                             : s == 3 ? 2
                                      : 4) &&
                      yellow == 1,
                  "car, circuit, time or weather squares, one yellow");
    }
}

VRX_TEST(menu_layout_pc_and_saturn)
{
    check_layout(VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT);
    check_layout(352, 240);
    check_layout(320, 224);
}

VRX_TEST(menu_track_lines)
{
    static int16_t p[VRX_MENU_MAX_TRACK_POINTS][2];
    int c, i;

    for (c = 0; c < VRX_CIRCUIT_COUNT; c++) {
        int n = vrx_menu_track_line(c, 10, 20, 100, 80, p,
                                    VRX_MENU_MAX_TRACK_POINTS);
        int top = 999, bottom = -1, left = 999, right = -1;

        int cps = vrx_circuit_get(c)->cp_count;

        VRX_ASSERT(n == cps * (cps > VRX_MENU_TRACK_LONG
                                   ? 1 : VRX_MENU_TRACK_STEPS) + 1);
        VRX_ASSERT(p[0][0] == p[n - 1][0] && p[0][1] == p[n - 1][1]);
        for (i = 0; i < n; i++) {
            VRX_ASSERT(p[i][0] >= 10 && p[i][0] <= 110 && p[i][1] >= 20 &&
                       p[i][1] <= 100);
            top = p[i][1] < top ? p[i][1] : top;
            bottom = p[i][1] > bottom ? p[i][1] : bottom;
            left = p[i][0] < left ? p[i][0] : left;
            right = p[i][0] > right ? p[i][0] : right;
        }
        VRX_CHECK((top == 20 && bottom == 100) ||
                      (left == 10 && right == 110),
                  "the long way fills the box");
    }
    VRX_ASSERT(vrx_menu_track_line(VRX_CIRCUIT_COUNT, 0, 0, 10, 10, p, 4) ==
               0);
}

static uint8_t g_fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                    VRX_RENDER_BYTES_PER_PIXEL];

static int count_color(int color, int x0, int y0, int x1, int y1)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++) {
        for (x = x0; x < x1; x++) {
            n += memcmp(&g_fb[(y * VRX_RENDER_WIDTH + x) * 3],
                        vrx_palette[color], 3) == 0;
        }
    }
    return n;
}

VRX_TEST(menu_pc_picture)
{
    vrx_menu_draw d[VRX_MENU_MAX_DRAW];
    vrx_menu m;
    int i, n, cars = 0;

    vrx_render_init(NULL);
    vrx_menu_init(&m, 0, 0);
    press(&m, "a");
    vrx_menu_render(&m, g_fb);
    n = vrx_menu_layout(&m, VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT, d);
    for (i = 0; i < n; i++) {
        if (d[i].kind == VRX_MENU_CAR_VIEW) {
            int panel = count_color(VRX_COLOR_MENU_PANEL, d[i].x, d[i].y,
                                    d[i].x + d[i].w, d[i].y + d[i].h);
            int area = d[i].w * d[i].h;

            cars++;
            VRX_CHECK(panel < area * 9 / 10 && panel > area / 4,
                      "a car fills part of its square");
        }
    }
    VRX_ASSERT(cars == VRX_CAR_MODEL_COUNT);
    VRX_CHECK(count_color(VRX_COLOR_MENU_YELLOW, 0, 0, VRX_RENDER_WIDTH,
                          VRX_RENDER_HEIGHT) > 500,
              "the selected square is yellow");
}

static int pause_press(vrx_pause *p, char c)
{
    vrx_menu_input in = key(c);

    return vrx_pause_update(p, &in);
}

VRX_TEST(menu_pause)
{
    vrx_pause p = { 0, 0 };

    VRX_ASSERT(pause_press(&p, 'a') == VRX_PAUSE_NONE);
    vrx_pause_open(&p);
    VRX_ASSERT(p.open && p.cursor == VRX_PAUSE_CONTINUE);
    VRX_ASSERT(pause_press(&p, 'u') == VRX_PAUSE_NONE && p.cursor == 0);
    VRX_ASSERT(pause_press(&p, 'a') == VRX_PAUSE_CONTINUE && !p.open);
    vrx_pause_open(&p);
    (void)pause_press(&p, 'd');
    VRX_ASSERT(pause_press(&p, 'a') == VRX_PAUSE_RESTART && !p.open);
    vrx_pause_open(&p);
    VRX_CHECK(p.cursor == VRX_PAUSE_CONTINUE, "always opens on CONTINUE");
    (void)pause_press(&p, 'd');
    (void)pause_press(&p, 'd');
    (void)pause_press(&p, 'd');
    VRX_ASSERT(p.open && p.cursor == VRX_PAUSE_QUIT);
    VRX_ASSERT(pause_press(&p, 'a') == VRX_PAUSE_QUIT && !p.open);
    vrx_pause_open(&p);
    (void)pause_press(&p, 'd');
    VRX_CHECK(pause_press(&p, 'b') == VRX_PAUSE_CONTINUE && !p.open,
              "back goes on with the race");
}

/* The arcade's screens for another race (D-GHO-1). */
VRX_TEST(menu_time_trial)
{
    vrx_menu_draw items[VRX_MENU_MAX_DRAW];
    vrx_menu m;
    int n;

    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_time_trial(&m, 1);
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_CAR && m.time_trial == 1);
    press(&m, "b");
    VRX_ASSERT(m.screen == VRX_MENU_MAIN && m.cursor == VRX_MENU_TIME_TRIAL);
    n = vrx_menu_layout(&m, 640, 480, items);
    VRX_CHECK(items[n - 1].y >= items[n - 2].y + items[n - 2].h,
              "the last item is above the bottom line");
    VRX_ASSERT(press(&m, "aaaaa") == 1);
    VRX_ASSERT(m.time_trial == 1 && m.career_race == 0);
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_time_trial(&m, 1);
    VRX_ASSERT(press(&m, "dabuaaaaa") == 1 && m.time_trial == 0);
}

/* Every item inside the screen, and none over the line of keys at the bottom
 * or over another text. */
static int fits(const vrx_menu_draw *items, int n, int w, int h)
{
    int i, j, keys = -1;

    for (i = 0; i < n; i++) {
        if (items[i].kind == VRX_MENU_TEXT &&
            strstr(items[i].text, "BACKSPACE") != NULL) {
            keys = i;
        }
    }
    for (i = 0; i < n; i++) {
        const vrx_menu_draw *a = &items[i];

        if (a->x < 0 || a->y < 0 || a->x + a->w > w || a->y + a->h > h ||
            keys < 0 || (i > 0 && i != keys && a->y + a->h > items[keys].y)) {
            return 0;
        }
        for (j = 0; j < i && a->kind == VRX_MENU_TEXT; j++) {
            const vrx_menu_draw *b = &items[j];

            if (b->kind == VRX_MENU_TEXT && a->x < b->x + b->w &&
                b->x < a->x + a->w && a->y < b->y + b->h &&
                b->y < a->y + a->h) {
                return 0;
            }
        }
    }
    return 1;
}

VRX_TEST(menu_options)
{
    vrx_options o, loaded;
    uint8_t bytes[VRX_OPTIONS_SAVE_BYTES];
    vrx_menu_draw items[VRX_MENU_MAX_DRAW];
    vrx_menu m;
    int saturn;

    vrx_options_init(&o);
    VRX_ASSERT(o.high_res == 0);
    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_options(&m, &o, 1);
    press(&m, "da"); /* no career here: down goes on to OPTIONS */
    VRX_ASSERT(m.screen == VRX_MENU_OPTIONS_LIST);
    press(&m, "a");
    VRX_ASSERT(o.high_res == 1 && m.option_changes == 1 && m.accepted);
    press(&m, "l");
    VRX_ASSERT(o.high_res == 0 && m.option_changes == 2);
    press(&m, "r");
    VRX_ASSERT(o.high_res == 1);
    VRX_CHECK(vrx_menu_layout(&m, 352, 240, items) < VRX_MENU_MAX_DRAW,
              "the screen fits the list");
    press(&m, "da");
    VRX_CHECK(o.manual == 0 && m.option_changes == 3 && !m.accepted,
              "no manual transmission without buttons for it");
    press(&m, "dlr");
    VRX_CHECK(m.screen == VRX_MENU_OPTIONS_LIST && m.option_changes == 3,
              "left and right do nothing on CONTROLS");
    press(&m, "dl");
    VRX_CHECK(m.screen == VRX_MENU_OPTIONS_LIST && m.option_changes == 3,
              "left and right do nothing on BACK");
    press(&m, "a");
    VRX_ASSERT(m.screen == VRX_MENU_MAIN && m.cursor == VRX_MENU_OPTIONS);
    press(&m, "ab");
    VRX_ASSERT(m.screen == VRX_MENU_MAIN && m.cursor == VRX_MENU_OPTIONS);

    vrx_menu_set_options(&m, &o, 0); /* the PC */
    press(&m, "aa");
    VRX_CHECK(o.high_res == 1 && m.option_changes == 3 && !m.accepted,
              "cannot be changed where it does nothing");
    press(&m, "b");
    vrx_menu_set_transmission(&m, 1);
    press(&m, "aa");
    VRX_CHECK(o.manual == 1 && o.high_res == 1 && m.option_changes == 4,
              "the PC opens on the transmission");
    press(&m, "l");
    VRX_ASSERT(o.manual == 0);
    press(&m, "r");
    VRX_ASSERT(o.manual == 1);

    /* CONTROLS: the keyboard here, the pad on the Saturn (D-OPT-4). */
    for (saturn = 0; saturn < 2; saturn++) {
        static const int size[3][2] = { { VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT },
                                        { 352, 240 }, { 320, 224 } };
        int s, i, n, starts = 0;

        vrx_menu_init(&m, 0, 0);
        vrx_menu_set_options(&m, &o, saturn);
        press(&m, "daddlr");
        VRX_CHECK(m.screen == VRX_MENU_OPTIONS_LIST && o.high_res == 1 &&
                      o.manual == 1,
                  "left and right do nothing on CONTROLS");
        for (s = 0; s < 3; s++) {
            n = vrx_menu_layout(&m, size[s][0], size[s][1], items);
            VRX_CHECK(n < VRX_MENU_MAX_DRAW &&
                          fits(items, n, size[s][0], size[s][1]),
                      "the four options fit the screen");
        }
        press(&m, "a");
        VRX_ASSERT(m.screen == VRX_MENU_CONTROLS && m.accepted);
        press(&m, "udlr");
        VRX_ASSERT(m.screen == VRX_MENU_CONTROLS);
        for (s = 0; s < 3; s++) {
            n = vrx_menu_layout(&m, size[s][0], size[s][1], items);
            VRX_ASSERT(n < VRX_MENU_MAX_DRAW);
            VRX_CHECK(fits(items, n, size[s][0], size[s][1]),
                      "the list fits the screen");
            for (i = 0; i < n; i++) {
                starts += items[i].kind == VRX_MENU_TEXT &&
                          strcmp(items[i].text, "START") == 0;
            }
        }
        VRX_CHECK(starts == (saturn ? 3 : 0), "START is on the pad only");
        press(&m, "b");
        VRX_ASSERT(m.screen == VRX_MENU_OPTIONS_LIST);
        press(&m, "aa");
        VRX_CHECK(m.screen == VRX_MENU_OPTIONS_LIST,
                  "back and select both return to the options");
        press(&m, "da");
        VRX_CHECK(m.screen == VRX_MENU_MAIN, "with CONTROLS selected");
    }

    vrx_options_save(&o, bytes);
    vrx_options_init(&loaded);
    VRX_ASSERT(vrx_options_load(&loaded, bytes) && loaded.high_res == 1 &&
               loaded.manual == 1);
    {
        /* Version 1, high-res on, as D-OPT-1 wrote it. */
        uint8_t old[VRX_OPTIONS_SAVE_BYTES] = { 'V', 'R', 'X', 'O', 1, 1 };
        unsigned sum = 0x5Au;
        int i;

        for (i = 0; i < VRX_OPTIONS_SAVE_BYTES - 1; i++) {
            sum = (sum * 31u + old[i]) & 0xFFu;
        }
        old[VRX_OPTIONS_SAVE_BYTES - 1] = (uint8_t)sum;
        VRX_CHECK(vrx_options_load(&loaded, old) && loaded.high_res == 1 &&
                      loaded.manual == 0,
                  "an old save loads with the automatic");
    }
    bytes[5] = 0;
    VRX_CHECK(!vrx_options_load(&loaded, bytes) && loaded.high_res == 1,
              "a damaged save is refused");
}

const vrx_test_case vrx_menu_tests[] = {
    { "menu: car names", menu_names },
    { "menu: main screen", menu_main_screen },
    { "menu: car and circuit", menu_car_and_circuit },
    { "menu: day or night", menu_day_or_night },
    { "menu: weather", menu_weather },
    { "menu: layout on the PC and the Saturn", menu_layout_pc_and_saturn },
    { "menu: track lines", menu_track_lines },
    { "menu: PC picture", menu_pc_picture },
    { "menu: pause", menu_pause },
    { "menu: time trial", menu_time_trial },
    { "menu: options", menu_options },
};
const int vrx_menu_count =
    (int)(sizeof vrx_menu_tests / sizeof vrx_menu_tests[0]);
