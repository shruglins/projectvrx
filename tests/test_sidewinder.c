#include "test_harness.h"

#include <stdio.h>
#include <string.h>

#include "core/vrx_determinism.h"
#include "math/fx32.h"
#include "math/fx_vec3.h"
#include "world/track_circuit_v1.h"
#include "world/track_sidewinder.h"
#include "world/vrx_circuits.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"
#include "ai/vrx_race.h"
#include "ai/vrx_opponent.h"
#include "physics/vrx_car_params.h"

/* Sidewinder tests (suite 21, D-SW-1..3): terrain features on the
 * generated segments, then the arena circuit itself. */

#define FXM(m) ((fx32)((m) * 65536))

static fx32 fx_abs(fx32 v)
{
    return v < 0 ? -v : v;
}

/* Bad features are refused; none at all is exactly vrx_track_init_ext. */
VRX_TEST(features_checked)
{
    static vrx_track_segment plain[256];
    vrx_track_feature f = { 10, 20, FXM(1), VRX_FEATURE_MOUND, 1 };
    vrx_track_feature bad;

    VRX_CHECK(vrx_track_init(vrx_track_circuit_v1,
                             VRX_TRACK_CIRCUIT_V1_COUNT) == 256, "v1");
    memcpy(plain, vrx_track_segments(), sizeof plain);
    VRX_CHECK(vrx_track_init_features(vrx_track_circuit_v1, NULL,
                                      VRX_TRACK_CIRCUIT_V1_COUNT, NULL,
                                      3) == 256 &&
                  memcmp(plain, vrx_track_segments(), sizeof plain) == 0 &&
                  !vrx_track_has_relief(),
              "no features: the same segments, still flat");

    bad = f;
    bad.start = 256;
    VRX_CHECK(vrx_track_init_features(vrx_track_circuit_v1, NULL, 16, &bad,
                                      1) == 0, "start past the lap");
    bad = f;
    bad.length = 1;
    VRX_CHECK(vrx_track_init_features(vrx_track_circuit_v1, NULL, 16, &bad,
                                      1) == 0, "too short");
    bad = f;
    bad.height = 0;
    VRX_CHECK(vrx_track_init_features(vrx_track_circuit_v1, NULL, 16, &bad,
                                      1) == 0, "no height");
    bad = f;
    bad.height = FXM(9);
    VRX_CHECK(vrx_track_init_features(vrx_track_circuit_v1, NULL, 16, &bad,
                                      1) == 0, "too high");
    bad = f;
    bad.kind = VRX_FEATURE_KIND_COUNT;
    VRX_CHECK(vrx_track_init_features(vrx_track_circuit_v1, NULL, 16, &bad,
                                      1) == 0, "unknown kind");
    bad = f;
    bad.count = 0;
    VRX_CHECK(vrx_track_init_features(vrx_track_circuit_v1, NULL, 16, &bad,
                                      1) == 0, "no humps");
}

/* The three shapes on circuit v1's flat straight, 20 segments each. */
VRX_TEST(feature_shapes)
{
    static const vrx_track_feature f[3] = {
        { 10, 20, FXM(1), VRX_FEATURE_MOUND, 1 },
        { 40, 20, FXM(1), VRX_FEATURE_JUMP, 1 },
        { 70, 20, FXM(0.5), VRX_FEATURE_WHOOPS, 2 },
    };
    const vrx_track_segment *s;
    vrx_track_ground g;
    fx32 pos[3];

    VRX_CHECK(vrx_track_init_features(vrx_track_circuit_v1, NULL,
                                      VRX_TRACK_CIRCUIT_V1_COUNT, f,
                                      3) == 256, "loaded");
    s = vrx_track_segments();
    VRX_CHECK(vrx_track_has_relief(), "the features count as relief");
    VRX_CHECK(s[10].center[1] == 0 && s[30].center[1] == 0 &&
                  fx_abs(s[20].center[1] - FXM(1)) < FXM(0.01) &&
                  fx_abs(s[15].center[1] - FXM(0.5)) < FXM(0.01),
              "mound: 0, half, peak, half, 0");
    VRX_CHECK(s[14].tangent[1] > 0 && s[26].tangent[1] < 0,
              "mound: tangents climb, then fall");
    VRX_CHECK(fx_abs(s[55].center[1] - FXM(1)) < FXM(0.01) &&
                  fx_abs(s[50].center[1] - FXM(0.667)) < FXM(0.01) &&
                  fx_abs(s[58].center[1] - FXM(0.4)) < FXM(0.01) &&
                  s[60].center[1] == 0,
              "jump: a ramp to the lip at 3/4, then a steep drop");
    VRX_CHECK(fx_abs(s[75].center[1] - FXM(0.5)) < FXM(0.01) &&
                  fx_abs(s[85].center[1] - FXM(0.5)) < FXM(0.01) &&
                  s[80].center[1] < FXM(0.01),
              "whoops: two humps");

    /* The ground under a point follows the raised centres. */
    pos[0] = s[20].center[0];
    pos[1] = FXM(1);
    pos[2] = s[20].center[2];
    VRX_CHECK(vrx_track_ground_at(pos, 20, &g) &&
                  fx_abs(g.height - s[20].center[1]) < FXM(0.02),
              "ground on top of the mound");
}

