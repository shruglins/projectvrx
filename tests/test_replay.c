#include "test_harness.h"

#include <string.h>

#include "ai/vrx_replay.h"
#include "career/vrx_career.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_tv_camera.h"
#include "world/vrx_circuits.h"
#include "world/vrx_track.h"

/* Replay and its cameras (suite 28, D-CRR-13). */

static vrx_replay g_replay;
static vrx_race g_race, g_first;

/* Keys as a person presses them: held for a while, sometimes all wrong. */
static void keys(uint32_t *seed, vrx_sim_input *in, int *hold)
{
    if ((*hold)-- > 0) {
        return;
    }
    *seed = *seed * 1664525u + 1013904223u;
    *hold = (int)(*seed >> 26);
    in->throttle = *seed >> 8 & 3 ? VRX_ONE : VRX_ZERO;
    in->brake = (*seed >> 10 & 7) == 0 ? VRX_ONE : VRX_ZERO;
    in->steering = (*seed >> 13 & 3) == 0   ? -VRX_REPLAY_STEER
                   : (*seed >> 13 & 3) == 1 ? VRX_REPLAY_STEER
                                            : VRX_ZERO;
}

static void record_and_replay(int circuit, uint32_t seed, int ticks)
{
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    int i, turn, hold = 0;

    vrx_replay_begin(&g_replay, &g_race, circuit);
    for (i = 0; i < ticks; i++) {
        keys(&seed, &in, &hold);
        vrx_replay_record(&g_replay, &in);
        vrx_race_step(&g_race, &in);
    }
    memcpy(&g_first, &g_race, sizeof g_first);
    VRX_ASSERT(g_replay.ticks == (uint32_t)ticks && g_replay.runs > 10);
    for (turn = 0; turn < 2; turn++) {
        int n = 0;

        vrx_circuit_load(circuit);
        vrx_replay_rewind(&g_replay, &g_race);
        while (vrx_replay_next(&g_replay, &in)) {
            vrx_race_step(&g_race, &in);
            n++;
        }
        VRX_ASSERT(n == ticks);
        VRX_CHECK(vrx_race_hash(&g_race) == vrx_race_hash(&g_first),
                  "the race again: same hash");
        VRX_CHECK(memcmp(&g_race, &g_first, sizeof g_race) == 0,
                  "every byte, damage and upgrades too");
    }
}

VRX_TEST(replay_arcade_race)
{
    uint8_t cars[VRX_RACE_MAX_CARS];

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_circuit_race_cars(VRX_CIRCUIT_TEST, 1, VRX_RACE_MAX_CARS, cars);
    vrx_race_start_cars(&g_race, 6, 5, 1, cars);
    vrx_race_set_reverse(&g_race, 1);
    record_and_replay(VRX_CIRCUIT_TEST, 7u, 3600);
}

/* Upgrades of every kind, a damaged car, hits, reverse. */
VRX_TEST(replay_career_race)
{
    static vrx_career c, before;
    int circuit;

    vrx_career_new(&c, VRX_CAREER_OFFROAD, 0, 1);
    c.races = 7;
    c.points = 100;
    c.damage = VRX_ONE / 4;
    vrx_career_upgrade(&c, VRX_CAREER_SPEED);
    vrx_career_upgrade(&c, VRX_CAREER_GRIP);
    vrx_career_upgrade(&c, VRX_CAREER_BRAKES);
    before = c;
    circuit = vrx_career_circuit(c.category, c.races);
    vrx_circuit_load(circuit);
    vrx_career_race_start(&c, &g_race);
    vrx_race_set_reverse(&g_race, 1);
    record_and_replay(circuit, 99u, 3600);
    VRX_CHECK(vrx_race_damage(&g_first) > VRX_ONE / 4, "it was hit");
    VRX_CHECK(memcmp(&before, &c, sizeof c) == 0, "the career is as it was");
}

/* Gear changes at odd moments, good and refused ones (D-TRN-3). */
VRX_TEST(replay_manual_race)
{
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    uint8_t cars[VRX_RACE_MAX_CARS];
    uint32_t seed = 21u;
    int i, n = 0, hold = 0, shifts = 0, high = 0;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_circuit_race_cars(VRX_CIRCUIT_TEST, 1, VRX_RACE_MAX_CARS, cars);
    vrx_race_start_cars(&g_race, 6, 5, 1, cars);
    vrx_race_set_reverse(&g_race, 1);
    vrx_race_set_manual(&g_race, 1);
    VRX_CHECK(!vrx_race_shift(&g_race, 1), "no gears on the grid");
    vrx_replay_begin(&g_replay, &g_race, VRX_CIRCUIT_TEST);
    for (i = 0; i < 3600; i++) {
        int step = i % 97 == 0 ? 1 : i % 211 == 0 ? -1 : 0;

        keys(&seed, &in, &hold);
        if (step != 0 && vrx_race_shift(&g_race, step)) {
            vrx_replay_record_shift(&g_replay, step);
            shifts++;
        }
        vrx_replay_record(&g_replay, &in);
        vrx_race_step(&g_race, &in);
        high |= g_race.player.vehicle.gear >= fx32_from_int(3);
    }
    VRX_ASSERT(shifts > 20 && high && g_replay.ticks == 3600u);
    memcpy(&g_first, &g_race, sizeof g_first);
    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_replay_rewind(&g_replay, &g_race);
    while (vrx_replay_next(&g_replay, &in)) {
        (void)vrx_race_shift(&g_race, vrx_replay_shift(&g_replay));
        vrx_race_step(&g_race, &in);
        n++;
    }
    VRX_ASSERT(n == 3600);
    VRX_CHECK(vrx_race_hash(&g_race) == vrx_race_hash(&g_first),
              "the manual race again: same hash");
    VRX_CHECK(memcmp(&g_race, &g_first, sizeof g_race) == 0, "every byte");
}

