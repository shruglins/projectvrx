#include "test_harness.h"

#include <string.h>

#include "ai/vrx_opponent.h"
#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "core/vrx_sim.h"
#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_road_quads.h"
#include "graphics/vrx_scene.h"
#include "math/fx_trig.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_lap.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

/* Race tests (suite 18, S5): several cars, lines, opponents, contact,
 * grid and positions (D-S5-13..18). */

static vrx_race g_race;

static void track_setup(void)
{
    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
}

/* ---- S5-1: several cars --------------------------------------------- */

/* A race of one car is the S4 game: same state and lap, bit for bit. */
VRX_TEST(race_one_car_is_the_old_game)
{
    vrx_sim_state sim;
    vrx_lap_state lap;
    uint32_t t;
    int same = 1;

    track_setup();
    vrx_sim_reset(&sim);
    vrx_lap_init(&lap);
    vrx_race_init(&g_race, 1);
    for (t = 0; t < 1200; t++) {
        vrx_sim_input in;

        vrx_determinism_drive(&sim, &in);
        vrx_sim_step(&sim, &in);
        vrx_lap_update(&lap, sim.vehicle.position, sim.tick);
        vrx_determinism_drive(&g_race.player, &in);
        vrx_race_step(&g_race, &in);
        same &= vrx_state_hash(&sim) == vrx_state_hash(&g_race.player);
    }
    VRX_CHECK(same, "player state as without the race");
    VRX_CHECK(memcmp(&lap, &g_race.lap[0], sizeof lap) == 0,
              "player lap as without the race");
    VRX_CHECK(vrx_race_tick(&g_race) == 1200, "race tick is the player's");
    VRX_CHECK(vrx_race_body(&g_race, 1) == NULL, "no car 1");
}

/* Six cars, opponents parked: the player is still unchanged, the parked
 * cars do not move and every car has its own lap state. */
VRX_TEST(race_six_cars_parked)
{
    vrx_sim_state sim;
    uint32_t t;
    int i, still = 1;

    track_setup();
    vrx_sim_reset(&sim);
    vrx_race_init(&g_race, 6);
    for (i = 1; i < 6; i++) {
        /* On the far straight (x = -80), facing -Z. */
        vrx_opponent_place(&g_race.opponent[i - 1], fx32_from_int(-80),
                           fx32_from_int(40 - 10 * i), (fx_turn)32768);
    }
    for (t = 0; t < 600; t++) {
        vrx_sim_input in;

        vrx_determinism_drive(&sim, &in);
        vrx_sim_step(&sim, &in);
        vrx_race_step(&g_race, &in);
    }
    VRX_CHECK(vrx_state_hash(&sim) == vrx_state_hash(&g_race.player),
              "player unchanged by parked cars");
    for (i = 1; i < 6; i++) {
        const vrx_vehicle_state *b = vrx_race_body(&g_race, i);

        still &= b != NULL && b->position[0] == fx32_from_int(-80) &&
                 b->position[2] == fx32_from_int(40 - 10 * i);
        still &= g_race.lap[i].phase == VRX_LAP_WAITING;
    }
    VRX_CHECK(still, "parked cars stay put, lap clocks wait");
    VRX_CHECK(g_race.lap[0].phase == VRX_LAP_RUNNING,
              "player's clock runs");
    VRX_CHECK(vrx_race_segment(&g_race, 3) > 100 &&
                  vrx_race_segment(&g_race, 3) < 156,
              "car 3 found on the far straight");
}

/* Opponent cars reach both backends in their own colours. */
static uint8_t g_fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                    VRX_RENDER_BYTES_PER_PIXEL];

VRX_TEST(race_opponents_drawn)
{
    static vrx_render_scene opp[2];
    static vrx_car_spin spin[2];
    static vrx_quad storage[700];
    vrx_render_scene scene;
    vrx_quad_list list;
    vrx_view view;
    vrx_opponent o;
    vrx_sim_state sim;
    int px[2] = { 0, 0 }, qx[2] = { 0, 0 };
    size_t i;
    int k;

    track_setup();
    vrx_scenery_init();
    vrx_render_init(NULL);
    vrx_sim_reset(&sim);
    memset(&scene, 0, sizeof scene);
    vrx_scene_set_car(&scene, &sim);
    scene.draw_ground = 1;
    scene.draw_track = 1;
    scene.draw_scenery = 1;
    scene.camera_follow = 0;
    scene.camera_look_at = 1;
    scene.camera_position[1] = fx32_from_int(3);
    scene.camera_position[2] = fx32_from_int(-8);
    scene.camera_target[2] = fx32_from_int(10);
    for (k = 0; k < 2; k++) {
        vrx_opponent_reset(&o);
        vrx_opponent_place(&o, fx32_from_int(k ? 3 : -3),
                           fx32_from_int(12 + 8 * k), 0);
        memset(&opp[k], 0, sizeof opp[k]);
        vrx_scene_set_body(&opp[k], &o.body, 0);
    }

    vrx_render_set_opponents(opp, 2);
    vrx_render_frame(&scene, g_fb, NULL);
    for (i = 0; i < sizeof g_fb; i += 3) {
        for (k = 0; k < 2; k++) {
            px[k] += memcmp(&g_fb[i], vrx_palette[VRX_COLOR_OPPONENT + k],
                            3) == 0;
        }
    }
    vrx_render_set_opponents(NULL, 0);
    VRX_CHECK(px[0] > 200 && px[1] > 200, "PC: both opponents visible");

    vrx_road_quads_init();
    memset(spin, 0, sizeof spin);
    vrx_quad_list_init(&list, storage, 700);
    vrx_view_set(&view, &scene);
    vrx_object_quads_set_opponents(opp, spin, 2);
    vrx_object_quads_add(&list, &view, &scene, &spin[0], 0);
    vrx_object_quads_set_opponents(NULL, NULL, 0);
    for (i = 0; i < list.count; i++) {
        for (k = 0; k < 2; k++) {
            qx[k] += list.quads[i].color == VRX_COLOR_OPPONENT + k;
        }
    }
    VRX_CHECK(qx[0] >= 3 && qx[1] >= 3, "quads: both opponents drawn");
}

const vrx_test_case vrx_race_tests[] = {
    { "race: one car is the old game", race_one_car_is_the_old_game },
    { "race: six cars, opponents parked", race_six_cars_parked },
    { "race: opponents drawn on both backends", race_opponents_drawn },
};
const int vrx_race_count = (int)(sizeof vrx_race_tests / sizeof vrx_race_tests[0]);