static fx32 seg_dist_xz(const vrx_track_segment *a, const vrx_track_segment *b)
{
    fx_vec3 d = { fx32_sub(a->center[0], b->center[0]), 0,
                  fx32_sub(a->center[2], b->center[2]) };
    return fx_vec3_len(d);
}

/* The circuit: 1024 segments, about 467 m, lanes side by side but never
 * closer than their barriers allow, the features where the generator put
 * them, mud round the first hairpin and a flat grid. */
VRX_TEST(sidewinder_layout)
{
    const vrx_track_segment *s;
    const vrx_scenery *scn;
    int i, j, n, close = 0, mud = 0, raised = 0, posts = 0;
    fx32 lap = 0, ymax = 0;

    n = vrx_circuit_load(VRX_CIRCUIT_SIDEWINDER);
    s = vrx_track_segments();
    VRX_CHECK(n == 1024 && vrx_track_has_relief(), "1024 segments, relief");
    for (i = 0; i < n; i++) {
        lap = fx32_add(lap, seg_dist_xz(&s[i], &s[(i + 1) % n]));
        ymax = s[i].center[1] > ymax ? s[i].center[1] : ymax;
        mud += s[i].surface_type == VRX_SURFACE_MUD;
        raised += s[i].center[1] > FXM(0.1);
        /* Pairs more than 100 segments (about 45 m) apart along the lap. */
        for (j = i + 100; j < n; j += 3) {
            fx32 need;
            if (n - (j - i) < 100) {
                continue;
            }
            need = fx32_add(fx32_add(s[i].width >> 1, s[i].barrier),
                            fx32_add(s[j].width >> 1, s[j].barrier));
            close += seg_dist_xz(&s[i], &s[j]) < need;
        }
    }
    VRX_CHECK(lap > FXM(455) && lap < FXM(475), "lap about 467 m");
    VRX_CHECK(close == 0, "lanes never inside each other's barriers");
    VRX_CHECK(ymax > FXM(1.95) && ymax < FXM(2.05), "the big hill is 2 m");
    VRX_CHECK(raised > 150, "plenty of terrain");
    VRX_CHECK(mud >= 16 &&
                  vrx_surface_friction[VRX_SURFACE_MUD] == FXM(0.5),
              "mud patch, grip 0.5");
    /* The grid stands on the last 26 m before the line: level ground. */
    for (i = n - 60; i < n; i++) {
        VRX_CHECK(s[i].center[1] == 0, "grid on the flat");
    }
    scn = vrx_scenery_get();
    VRX_CHECK(scn != NULL, "scenery placed");
    for (i = 0; i < scn->post_count; i++) {
        posts += scn->post_ok[0][i] + scn->post_ok[1][i];
    }
    VRX_CHECK(posts > scn->post_count, "barriers stand on both sides");
}

/* One lap from the grid with the slow test driver: all six finish, the
 * player leaves the ground somewhere, nothing saturates. */
static vrx_race g_race_sw;

