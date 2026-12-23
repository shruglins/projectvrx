/* Suite 29: night races (D-NGT-1..5): the lights, the light at the corners of
 * the Saturn's quads against the shape of the beam, and the PC picture. */

#include "test_harness.h"

#include <math.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_road_quads.h"
#include "math/fx_trig.h"
#include "world/vrx_circuits.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

#define M(x) ((fx32)((x) * 65536.0))

static uint8_t g_fb[2][VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * 3];
static vrx_quad g_quads[1400];

static void load(int circuit, int night)
{
    const vrx_circuit *c = vrx_circuit_get(circuit);

    vrx_circuit_load(circuit);
    vrx_road_quads_init();
    vrx_road_marks_init_circuit(c->road_marks, c->features, c->feature_count);
    vrx_night_init(circuit);
    vrx_night_set(night);
}

static vrx_render_scene car_at(double x, double z, fx_turn yaw, uint32_t tick)
{
    vrx_render_scene s;

    memset(&s, 0, sizeof s);
    s.car_position[0] = M(x);
    s.car_position[1] = M(0.5);
    s.car_position[2] = M(z);
    s.car_yaw = yaw;
    s.sim_tick = tick;
    return s;
}

/* Light at a point of the world for this camera. */
static unsigned level_at(const vrx_view *view, double x, double y, double z)
{
    vrx_quad_list list;
    vrx_view_vertex v;

    vrx_view_point(view, M(x), M(y), M(z), &v);
    vrx_night_reach_all(&list);
    return vrx_night_level(list.lights, &v);
}

/* A camera behind a car at the origin that faces +Z, on any slope or zoom. */
static void camera(vrx_view *view, double pitch, double zoom)
{
    vrx_render_scene s;

    memset(&s, 0, sizeof s);
    s.camera_position[0] = M(3);
    s.camera_position[1] = M(4);
    s.camera_position[2] = M(-8);
    s.camera_yaw = (fx_turn)(65536 - 1500);
    s.camera_pitch = (fx_turn)(int)pitch;
    s.camera_zoom = M(zoom);
    vrx_view_set(view, &s);
    vrx_night_view(view);
}

VRX_TEST(night_beam_shape)
{
    static const double setup[3][2] = { { 0, 0 }, { -2500, 0 }, { -900, 3 } };
    vrx_render_scene me = car_at(0, 0, 0, 1);
    int i;

    load(VRX_CIRCUIT_TRIAL_MOUNTAIN, 1); /* no lamps */
    vrx_night_cars(&me, NULL, 0, 0);
    for (i = 0; i < 3; i++) {
        vrx_view view;

        camera(&view, setup[i][0], setup[i][1]);
        VRX_CHECK(level_at(&view, 0, 0, 9) == 15, "full 7 m ahead");
        VRX_CHECK(level_at(&view, 0, 0, -3) == 0, "dark behind the car");
        VRX_CHECK(level_at(&view, 0, 0, 40) == 0, "dark beyond the beam");
        VRX_CHECK(level_at(&view, 9, 0, 9) == 0, "dark beside it");
        VRX_CHECK(level_at(&view, 0, 0, 25) > 2 &&
                      level_at(&view, 0, 0, 25) < 10, "dimmer far away");
        VRX_CHECK(level_at(&view, 5, 0, 15) == level_at(&view, -5, 0, 15),
                  "the same on both sides");
        VRX_CHECK(level_at(&view, 0, 5, 9) == 0, "not in the tree tops");
        VRX_CHECK(level_at(&view, 0, -4, 9) == 0, "not under a bridge");
        VRX_CHECK(level_at(&view, 0, 2.5, 9) > 3 &&
                      level_at(&view, 0, 2.5, 9) < 13, "fades with height");
    }
    vrx_night_set(0);
}

VRX_TEST(night_two_nearest_cars)
{
    vrx_render_scene me = car_at(0, 0, 0, 1), opp[5];
    const vrx_night_light *l;
    int i, n, jumps = 0, before[2] = { 256, 256 };

    load(VRX_CIRCUIT_TRIAL_MOUNTAIN, 1);
    for (i = 0; i < 5; i++) {
        opp[i] = car_at(4, 10.0 * (i + 1), 0, 1);
    }
    vrx_night_cars(&me, opp, 5, 0);
    n = vrx_night_lights(&l);
    VRX_ASSERT(n == 3);
    VRX_CHECK(l[0].pos[2] == M(2) && l[0].gain == 256, "the player's");
    VRX_CHECK(l[1].pos[2] == M(12) && l[2].pos[2] == M(22) &&
                  l[1].gain == 256 && l[2].gain == 256,
              "and the two nearest, at once in the first picture");

    /* The nearest drops back behind the others: its light fades out, then
     * the next one's fades in. */
    opp[0].car_position[2] = M(60);
    for (i = 2; i < 60; i++) {
        me.sim_tick = (uint32_t)i;
        vrx_night_cars(&me, opp, 5, 0);
        n = vrx_night_lights(&l);
        if (n == 3 && l[1].gain - before[0] > 32) {
            jumps++;
        }
        before[0] = n == 3 ? l[1].gain : 0;
    }
    VRX_ASSERT(n == 3);
    VRX_CHECK(jumps == 0, "no light jumps on");
    VRX_CHECK(l[1].pos[2] == M(32) && l[1].gain == 256, "the third car's");

    vrx_night_cars(&me, opp, 5, 1);
    VRX_CHECK(vrx_night_lights(&l) == 0 && vrx_night_floor() > 0,
              "whole-circuit cameras: no beams, more light");
    vrx_night_set(0);
    VRX_CHECK(vrx_night_lights(&l) == 0, "none by day");
}