VRX_TEST(replay_ends_when_full)
{
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    int i, n = 0;

    memset(&g_race, 0, sizeof g_race);
    vrx_replay_begin(&g_replay, &g_race, 0);
    for (i = 0; i < VRX_REPLAY_RUNS + 50; i++) {
        in.throttle = i & 1 ? VRX_ONE : VRX_ZERO;
        vrx_replay_record(&g_replay, &in);
    }
    VRX_ASSERT(g_replay.ticks == VRX_REPLAY_RUNS && !g_replay.recording);
    vrx_replay_rewind(&g_replay, &g_race);
    while (vrx_replay_next(&g_replay, &in)) {
        VRX_ASSERT(in.throttle == (n & 1 ? VRX_ONE : VRX_ZERO));
        n++;
    }
    VRX_ASSERT(n == VRX_REPLAY_RUNS);

    /* A run longer than one word holds. */
    vrx_replay_begin(&g_replay, &g_race, 0);
    in.throttle = VRX_ONE;
    for (i = 0; i < 9000; i++) {
        vrx_replay_record(&g_replay, &in);
    }
    VRX_ASSERT(g_replay.runs == 3);
    vrx_replay_rewind(&g_replay, &g_race);
    for (n = 0; vrx_replay_next(&g_replay, &in); n++) {
    }
    VRX_ASSERT(n == 9000);
}

VRX_TEST(replay_cameras)
{
    static vrx_tv_cameras tv;
    static vrx_sim_state sim;
    static vrx_render_scene scene;
    int circuit, i, k;

    for (circuit = 0; circuit < VRX_CIRCUIT_COUNT; circuit++) {
        const vrx_track_segment *segs;
        const vrx_scenery *scn;
        int n, kinds = 0, seen = 0, cuts = 0;

        vrx_circuit_load(circuit);
        segs = vrx_track_segments();
        scn = vrx_scenery_get();
        n = vrx_track_get()->header.segment_count;
        vrx_tv_cameras_place(&tv);
        for (i = 0; i < tv.count; i++) {
            const vrx_tv_shot *s = &tv.shot[i];

            kinds |= 1 << s->kind;
            seen += s->seen;
            VRX_ASSERT(i == 0 || s->from > tv.shot[i - 1].from);
            for (k = 0; k < n; k++) {
                int64_t dx = (int64_t)s->position[0] - segs[k].center[0];
                int64_t dz = (int64_t)s->position[2] - segs[k].center[2];
                int64_t lim = (int64_t)(segs[k].width >> 1) +
                              segs[k].barrier + VRX_ONE / 2;

                VRX_CHECK(dx * dx + dz * dz > lim * lim,
                          "outside the barrier of every road");
            }
            for (k = 0; k < scn->tree_count; k++) {
                int64_t dx = (int64_t)s->position[0] - scn->tree[k].x;
                int64_t dz = (int64_t)s->position[2] - scn->tree[k].z;

                VRX_CHECK(dx * dx + dz * dz >
                              (int64_t)VRX_SCENERY_TREE_RADIUS *
                                  VRX_SCENERY_TREE_RADIUS,
                          "not in a tree");
            }
        }
        printf("  circuit %d: %d cameras, see %d%%\n", circuit, tv.count,
               tv.count > 0 ? seen * 100 / (tv.count * VRX_TV_SAMPLES) : 0);
        VRX_CHECK(tv.count >= 4 && kinds == 15, "all four kinds");
        VRX_CHECK(seen * 100 >= tv.count * VRX_TV_SAMPLES * 85,
                  "they see nearly all of the lap");

        memset(&sim, 0, sizeof sim);
        memset(&scene, 0, sizeof scene);
        for (i = 0; i < n; i++) {
            sim.tick += 600u; /* slowly: no camera is held back */
            sim.track_hint = (int16_t)i;
            memcpy(scene.car_position, segs[i].center, sizeof segs[i].center);
            cuts += vrx_tv_cameras_update(&tv, &sim, &scene);
            VRX_ASSERT(scene.camera_look_at && scene.camera_zoom >= VRX_ONE);
        }
        VRX_CHECK(cuts >= tv.count && cuts <= tv.count + 1,
                  "each camera once a lap");
    }
}

const vrx_test_case vrx_replay_tests[] = {
    { "replay: arcade race", replay_arcade_race },
    { "replay: career race", replay_career_race },
    { "replay: manual transmission", replay_manual_race },
    { "replay: full buffer", replay_ends_when_full },
    { "replay: cameras", replay_cameras },
};
const int vrx_replay_count =
    (int)(sizeof vrx_replay_tests / sizeof vrx_replay_tests[0]);