VRX_TEST(sidewinder_one_lap)
{
    uint32_t tick, hash;
    int t = 0, places = 0, i, air = 0, opp_air = 0, opp_high = 0;

    vrx_circuit_load(VRX_CIRCUIT_SIDEWINDER);
    vrx_fx32_clear_flag();
    {
        /* six buggies, as the game races here (buggy-6, D-BUG-6) */
        uint8_t cars[VRX_RACE_MAX_CARS];

        vrx_circuit_race_cars(VRX_CIRCUIT_SIDEWINDER, 0, 6, cars);
        vrx_race_start_cars(&g_race_sw, 6, 5, 1, cars);
    }
    while (g_race_sw.phase != VRX_RACE_FINISHED && t++ < 60 * 180) {
        vrx_sim_input in;
        vrx_track_ground g;
        const vrx_sim_state *p = &g_race_sw.player;

        vrx_determinism_drive(&g_race_sw.player, &in);
        vrx_race_step(&g_race_sw, &in);
        if (vrx_track_ground_at(p->vehicle.position, p->track_hint, &g) &&
            fx32_sub(p->vehicle.position[1], g.height) > FXM(0.9)) {
            air++;
        }
        for (i = 0; i < 5; i++) {
            /* the opponents fly too (buggy-9, D-BUG-8) */
            const vrx_opponent *o = &g_race_sw.opponent[i];

            opp_air += o->air;
            if (vrx_track_ground_at(o->body.position, o->track_hint, &g) &&
                fx32_sub(o->body.position[1], g.height) > FXM(0.9)) {
                opp_high++;
            }
        }
    }
    tick = vrx_race_tick(&g_race_sw);
    hash = vrx_race_hash(&g_race_sw);
    /* Since D-CST-1 the test driver is not last any more: let the cars
     * behind it finish too. */
    while (g_race_sw.finished_count < 6 && t++ < 60 * 180) {
        vrx_sim_input in;

        vrx_determinism_drive(&g_race_sw.player, &in);
        vrx_race_step(&g_race_sw, &in);
    }
    for (i = 0; i < 6; i++) {
        places |= 1 << g_race_sw.finish_place[i];
    }
    printf("    sidewinder: finished at tick %u, hash %08x, %d ticks with "
           "the body 0.9 m or more above the ground\n",
           (unsigned)tick, (unsigned)hash, air);
    VRX_CHECK(g_race_sw.phase == VRX_RACE_FINISHED && places == 0x7E,
              "six finishers");
    printf("    opponents: %d ticks with the wheels unloaded, %d with the "
           "body 0.9 m or more above the ground (five cars)\n",
           opp_air, opp_high);
    VRX_CHECK(air > 60, "the jumps throw the car in the air");
    VRX_CHECK(opp_high > 5 * 60, "and the opponents");
    VRX_CHECK(!vrx_fx32_saturated(), "no saturation");
    /* Pinned 2026-12-21 on the PC (D-SW-6); six buggies since buggy-6
     * (D-BUG-6; 3903, eb6fa955 with six saloons), flying since buggy-9
     * (D-BUG-8; 4388, ef5f899f glued to the ground), countersteer room
     * since D-CST-1 (4981, e4a30711 before). */
    VRX_CHECK(tick == 4239u && hash == 0x5a88b2dfu,
              "result as pinned");
}

/* buggy-6 (D-BUG-6): the field is six buggies on the Sidewinder and the
 * saloons in turn elsewhere; the saloons keep the old opponent pace. */
VRX_TEST(field_of_buggies)
{
    uint8_t cars[VRX_RACE_MAX_CARS];
    const vrx_car_params *s = vrx_car_params_get(0);
    const vrx_car_params *b = vrx_car_params_get(VRX_CAR_PARAMS_BUGGY);
    int k, ok = 1;

    VRX_CHECK(vrx_circuit_race_cars(VRX_CIRCUIT_SIDEWINDER, 1, 6, cars) ==
                  VRX_CAR_PARAMS_BUGGY,
              "a saloon picked for the Sidewinder becomes the buggy");
    for (k = 0; k < 6; k++) {
        ok &= cars[k] == VRX_CAR_PARAMS_BUGGY;
    }
    VRX_CHECK(ok, "six buggies on the Sidewinder");
    VRX_CHECK(vrx_circuit_race_cars(VRX_CIRCUIT_OFFROAD_8, 1, 6, cars) == 1,
              "the saloon kept on the figure 8");
    VRX_CHECK(cars[1] == 2 && cars[2] == 0 && cars[3] == 1 && cars[5] == 0,
              "the other saloons in turn");
    vrx_circuit_race_cars(VRX_CIRCUIT_OFFROAD_8, VRX_CAR_PARAMS_BUGGY, 6,
                          cars);
    VRX_CHECK(cars[0] == VRX_CAR_PARAMS_BUGGY && cars[1] == 1 &&
                  cars[2] == 2 && cars[3] == 0,
              "a buggy among saloons elsewhere");
    VRX_CHECK(s->opp_accel == VRX_OPP_ACCEL &&
                  s->opp_grip_margin == VRX_OPP_GRIP_MARGIN &&
                  s->opp_speed == VRX_ONE,
              "saloon opponents as before");
    VRX_CHECK(b->opp_accel > s->opp_accel && b->opp_grip_margin > 0 &&
                  b->opp_speed > 0,
              "buggy pace set");
}

const vrx_test_case vrx_sidewinder_tests[] = {
    { "sidewinder: field of buggies", field_of_buggies },
    { "sidewinder: features checked", features_checked },
    { "sidewinder: feature shapes", feature_shapes },
    { "sidewinder: layout", sidewinder_layout },
    { "sidewinder: one lap", sidewinder_one_lap },
};
const int vrx_sidewinder_count =
    (int)(sizeof vrx_sidewinder_tests / sizeof vrx_sidewinder_tests[0]);
