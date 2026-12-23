/* Suite: blob shadows (D-SHD-1): where the shadow of a car lies, and the
 * pixels the PC darkens for it. */

#include "test_harness.h"

#include <string.h>

#include "ai/vrx_race.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_shadow.h"
#include "world/vrx_circuits.h"
#include "world/vrx_track.h"
#include "world/vrx_weather.h"

#define M(x) ((fx32)((x) * 65536.0))

static uint8_t g_fb[2][VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * 3];
static vrx_race g_race;

static void load(int circuit)
{
    const vrx_circuit *c = vrx_circuit_get(circuit);

    vrx_weather_set(VRX_WEATHER_DRY);
    vrx_circuit_load(circuit);
    vrx_road_marks_init_circuit(c->road_marks, c->features, c->feature_count);
    vrx_night_init(circuit);
    vrx_night_set(0);
}

static fx32 off(fx32 a, fx32 b)
{
    return a > b ? a - b : b - a;
}

VRX_TEST(shadow_height_and_light)
{
    vrx_render_scene car;
    vrx_shadow low, high;

    load(VRX_CIRCUIT_TEST);
    memset(&car, 0, sizeof car);
    car.car_yaw = 16384; /* nose toward +X */
    car.car_position[1] = vrx_car_model_get(0)->cg_height;
    vrx_shadow_car(&low, &car, 0);
    VRX_CHECK(low.center[1] == 0 && low.strength == VRX_SHADOW_DAY,
              "on the flat ground, full strength");
    VRX_CHECK(low.half_length > 2 * low.half_width && low.half_length < M(3),
              "as long as a car");
    {
        fx32 c[VRX_SHADOW_CORNERS][3];

        vrx_shadow_corners(&low, c);
        VRX_CHECK(c[0][0] > M(1.8) && off(c[0][2], 0) < M(1),
                  "along the heading");
    }
    car.car_position[1] += M(2);
    vrx_shadow_car(&high, &car, 0);
    VRX_CHECK(high.center[1] == 0, "stays on the ground in a jump");
    VRX_CHECK(high.half_width < low.half_width &&
                  high.strength < low.strength && high.strength > 0,
              "smaller and fainter");
    car.car_position[1] += M(50);
    vrx_shadow_car(&high, &car, 0);
    VRX_CHECK(high.half_width > 0 && high.strength > 0, "never inside out");
    vrx_night_set(1);
    vrx_shadow_car(&high, &car, 0);
    VRX_CHECK(vrx_shadow_strength() < VRX_SHADOW_DAY, "weaker at night");
    vrx_night_set(0);
}

/* On every circuit, over and under every other road. */
VRX_TEST(shadow_on_own_road)
{
    int id, i, wrong = 0, levels = 0;

    for (id = 0; id < VRX_CIRCUIT_COUNT; id++) {
        const vrx_track_segment *seg;
        int n;

        load(id);
        seg = vrx_track_segments();
        n = vrx_track_get()->header.segment_count;
        for (i = 0; i < n; i++) {
            vrx_render_scene car;
            vrx_shadow s;

            memset(&car, 0, sizeof car);
            memcpy(car.car_position, seg[i].center, sizeof car.car_position);
            car.car_position[1] += vrx_car_model_get(0)->cg_height;
            vrx_shadow_car(&s, &car, i);
            wrong += off(vrx_shadow_height(&s, seg[i].center[0],
                                           seg[i].center[2]),
                         seg[i].center[1]) > M(0.35);
            levels += seg[i].center[1] > M(3);
        }
    }
    VRX_CHECK(wrong == 0, "on the road the car is on");
    VRX_CHECK(levels > 0, "bridges were among them");
}

/* What the shadows change in a picture of the grid, chase and from above. */
VRX_TEST(shadow_pixels)
{
    static vrx_render_scene opp[VRX_RACE_MAX_OPPONENTS];
    static vrx_shadow shadow[VRX_RACE_MAX_CARS];
    static const int circuits[] = { VRX_CIRCUIT_TEST, VRX_CIRCUIT_OFFROAD_8,
                                    VRX_CIRCUIT_TRIAL_MOUNTAIN };
    vrx_render_scene me;
    unsigned c;
    int i, k, view;

    vrx_render_init(NULL);
    for (c = 0; c < 3; c++) {
        load(circuits[c]);
        vrx_race_start(&g_race, 6, 5, 1);
        memset(&me, 0, sizeof me);
        vrx_scene_set_body(&me, vrx_race_body(&g_race, 0), 0);
        me.draw_ground = me.draw_track = me.draw_scenery = 1;
        me.flat_shading = 1;
        for (i = 1; i < 6; i++) {
            memset(&opp[i - 1], 0, sizeof opp[0]);
            vrx_scene_set_body(&opp[i - 1], vrx_race_body(&g_race, i), 0);
            opp[i - 1].flat_shading = 1;
        }
        for (i = 0; i < 6; i++) {
            vrx_shadow_car(&shadow[i], i ? &opp[i - 1] : &me,
                           vrx_race_segment(&g_race, i));
        }
        vrx_render_set_opponents(opp, 5);
        for (view = 0; view < 2; view++) {
            int darker = 0, lighter = 0;

            me.camera_follow = view == 0;
            me.camera_look_at = 1;
            memcpy(me.camera_target, me.car_position, sizeof me.camera_target);
            memcpy(me.camera_position, me.car_position,
                   sizeof me.camera_position);
            me.camera_position[1] += M(25);
            me.camera_position[2] -= M(4);
            vrx_render_set_shadows(NULL, 0);
            vrx_render_frame(&me, g_fb[0], NULL);
            vrx_render_set_shadows(shadow, 6);
            vrx_render_frame(&me, g_fb[1], NULL);
            for (k = 0; k < (int)sizeof g_fb[0]; k++) {
                darker += g_fb[1][k] < g_fb[0][k];
                lighter += g_fb[1][k] > g_fb[0][k];
            }
            VRX_CHECK(darker > 1000, "shadows show");
            VRX_CHECK(darker < (int)sizeof g_fb[0] / 8, "round the cars only");
            VRX_CHECK(lighter == 0, "nothing gets lighter");
        }
    }
    vrx_render_set_shadows(NULL, 0);
    vrx_render_set_opponents(NULL, 0);
    load(VRX_CIRCUIT_TEST);
}

const vrx_test_case vrx_shadow_tests[] = {
    { "shadow: height and light", shadow_height_and_light },
    { "shadow: on the car's own road", shadow_on_own_road },
    { "shadow: pixels", shadow_pixels },
};
const int vrx_shadow_count =
    (int)(sizeof vrx_shadow_tests / sizeof vrx_shadow_tests[0]);
