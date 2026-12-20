#include "test_harness.h"

#include <string.h>

#include "ai/vrx_line.h"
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
#include "math/fx_vec3.h"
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


/* ---- S5-2: racing and overtaking lines ------------------------------ */

static fx32 absf(fx32 x)
{
    return x < 0 ? -x : x;
}

VRX_TEST(line_on_the_road_and_smooth)
{
    const vrx_track_segment *segs;
    int n, i, line, inside = 1, smooth = 1;

    track_setup();
    n = vrx_line_init();
    segs = vrx_track_segments();
    VRX_CHECK(n == 256 && vrx_line_count() == 256, "line per segment");
    for (line = 0; line < VRX_LINE_COUNT; line++) {
        for (i = 0; i < n; i++) {
            fx32 o = vrx_line_offset(line, i);
            fx32 d = vrx_line_offset(line, i + 1) - o;

            inside &= absf(o) <= segs[i].width / 2 - VRX_LINE_EDGE;
            smooth &= absf(d) < VRX_HALF;
        }
    }
    VRX_CHECK(inside, "both lines 1.5 m inside the road edge");
    VRX_CHECK(smooth, "no step over 0.5 m between segments");
    VRX_CHECK(vrx_line_offset(0, -1) == vrx_line_offset(0, 255) &&
                  vrx_line_offset(0, 256) == vrx_line_offset(0, 0),
              "segment index wraps");
}

/* Circuit v1 turns left: out wide on the straights, in at the apex; the
 * overtaking line runs well inside the racing line in both places. */
VRX_TEST(line_shape_on_circuit_v1)
{
    static const int straight[2] = { 0, 128 }, apex[2] = { 64, 192 };
    int k;

    track_setup();
    vrx_line_init();
    for (k = 0; k < 2; k++) {
        fx32 rs = vrx_line_offset(VRX_LINE_RACING, straight[k]);
        fx32 ra = vrx_line_offset(VRX_LINE_RACING, apex[k]);

        VRX_CHECK(rs > 3 * VRX_ONE, "racing line wide on the straight");
        VRX_CHECK(ra < -4 * VRX_ONE, "racing line inside at the apex");
        VRX_CHECK(rs - vrx_line_offset(VRX_LINE_OVERTAKE, straight[k]) >
                      3 * VRX_ONE,
                  "overtaking line 3 m inside on the straight");
        VRX_CHECK(vrx_line_offset(VRX_LINE_OVERTAKE, apex[k]) - ra >
                      3 * VRX_ONE,
                  "overtaking line 3 m wide at the apex");
    }
}

VRX_TEST(line_speeds)
{
    int n, i, line, ok = 1, brake = 1;

    track_setup();
    n = vrx_line_init();
    for (line = 0; line < VRX_LINE_COUNT; line++) {
        for (i = 0; i < n; i++) {
            fx32 v = vrx_line_speed(line, i), w = vrx_line_speed(line, i + 1);
            fx32 a[2], b[2];
            fx_vec3 d;

            ok &= v > 10 * VRX_ONE && v <= VRX_LINE_V_TOP;
            vrx_line_point(i, line ? VRX_ONE : 0, a);
            vrx_line_point(i + 1, line ? VRX_ONE : 0, b);
            d.x = b[0] - a[0];
            d.y = 0;
            d.z = b[1] - a[1];
            /* v^2 <= w^2 + 2 a ds, with 1 % slack for rounding. */
            brake &= (int64_t)v * v <=
                     ((int64_t)w * w +
                      (int64_t)2 * VRX_LINE_A_BRAKE * fx_vec3_len(d)) /
                         100 * 101;
        }
    }
    VRX_CHECK(ok, "speeds between 10 m/s and the top speed");
    VRX_CHECK(brake, "every slowdown reachable at the braking limit");
    VRX_CHECK(vrx_line_speed(0, 64) < 20 * VRX_ONE &&
                  vrx_line_speed(0, 64) > 15 * VRX_ONE,
              "40 m curve taken at 15-20 m/s");
    VRX_CHECK(vrx_line_speed(0, 120) == VRX_LINE_V_TOP,
              "top speed down the straight");
}

VRX_TEST(line_sqrt)
{
    VRX_CHECK(vrx_line_sqrt(4 * VRX_ONE) == 2 * VRX_ONE, "sqrt 4");
    VRX_CHECK(vrx_line_sqrt(2 * VRX_ONE) == 92681, "sqrt 2 rounded down");
    VRX_CHECK(vrx_line_sqrt(0) == 0 && vrx_line_sqrt(-5) == 0, "sqrt <= 0");
    VRX_CHECK(vrx_line_sqrt(VRX_INT32_MAX_FX) == 11863283, "sqrt of max");
}

const vrx_test_case vrx_race_tests[] = {
    { "race: one car is the old game", race_one_car_is_the_old_game },
    { "race: six cars, opponents parked", race_six_cars_parked },
    { "race: opponents drawn on both backends", race_opponents_drawn },
    { "line: on the road and smooth", line_on_the_road_and_smooth },
    { "line: shape on circuit v1", line_shape_on_circuit_v1 },
    { "line: target speeds", line_speeds },
    { "line: integer square root", line_sqrt },
};
const int vrx_race_count = (int)(sizeof vrx_race_tests / sizeof vrx_race_tests[0]);