VRX_TEST(night_lamps_placed)
{
    static const int count[VRX_CIRCUIT_COUNT] = { 4, 0, 0, 2, 0, 0 };
    int c, i, k;

    for (c = 0; c < VRX_CIRCUIT_COUNT; c++) {
        const vrx_track_segment *segs;
        const vrx_night_lamp *l;
        const vrx_scenery *scn;
        int segments, n;

        load(c, 1);
        VRX_CHECK(vrx_night_circuit(c) ==
                      (c == VRX_CIRCUIT_TEST || c == VRX_CIRCUIT_MAPLE_VALLEY ||
                       c == VRX_CIRCUIT_TRIAL_MOUNTAIN),
                  "asphalt circuits only");
        segs = vrx_track_segments();
        scn = vrx_scenery_get();
        segments = vrx_track_get()->header.segment_count;
        n = vrx_night_lamps(&l);
        VRX_ASSERT(n == count[c]);
        for (i = 0; i < n; i++) {
            for (k = 0; k < segments; k++) {
                float dx = fx32_to_float(l[i].foot[0] - segs[k].center[0]);
                float dz = fx32_to_float(l[i].foot[2] - segs[k].center[2]);
                float reach = fx32_to_float((segs[k].width >> 1) +
                                            segs[k].barrier);

                VRX_CHECK(sqrtf(dx * dx + dz * dz) > reach + 0.3f,
                          "every post is behind the barrier");
            }
            for (k = 0; k < scn->tree_count; k++) {
                float dx = fx32_to_float(l[i].foot[0] - scn->tree[k].x);
                float dz = fx32_to_float(l[i].foot[2] - scn->tree[k].z);

                VRX_CHECK(sqrtf(dx * dx + dz * dz) > 1.6f, "and in no tree");
            }
        }
    }
    vrx_night_set(0);
}

VRX_TEST(night_colours)
{
    uint8_t dark[3], lit[3], day[3];

    vrx_color_word_rgb(VRX_COLOR_ROAD, day);
    vrx_night_rgb(VRX_COLOR_ROAD, 0, dark);
    vrx_night_rgb(VRX_COLOR_ROAD, VRX_NIGHT_FULL, lit);
    VRX_CHECK(dark[0] > 10 && dark[0] < day[0] / 4 && dark[2] > dark[0],
              "the unlit road just shows, bluish");
    VRX_CHECK(lit[0] > day[0] && lit[2] < lit[0], "in the beam bright, warm");
    vrx_color_word_rgb(VRX_COLOR_TAIL_LIGHT, day);
    vrx_night_rgb(VRX_COLOR_WORD(VRX_COLOR_TAIL_LIGHT, 5), 0, dark);
    VRX_CHECK(memcmp(day, dark, 3) == 0, "tail lights glow");
}

static long sum_of(const uint8_t *fb, int x0, int x1, int y0, int y1)
{
    long sum = 0;
    int x, y, k;

    for (y = y0; y < y1; y++) {
        for (x = x0; x < x1; x++) {
            for (k = 0; k < 3; k++) {
                sum += fb[(y * VRX_RENDER_WIDTH + x) * 3 + k];
            }
        }
    }
    return sum;
}

