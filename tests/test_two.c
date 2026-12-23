#include "test_harness.h"

#include <string.h>

#include "ai/vrx_two.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_menu.h"
#include "world/vrx_circuits.h"

/* Two players (D-TWO-1..2): their race and their menu screens. */

static vrx_two g_two;
static vrx_race g_view;

static void step(int ticks, fx32 gas0, fx32 gas1)
{
    const vrx_sim_input in[2] = { { gas0, VRX_ZERO, VRX_ZERO },
                                  { gas1, VRX_ZERO, VRX_ZERO } };

    for (; ticks > 0; ticks--) {
        vrx_two_step(&g_two, in);
    }
}

VRX_TEST(two_grid)
{
    const vrx_race *r = &g_two.race;

    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_TEST) > 0);
    vrx_two_start(&g_two, VRX_CIRCUIT_TEST, 0, 2);
    VRX_ASSERT(r->car_count == 6 && r->player.vehicle.car == 0 &&
               g_two.second.vehicle.car == 2);
    VRX_CHECK(r->position[1] == 5 && r->position[0] == 6,
              "both at the back, the second just ahead");
    step((int)VRX_RACE_COUNTDOWN_TICKS / 2, VRX_ONE, VRX_ONE);
    VRX_CHECK(vrx_race_countdown(r) > 0 &&
                  g_two.second.vehicle.gear == VRX_ONE,
              "both held on the grid");
    /* The buggy circuit gives both a buggy. */
    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_SIDEWINDER) > 0);
    vrx_two_start(&g_two, VRX_CIRCUIT_SIDEWINDER, 0, 1);
    VRX_CHECK(r->player.vehicle.car == VRX_CAR_BUGGY &&
                  g_two.second.vehicle.car == VRX_CAR_BUGGY, "buggies");
}

VRX_TEST(two_drive_apart)
{
    fx32 z0, z1;

    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_TEST) > 0);
    vrx_two_start(&g_two, VRX_CIRCUIT_TEST, 0, 0);
    step((int)VRX_RACE_COUNTDOWN_TICKS + 1, VRX_ZERO, VRX_ZERO);
    z0 = g_two.race.player.vehicle.position[2];
    z1 = g_two.second.vehicle.position[2];
    step(120, VRX_ZERO, VRX_ONE);
    VRX_CHECK(g_two.second.vehicle.position[2] - z1 > 5 * VRX_ONE,
              "the second drives with its own input");
    VRX_CHECK(g_two.race.player.vehicle.position[2] - z0 < VRX_ONE / 2 &&
                  g_two.race.player.vehicle.position[2] - z0 > -VRX_ONE / 2,
              "the first stands");
    VRX_CHECK(g_two.race.player.tick == g_two.second.tick, "one clock");
    VRX_CHECK(memcmp(vrx_race_body(&g_two.race, 1), &g_two.second.vehicle,
                     sizeof g_two.second.vehicle) == 0,
              "the others see it where it is");
}

VRX_TEST(two_touch)
{
    int i, touched = 0;
    fx32 before;

    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_TEST) > 0);
    vrx_two_start(&g_two, VRX_CIRCUIT_TEST, 0, 0);
    step((int)VRX_RACE_COUNTDOWN_TICKS + 1, VRX_ZERO, VRX_ZERO);
    /* The first right behind the second, going faster. */
    g_two.race.player.vehicle.position[0] = g_two.second.vehicle.position[0];
    g_two.race.player.vehicle.position[2] =
        g_two.second.vehicle.position[2] - 5 * VRX_ONE;
    g_two.race.player.vehicle.velocity[2] = 8 * VRX_ONE;
    before = g_two.second.vehicle.velocity[2];
    for (i = 0; i < 60 && !touched; i++) {
        step(1, VRX_ZERO, VRX_ZERO);
        touched = g_two.race.contact[0] && g_two.race.contact[1];
    }
    VRX_ASSERT(touched);
    VRX_CHECK(g_two.second.vehicle.velocity[2] > before + VRX_ONE,
              "pushed on");
}

