#include "test_harness.h"

#include <stdio.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "ai/vrx_replay.h"
#include "career/vrx_career.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_menu.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_road_marks.h"
#include "math/fx32.h"
#include "world/vrx_circuits.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

/* Circuits the other way round (suite 31, D-REV-1..4). */

static int near(fx32 a, fx32 b, fx32 slack)
{
    return a - b <= slack && b - a <= slack;
}

static vrx_track_segment g_forward[VRX_TRACK_MAX_SEGMENTS];

/* The same road, numbered and facing the other way. */
VRX_TEST(reversed_road)
{
    int id, i, n;

    for (id = 0; id < VRX_CIRCUIT_COUNT; id++) {
        const vrx_track_segment *segs;
        int flat = vrx_circuit_get(id)->feature_count == 0;
        int bad = 0, surfaces = 0;

        n = vrx_circuit_load(id);
        segs = vrx_track_segments();
        VRX_ASSERT(!vrx_track_reversed());
        memcpy(g_forward, segs, (size_t)n * sizeof *segs);
        VRX_ASSERT(vrx_circuit_load_direction(id, 1) == n &&
                   vrx_track_reversed());
        for (i = 0; i < n; i++) {
            const vrx_track_segment *a = &g_forward[(n - i) % n];
            const vrx_track_segment *b = &segs[i];
            fx32 ahead = fx32_mul(a->tangent[0], b->tangent[0]) +
                         fx32_mul(a->tangent[2], b->tangent[2]);

            bad += a->center[0] != b->center[0] ||
                   a->center[2] != b->center[2] || a->width != b->width ||
                   a->barrier != b->barrier || a->roughness != b->roughness ||
                   (uint16_t)(a->banking + b->banking) != 0 ||
                   (flat && (a->center[1] != b->center[1] ||
                             a->tangent[1] != -b->tangent[1])) ||
                   ahead > -VRX_ONE / 2 ||
                   vrx_track_forward_segment(i) != (n - i) % n;
            /* the road from b on is the one that led to a */
            surfaces += b->surface_type !=
                        g_forward[(2 * n - i - 1) % n].surface_type;
        }
        VRX_CHECK(bad == 0, "the same places, facing the other way");
        VRX_CHECK(surfaces == 0, "the same surfaces");
        vrx_circuit_load(id);
        VRX_CHECK(memcmp(g_forward, segs, (size_t)n * sizeof *segs) == 0,
                  "forwards again as before");
    }
}

/* Ramps face the new way, on the stretch they had. */
VRX_TEST(reversed_jumps)
{
    int id, i;

    for (id = 0; id < VRX_CIRCUIT_COUNT; id++) {
        const vrx_circuit *c = vrx_circuit_get(id);
        int n = vrx_circuit_load_direction(id, 1);

        for (i = 0; i < c->feature_count; i++) {
            const vrx_track_feature *f = &c->features[i];
            int start = vrx_track_feature_start(f);

            VRX_ASSERT(start < n &&
                       vrx_track_forward_segment(start + f->length) ==
                           f->start);
            if (f->kind == VRX_FEATURE_JUMP) {
                const vrx_track_segment *s = vrx_track_segments();
                int lip = f->length * 3 / 4;

                VRX_CHECK(s[(start + lip) % n].center[1] >
                              s[(start + lip / 2) % n].center[1] +
                                  f->height / 4,
                          "up the long side");
            }
        }
    }
}

/* Trees, rock and lamps stay where they are (D-REV-2). */
VRX_TEST(reversed_scenery_stays)
{
    static vrx_scenery was;
    static vrx_night_lamp lamp[8];
    const vrx_night_lamp *now;
    int id, i, side, lamps;

    for (id = 0; id < VRX_CIRCUIT_COUNT; id++) {
        const vrx_scenery *scn;
        int bad = 0;

        vrx_circuit_load(id);
        vrx_night_init(id);
        vrx_night_set(1);
        lamps = vrx_night_lamps(&now);
        VRX_ASSERT(lamps <= 8);
        memcpy(lamp, now, (size_t)lamps * sizeof *lamp);
        memcpy(&was, vrx_scenery_get(), sizeof was);
        vrx_circuit_load_direction(id, 1);
        vrx_night_init(id);
        scn = vrx_scenery_get();
        VRX_ASSERT(vrx_night_lamps(&now) == lamps);
        for (i = 0; i < lamps; i++) {
            VRX_CHECK(near(now[i].foot[0], lamp[i].foot[0], VRX_ONE) &&
                          near(now[i].foot[2], lamp[i].foot[2], VRX_ONE),
                      "the lamp posts");
        }
        VRX_ASSERT(scn->tree_count == was.tree_count &&
                   scn->post_count == was.post_count &&
                   scn->props == was.props);
        for (i = 0; i < scn->tree_count; i++) {
            bad += !near(scn->tree[i].x, was.tree[i].x, 64) ||
                   !near(scn->tree[i].z, was.tree[i].z, 64);
        }
        VRX_CHECK(bad == 0, "the trees");
        for (i = 0; scn->props != NULL && i < scn->post_count; i++) {
            for (side = 0; side < 2; side++) {
                int k = (scn->post_count - i) % scn->post_count;

                bad += !near(scn->post[side][i].x, was.post[1 - side][k].x,
                             64) ||
                       !near(scn->post[side][i].z, was.post[1 - side][k].z,
                             64) ||
                       scn->post_ok[side][i] != was.post_ok[1 - side][k];
            }
        }
        VRX_CHECK(bad == 0, "the barrier, with its gaps for the rock");
        VRX_CHECK(vrx_road_marks_init_circuit(
                      vrx_circuit_get(id)->road_marks,
                      vrx_circuit_get(id)->features,
                      vrx_circuit_get(id)->feature_count) > 20,
                  "marks on the road");
    }
    vrx_road_marks_init(VRX_ROAD_MARKS_NONE);
    vrx_night_set(0);
}