/* The start of a race on each circuit: both backends' pictures. */
VRX_TEST(night_race_pictures)
{
    static const int circuit[3] = { VRX_CIRCUIT_TEST, VRX_CIRCUIT_MAPLE_VALLEY,
                                    VRX_CIRCUIT_TRIAL_MOUNTAIN };
    static vrx_race race;
    int c, i, k;

    for (c = 0; c < 3; c++) {
        vrx_render_scene s, opp[VRX_RACE_MAX_OPPONENTS];
        vrx_car_spin spin, opp_spin[VRX_RACE_MAX_OPPONENTS];
        vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };
        vrx_chase_camera cam;
        vrx_quad_list list;
        vrx_view view;
        int lit = 0, day, n;

        load(circuit[c], 1);
        memset(&s, 0, sizeof s);
        memset(&spin, 0, sizeof spin);
        memset(opp, 0, sizeof opp);
        memset(opp_spin, 0, sizeof opp_spin);
        vrx_chase_camera_reset(&cam);
        vrx_race_start(&race, 6, 5, 3);
        for (i = 0; i < 600; i++) {
            vrx_determinism_drive(&race.player, &in);
            vrx_race_step(&race, &in);
            vrx_scene_set_car(&s, &race.player);
            vrx_chase_camera_update(&cam, &race.player, &s);
        }
        s.draw_ground = s.draw_track = s.draw_scenery = s.flat_shading = 1;
        n = race.car_count - 1;
        for (i = 0; i < n; i++) {
            vrx_scene_set_body(&opp[i], vrx_race_body(&race, i + 1),
                               race.player.tick);
            opp[i].flat_shading = 1;
        }

        vrx_night_cars(&s, opp, n, 0);
        vrx_view_set(&view, &s);
        vrx_night_view(&view);
        vrx_quad_list_init(&list, g_quads, 1400);
        vrx_night_stars_add(&list, &view);
        VRX_CHECK(list.count > 5 && list.count < 60, "some stars");
        vrx_road_marks_both_ways(0);
        vrx_road_quads_add(&list, &view, race.player.track_hint);
        vrx_road_marks_quads_add(&list, &view, race.player.track_hint);
        vrx_object_quads_set_opponents(opp, opp_spin, n);
        vrx_object_quads_add(&list, &view, &s, &spin, race.player.track_hint);
        VRX_CHECK(list.dropped == 0 && list.count < 700, "quads at night");
        for (i = 0; i < list.count; i++) {
            lit += g_quads[i].light != 0;
        }
        VRX_CHECK(lit > 40 && lit < list.count * 4 / 5, "part of it lit");

        vrx_render_init(NULL);
        vrx_render_set_opponents(opp, n);
        vrx_render_frame(&s, g_fb[0], NULL);
        vrx_night_set(0);
        vrx_render_frame(&s, g_fb[1], NULL);
        VRX_CHECK(sum_of(g_fb[0], 0, 640, 0, 100) * 5 <
                      sum_of(g_fb[1], 0, 640, 0, 100), "a dark sky");
        VRX_CHECK(sum_of(g_fb[0], 0, 640, 0, 480) * 5 <
                      sum_of(g_fb[1], 0, 640, 0, 480) * 3 &&
                      sum_of(g_fb[0], 0, 640, 250, 480) * 5 >
                          sum_of(g_fb[1], 0, 640, 250, 480) * 2,
                  "darker, with the road lit");

        /* By day not one quad changes. */
        vrx_quad_list_init(&list, g_quads, 1400);
        vrx_night_stars_add(&list, &view);
        vrx_road_quads_add(&list, &view, race.player.track_hint);
        day = list.count;
        for (k = i = 0; i < day; i++) {
            k += g_quads[i].color == VRX_COLOR_GROUND ||
                 g_quads[i].color == VRX_COLOR_STAR;
        }
        VRX_CHECK(k == 0, "no stars or verges by day");
        vrx_object_quads_set_opponents(NULL, NULL, 0);
        vrx_render_set_opponents(NULL, 0);
    }
}

/* Leaving out the lights that cannot reach something changes nothing but the
 * time it takes, and no car is lit by its own headlights. */
VRX_TEST(night_lights_in_reach)
{
    vrx_render_scene me = car_at(0, 0, 0, 1), opp[2];
    vrx_quad_list list;
    vrx_view view;
    int i, k, none = 0, lit = 0, wrong = 0;

    load(VRX_CIRCUIT_TRIAL_MOUNTAIN, 1);
    opp[0] = car_at(4, 12, 1200, 1);
    opp[1] = car_at(-3, 25, 64000, 1);
    vrx_night_cars(&me, opp, 2, 0);
    for (k = 0; k < 2; k++) {
        camera(&view, k ? -2500 : 0, k ? 2 : 0);
        for (i = 0; i < 1600; i++) {
            vrx_view_vertex v;
            unsigned all, few;

            vrx_view_point(&view, M(i % 40 - 20), M(i % 3),
                           M(i / 40 * 2 - 10), &v);
            vrx_night_reach_all(&list);
            all = vrx_night_level(list.lights, &v);
            none += vrx_night_reach(&list, v.x - M(1), v.x + M(1),
                                    v.z - M(1), v.z + M(1),
                                    VRX_NIGHT_NOBODY) == 0;
            few = vrx_night_level(list.lights, &v);
            wrong += all != few;
            lit += all > 0;
        }
    }
    VRX_CHECK(wrong == 0, "the same light");
    VRX_CHECK(none > 800 && lit > 200, "most of it is out of reach");
    VRX_CHECK(vrx_night_reach(&list, -M(99), M(99), -M(99), M(99), 0) == 2 &&
                  vrx_night_reach(&list, -M(99), M(99), -M(99), M(99),
                                  VRX_NIGHT_NOBODY) == 3,
              "not the car's own headlights");
    vrx_night_set(0);
    vrx_night_reach_all(&list);
    VRX_CHECK(list.lights == 0 && vrx_night_unlit == 0, "none by day");
}

const vrx_test_case vrx_night_tests[] = {
    { "night: the beam", night_beam_shape },
    { "night: the two nearest cars", night_two_nearest_cars },
    { "night: lights in reach", night_lights_in_reach },
    { "night: lamp posts", night_lamps_placed },
    { "night: colours", night_colours },
    { "night: pictures", night_race_pictures },
};
const int vrx_night_count =
    (int)(sizeof vrx_night_tests / sizeof vrx_night_tests[0]);
