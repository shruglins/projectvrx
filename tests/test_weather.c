#include "test_harness.h"

#include <string.h>

#include "ai/vrx_race.h"
#include "ai/vrx_replay.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_rain.h"
#include "world/vrx_circuits.h"
#include "world/vrx_track.h"
#include "world/vrx_weather.h"

/* Rain (suite 29, D-RAIN-1..6). Every test leaves the weather dry. */

static vrx_race g_race;
static vrx_replay g_replay;

static void done(void)
{
    vrx_weather_set(VRX_WEATHER_DRY);
    vrx_circuit_load(VRX_CIRCUIT_TEST);
}

VRX_TEST(weather_grip)
{
    int w, s, i;

    VRX_ASSERT(vrx_weather_get() == VRX_WEATHER_DRY);
    for (s = 0; s < VRX_SURFACE_COUNT; s++) {
        fx32 before = vrx_surface_friction[s] + 1;

        for (w = 0; w < VRX_WEATHER_COUNT; w++) {
            vrx_weather_set(w);
            VRX_CHECK(vrx_weather_grip((unsigned)s) < before ||
                          s == VRX_SURFACE_WET_ASPHALT,
                      "less grip the more it rains");
            before = vrx_weather_grip((unsigned)s);
        }
    }
    vrx_weather_set(99);
    VRX_ASSERT(vrx_weather_get() == VRX_WEATHER_DRY);
    vrx_weather_set(VRX_WEATHER_HEAVY);
    for (i = 0; i < VRX_CIRCUIT_COUNT; i++) {
        const vrx_track_segment *seg;
        vrx_track_hit hit;
        fx32 grass[3];

        vrx_circuit_load(i);
        seg = &vrx_track_segments()[5];
        VRX_ASSERT(seg->friction == vrx_weather_grip(seg->surface_type));
        VRX_ASSERT(vrx_track_detect(seg->center, 5, &hit) &&
                   hit.friction == vrx_weather_grip(hit.surface_type));
        memcpy(grass, seg->center, sizeof grass);
        grass[0] += fx32_mul(seg->tangent[2], seg->width);
        grass[2] -= fx32_mul(seg->tangent[0], seg->width);
        VRX_ASSERT(vrx_track_detect(grass, 5, &hit) &&
                   hit.friction == vrx_weather_grip(VRX_SURFACE_GRASS));
    }
    done();
}

/* Second lap of a lone opponent, ticks; *off counts ticks on the grass. */
static uint32_t opponent_lap(int circuit, int weather, int *off)
{
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    uint8_t cars[VRX_RACE_MAX_CARS];
    uint32_t t;

    vrx_weather_set(weather);
    vrx_circuit_load(circuit);
    (void)vrx_circuit_race_cars(circuit, 0, VRX_RACE_MAX_CARS, cars);
    vrx_race_start_cars(&g_race, 2, 1, 3, cars);
    *off = 0;
    for (t = 0; t < 14000 && g_race.lap[1].laps_completed < 2; t++) {
        /* The player's car far away from the road. */
        g_race.player.vehicle.position[0] = 1500 * VRX_ONE;
        g_race.player.vehicle.position[2] = 1500 * VRX_ONE;
        vrx_race_step(&g_race, &in);
        *off += g_race.opponent[0].surface == VRX_SURFACE_GRASS;
    }
    return g_race.lap[1].laps_completed == 2 ? g_race.lap[1].last_ticks : 0;
}

VRX_TEST(weather_opponents)
{
    static const int circuit[3] = { VRX_CIRCUIT_TEST, VRX_CIRCUIT_SIDEWINDER,
                                    VRX_CIRCUIT_MAPLE_VALLEY };
    int i, w, off;

    for (i = 0; i < 3; i++) {
        uint32_t before = 0;

        for (w = 0; w < VRX_WEATHER_COUNT; w++) {
            uint32_t ticks = opponent_lap(circuit[i], w, &off);

            VRX_CHECK(ticks > before && off == 0,
                      "slower the more it rains, and stays on the road");
            before = ticks;
        }
    }
    done();
}

/* A replay of a wet race knows its weather, and is the race again. */
VRX_TEST(weather_replay)
{
    vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };
    uint32_t hash, dry;
    int i;

    vrx_weather_set(VRX_WEATHER_RAIN);
    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_race_start(&g_race, 6, 5, 3);
    vrx_replay_begin(&g_replay, &g_race, VRX_CIRCUIT_TEST);
    for (i = 0; i < 900; i++) {
        in.steering = i % 200 > 150 ? VRX_REPLAY_STEER : VRX_ZERO;
        vrx_replay_record(&g_replay, &in);
        vrx_race_step(&g_race, &in);
    }
    hash = vrx_race_hash(&g_race);
    VRX_ASSERT(g_replay.weather == VRX_WEATHER_RAIN);
    for (dry = 0; dry < 2; dry++) {
        vrx_weather_set(dry ? VRX_WEATHER_DRY : g_replay.weather);
        vrx_circuit_load(g_replay.circuit);
        vrx_replay_rewind(&g_replay, &g_race);
        while (vrx_replay_next(&g_replay, &in)) {
            vrx_race_step(&g_race, &in);
        }
        VRX_CHECK((vrx_race_hash(&g_race) == hash) == !dry,
                  "the same in its weather only");
    }
    done();
}