/* One lap from the grid on every circuit: the slow test driver in the
 * player's car, five opponents. */
VRX_TEST(reversed_one_lap)
{
    static vrx_race race;
    int id, i;

    for (id = 0; id < VRX_CIRCUIT_COUNT; id++) {
        uint8_t cars[VRX_RACE_MAX_CARS];
        int t = 0, home = 0;

        vrx_circuit_load_direction(id, 1);
        vrx_fx32_clear_flag();
        vrx_circuit_race_cars(id, 0, 6, cars);
        vrx_race_start_cars(&race, 6, 5, 1, cars);
        /* The race ends with the player; an opponent held up behind that
         * slow car (Trial Mountain) gets 5 s more to reach the line. */
        while (home < 5 && t++ < 60 * 240 &&
               (race.phase != VRX_RACE_FINISHED ||
                vrx_race_tick(&race) < race.finish_tick[0] + 300u)) {
            vrx_sim_input in;

            vrx_determinism_drive(&race.player, &in);
            vrx_race_step(&race, &in);
            for (i = 1, home = 0; i < 6; i++) {
                home += race.finish_tick[i] != 0;
            }
            home = race.finish_tick[0] != 0 ? home : 0;
        }
        printf("    %s reversed: finished at tick %u, opponents",
               vrx_circuit_get(id)->name, (unsigned)race.finish_tick[0]);
        for (i = 1; i < 6; i++) {
            printf(" %u", (unsigned)race.finish_tick[i]);
        }
        printf("\n");
        VRX_CHECK(race.phase == VRX_RACE_FINISHED && home == 5,
                  "the player and five opponents did their lap");
        VRX_CHECK(!vrx_fx32_saturated(), "no saturation");
    }
    vrx_circuit_load(VRX_CIRCUIT_TEST);
}

/* Every circuit of the category once forwards and once reversed a year. */
VRX_TEST(reversed_in_the_career)
{
    int cat, year, k;

    for (cat = 0; cat < VRX_CAREER_CATEGORIES; cat++) {
        for (year = 0; year < VRX_CAREER_YEARS; year++) {
            unsigned seen = 0, all = 0;

            for (k = 0; k < VRX_CAREER_RACES_A_YEAR; k++) {
                int race = year * VRX_CAREER_RACES_A_YEAR + k;
                int id = vrx_career_circuit(cat, race);
                int back = vrx_career_reversed(race);

                VRX_ASSERT(back == (k >= VRX_CAREER_CIRCUITS));
                seen |= 1u << VRX_COURSE(id, back);
                all |= 1u << VRX_COURSE(id, 0) | 1u << VRX_COURSE(id, 1);
            }
            VRX_CHECK(seen == all, "both ways round every circuit");
        }
    }
}

VRX_TEST(reversed_replay_and_menu)
{
    static vrx_race race;
    static vrx_replay replay;
    static vrx_menu_draw d[VRX_MENU_MAX_DRAW];
    static const int size[3][2] = { { 640, 480 }, { 352, 240 },
                                    { 320, 224 } };
    vrx_menu_input r, go;
    vrx_menu m;
    int i, k, s;

    vrx_circuit_load_direction(VRX_CIRCUIT_TEST, 1);
    vrx_race_start(&race, 6, 5, 1);
    vrx_replay_begin(&replay, &race, VRX_CIRCUIT_TEST);
    VRX_ASSERT(replay.reversed == 1);
    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_replay_begin(&replay, &race, VRX_CIRCUIT_TEST);
    VRX_ASSERT(replay.reversed == 0);

    memset(&r, 0, sizeof r);
    go = r;
    r.reverse = 1;
    go.confirm = 1;
    vrx_menu_init(&m, 0, VRX_CIRCUIT_TRIAL_MOUNTAIN);
    vrx_menu_update(&m, &go);
    vrx_menu_update(&m, &go);
    VRX_ASSERT(m.screen == VRX_MENU_CIRCUIT);
    vrx_menu_update(&m, &r);
    VRX_CHECK(!m.reversed, "only where the backend can load it");
    vrx_menu_set_reversed(&m, 0);
    vrx_menu_update(&m, &r);
    VRX_ASSERT(m.reversed && m.accepted);
    vrx_menu_update(&m, &r);
    VRX_ASSERT(!m.reversed);
    vrx_menu_update(&m, &r);
    for (k = 0; k < 3; k++) { /* circuit, time, weather */
        for (s = 0; s < 3; s++) {
            int n = vrx_menu_layout(&m, size[s][0], size[s][1], d);

            for (i = 0; i < n; i++) {
                VRX_CHECK(d[i].x >= 0 && d[i].y >= 0 &&
                              d[i].x + d[i].w <= size[s][0] &&
                              d[i].y + d[i].h <= size[s][1],
                          "item inside the screen");
            }
        }
        vrx_menu_update(&m, &go);
    }
    VRX_CHECK(m.screen == VRX_MENU_START && m.reversed &&
                  m.circuit == VRX_CIRCUIT_TRIAL_MOUNTAIN,
              "a reversed race picked");
}

const vrx_test_case vrx_reversed_tests[] = {
    { "reversed: the same road", reversed_road },
    { "reversed: jumps", reversed_jumps },
    { "reversed: scenery stays", reversed_scenery_stays },
    { "reversed: one lap everywhere", reversed_one_lap },
    { "reversed: career", reversed_in_the_career },
    { "reversed: replay and menu", reversed_replay_and_menu },
};
const int vrx_reversed_count =
    (int)(sizeof vrx_reversed_tests / sizeof vrx_reversed_tests[0]);