VRX_TEST(two_end)
{
    vrx_race *r = &g_two.race;
    vrx_hud_race hud;

    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_TEST) > 0);
    vrx_two_start(&g_two, VRX_CIRCUIT_TEST, 0, 1);
    step((int)VRX_RACE_COUNTDOWN_TICKS + 100, VRX_ZERO, VRX_ZERO);
    VRX_ASSERT(!vrx_two_over(&g_two) && !vrx_two_finished(&g_two));
    r->finish_place[1] = 1;
    r->finish_tick[1] = r->player.tick;
    vrx_two_swapped(&g_two, &g_view);
    vrx_hud_race_get(&hud, &g_view);
    VRX_CHECK(g_view.phase == VRX_RACE_FINISHED &&
                  strcmp(hud.banner_text, "FINISHED P1") == 0,
              "the second sees it has finished");
    VRX_CHECK(r->phase == VRX_RACE_RUNNING, "the first races on");
    r->player.tick += VRX_TWO_WAIT_TICKS - 1;
    VRX_CHECK(!vrx_two_over(&g_two), "waiting for the first");
    r->player.tick++;
    VRX_CHECK(vrx_two_over(&g_two), "not for ever");
    r->finish_place[0] = 2;
    r->finish_tick[0] = r->player.tick;
    VRX_CHECK(vrx_two_finished(&g_two) && !vrx_two_over(&g_two),
              "both: a moment to read it");
    r->player.tick += VRX_TWO_OVER_TICKS;
    VRX_CHECK(vrx_two_over(&g_two), "then the result");
}

static int press(vrx_menu *m, const char *keys)
{
    int started = 0;

    for (; *keys != '\0'; keys++) {
        vrx_menu_input in;

        memset(&in, 0, sizeof in);
        in.up = *keys == 'u';
        in.down = *keys == 'd';
        in.right = *keys == 'r';
        in.confirm = *keys == 'a';
        in.back = *keys == 'b';
        started = vrx_menu_update(m, &in);
    }
    return started;
}

VRX_TEST(two_menu)
{
    static vrx_menu_draw items[VRX_MENU_MAX_DRAW];
    vrx_menu m;
    int i, n;

    vrx_menu_init(&m, 0, 0);
    press(&m, "d");
    VRX_CHECK(m.cursor == VRX_MENU_ARCADE, "greyed out without the mode");
    vrx_menu_set_two_players(&m, 1);
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_CAR && m.two_players);
    press(&m, "ra");
    VRX_ASSERT(m.screen == VRX_MENU_CAR_2 && m.car == 1 && m.cursor == 1);
    press(&m, "rra"); /* the buggy, against a saloon */
    VRX_ASSERT(m.screen == VRX_MENU_CIRCUIT && m.car2 == VRX_CAR_BUGGY);
    press(&m, "rr");
    VRX_CHECK(m.cursor == VRX_CIRCUIT_MAPLE_VALLEY,
              "no Sidewinder: one car cannot race it");
    press(&m, "b");
    VRX_CHECK(m.screen == VRX_MENU_CAR_2 && m.cursor == VRX_CAR_BUGGY,
              "back to the second car");
    press(&m, "b");
    VRX_CHECK(m.screen == VRX_MENU_CAR, "and the first");
    VRX_ASSERT(press(&m, "aaaaa") == 1);
    VRX_ASSERT(m.screen == VRX_MENU_START && m.two_players);

    vrx_menu_init(&m, 0, 0);
    vrx_menu_set_two_players(&m, 1);
    vrx_menu_two_result(&m, 4, 2, 6);
    n = vrx_menu_layout(&m, 352, 240, items);
    for (i = 0; i < n; i++) {
        if (items[i].kind == VRX_MENU_TEXT &&
            strcmp(items[i].text, "PLAYER 2 WINS") == 0) {
            break;
        }
    }
    VRX_CHECK(i < n, "says who won");
    VRX_ASSERT(press(&m, "a") == 1 && m.two_players);
    vrx_menu_two_result(&m, 1, 2, 6);
    press(&m, "da");
    VRX_ASSERT(m.screen == VRX_MENU_MAIN);
    press(&m, "ua");
    VRX_CHECK(m.screen == VRX_MENU_CAR && !m.two_players, "arcade: alone");
}

const vrx_test_case vrx_two_tests[] = {
    { "two players: grid", two_grid },
    { "two players: own input", two_drive_apart },
    { "two players: contact", two_touch },
    { "two players: end of the race", two_end },
    { "two players: menus", two_menu },
};
const int vrx_two_count =
    (int)(sizeof vrx_two_tests / sizeof vrx_two_tests[0]);