VRX_TEST(weather_colors)
{
    int i, same = 0;
    uint8_t c[3];

    for (i = 0; i < VRX_COLOR_COUNT; i++) {
        VRX_ASSERT(vrx_palette_rgb((unsigned)i) == vrx_palette[i]);
    }
    vrx_weather_set(VRX_WEATHER_RAIN);
    for (i = 0; i < VRX_COLOR_COUNT; i++) {
        same += vrx_palette_rgb((unsigned)i) == vrx_palette[i];
    }
    VRX_ASSERT(same > VRX_COLOR_COUNT / 2 && same < VRX_COLOR_COUNT);
    VRX_ASSERT(vrx_palette_rgb(VRX_COLOR_CAR) == vrx_palette[VRX_COLOR_CAR]);
    vrx_color_word_rgb(VRX_COLOR_ROAD, c);
    VRX_CHECK(c[0] < c[2] && c[2] < vrx_palette[VRX_COLOR_ROAD][2],
              "the wet road is darker and bluer");
    done();
}

/* Groups of streaks that shine in the picture. */
static int lit(const vrx_rain *r, int weather)
{
    int g, n = 0;
    uint8_t c[3];

    for (g = 1; g <= VRX_RAIN_GROUPS; g++) {
        vrx_rain_color(r, weather, g, c);
        n += c[2] != 0;
    }
    return n;
}

VRX_TEST(weather_rain_sheet)
{
    vrx_rain_streak s[VRX_RAIN_STREAKS];
    int per_group[VRX_RAIN_GROUPS + 1] = { 0 };
    vrx_rain r;
    int i, k;

    vrx_rain_streaks(s);
    for (i = 0; i < VRX_RAIN_STREAKS; i++) {
        VRX_ASSERT(s[i].y < VRX_RAIN_H && s[i].length >= 10 &&
                   s[i].length <= 22 && s[i].group >= 1 &&
                   s[i].group <= VRX_RAIN_GROUPS);
        per_group[s[i].group]++;
    }
    for (i = 1; i <= VRX_RAIN_GROUPS; i++) {
        VRX_ASSERT(per_group[i] >= 5 && per_group[i] <= 8);
    }

    vrx_rain_reset(&r);
    for (i = 0; i < 300; i++) {
        /* straight on, a right turn, a left turn, 30 degrees a second */
        fx_turn heading = (fx_turn)(i < 100   ? 0
                                    : i < 200 ? (i - 100) * 182
                                              : (300 - i) * 182);

        vrx_rain_update(&r, 2, heading, 30 * VRX_ONE);
        VRX_ASSERT(r.x >= 0 && r.x < VRX_RAIN_W && r.y >= 0 &&
                   r.y < VRX_RAIN_H);
        VRX_ASSERT(lit(&r, VRX_WEATHER_DRY) == 0 &&
                   lit(&r, VRX_WEATHER_RAIN) == 6 &&
                   lit(&r, VRX_WEATHER_HEAVY) == 11);
        k = r.lean;
        VRX_ASSERT(i >= 100 || k == 0);
        VRX_ASSERT(i != 190 || k < 0);
        VRX_ASSERT(i != 290 || k > 0);
    }
    vrx_rain_update(&r, 2, 0x8000, 0); /* another camera */
    VRX_ASSERT(r.lean == 0);
}

VRX_TEST(weather_rain_picture)
{
    static uint8_t fb[352 * 240 * 3];
    int i, darker = 0, streaks = 0;
    vrx_rain r;

    vrx_rain_reset(&r);
    vrx_rain_update(&r, 2, 0, 0);
    memset(fb, 100, sizeof fb);
    vrx_rain_draw(fb, 352, 240, &r, VRX_WEATHER_DRY);
    for (i = 0; i < (int)sizeof fb; i++) {
        VRX_ASSERT(fb[i] == 100);
    }
    vrx_rain_draw(fb, 352, 240, &r, VRX_WEATHER_HEAVY);
    for (i = 0; i < 352 * 240; i++) {
        darker += fb[3 * i + 2] < 100;
        streaks += fb[3 * i + 2] > 100;
    }
    VRX_ASSERT(streaks > 1500 && streaks < 6000 &&
               darker + streaks == 352 * 240);
}

const vrx_test_case vrx_weather_tests[] = {
    { "weather: grip", weather_grip },
    { "weather: opponents", weather_opponents },
    { "weather: replay", weather_replay },
    { "weather: colours", weather_colors },
    { "weather: rain sheet", weather_rain_sheet },
    { "weather: rain picture", weather_rain_picture },
};
const int vrx_weather_count =
    (int)(sizeof vrx_weather_tests / sizeof vrx_weather_tests[0]);
