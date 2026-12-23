#include "test_harness.h"

#include <string.h>

#include "graphics/vrx_show.h"
#include "world/vrx_circuits.h"
#include "world/vrx_track.h"

/* Presentation (suite 31, D-SHOW-1..3). */

static vrx_race g_race;

static void show_idle(void)
{
    uint32_t frames = 0, i;

    for (i = 1; i < VRX_SHOW_IDLE_FRAMES; i++) {
        VRX_ASSERT(!vrx_show_idle(&frames, 0));
    }
    VRX_CHECK(!vrx_show_idle(&frames, 1), "a key starts the wait again");
    for (i = 1; i < VRX_SHOW_IDLE_FRAMES; i++) {
        VRX_ASSERT(!vrx_show_idle(&frames, 0));
    }
    VRX_CHECK(vrx_show_idle(&frames, 0) && frames == 0, "the demo is due");
}

/* Half a minute on every circuit: car 0 gets round without a person, and
 * the car on the pictures too. */
static void show_demo_drives(void)
{
    int circuit;

    for (circuit = 0; circuit < VRX_CIRCUIT_COUNT; circuit++) {
        int n, t, prog[2] = { 0, 0 }, at[2], k;

        vrx_circuit_load(circuit);
        vrx_show_race_start(&g_race, circuit, circuit);
        n = vrx_track_get()->header.segment_count;
        at[0] = vrx_race_segment(&g_race, 0);
        at[1] = vrx_race_segment(&g_race, VRX_SHOW_CAR);
        for (t = 0; t < (int)VRX_RACE_COUNTDOWN_TICKS + 30 * 60; t++) {
            vrx_sim_input in;

            vrx_show_drive(&g_race, &in);
            vrx_race_step(&g_race, &in);
            for (k = 0; k < 2; k++) {
                int s = vrx_race_segment(&g_race, k ? VRX_SHOW_CAR : 0);
                int d = (s - at[k] + n + n / 2) % n - n / 2;

                prog[k] += d;
                at[k] = s;
            }
        }
        VRX_CHECK(prog[0] > prog[1] / 2, "car 0 keeps going");
        VRX_CHECK(prog[1] > n / 8, "the filmed car races");
    }
}

static void show_podium(void)
{
    static vrx_menu_draw items[VRX_MENU_MAX_DRAW];
    vrx_show_podium p;
    int i, n, cars = 0, you = 0;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_race_start(&g_race, 6, 5, 3);
    for (i = 0; i < 6; i++) {
        g_race.order[i] = (uint8_t)(5 - i); /* the player last */
        g_race.position[5 - i] = (uint8_t)(i + 1);
    }
    vrx_show_podium_init(&p, &g_race);
    VRX_CHECK(p.car[0] == 5 && p.car[1] == 4 && p.car[2] == 3 && p.place == 6,
              "the first three and the player's place");
    n = vrx_show_podium_layout(&p, 640, 480, items);
    for (i = 0; i < n; i++) {
        cars += items[i].kind == VRX_MENU_CAR_VIEW;
    }
    VRX_CHECK(cars == 0, "empty at first");
    p.frames = VRX_SHOW_STEPS * VRX_SHOW_STEP_FRAMES;
    n = vrx_show_podium_layout(&p, 640, 480, items);
    for (i = 0; i < n; i++) {
        cars += items[i].kind == VRX_MENU_CAR_VIEW;
        you += items[i].kind == VRX_MENU_TEXT &&
               strcmp(items[i].text, "YOU FINISHED 6TH") == 0;
        VRX_ASSERT(items[i].x >= 0 && items[i].y >= 0 &&
                   items[i].x + items[i].w <= 640);
    }
    VRX_CHECK(cars == 3 && you == 1, "three cars and the player's place");
    vrx_race_start(&g_race, 1, 0, 3);
    vrx_show_podium_init(&p, &g_race);
    VRX_CHECK(p.car[0] == 0 && p.car[1] == VRX_SHOW_NOBODY,
              "a race alone: one step");
}

const vrx_test_case vrx_show_tests[] = {
    { "show: idle", show_idle },
    { "show: demo drivers", show_demo_drives },
    { "show: podium", show_podium },
};
const int vrx_show_count =
    (int)(sizeof vrx_show_tests / sizeof vrx_show_tests[0]);
