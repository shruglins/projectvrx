#include "test_harness.h"

#include <stdio.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "math/fx32.h"
#include "math/fx_vec3.h"
#include "physics/vrx_car_params.h"
#include "world/vrx_circuits.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

/* Big Dukes tests (suite 22, D-BD-1): the off-road circuit whose two roads
 * cross at the same level in a mud pit. */

#define FXM(m) ((fx32)((m) * 65536))
#define PIT_Z FXM(-12)

static fx32 dist_xz(const fx32 *a, fx32 x, fx32 z)
{
    fx_vec3 d = { fx32_sub(a[0], x), 0, fx32_sub(a[2], z) };
    return fx_vec3_len(d);
}

/* 1024 segments, lanes apart except at the pit, which both roads pass level
 * and in mud, with no barrier post across either of them. */
VRX_TEST(big_dukes_layout)
{
    const vrx_track_segment *s;
    const vrx_scenery *scn;
    int i, j, n, side, close = 0, pit = 0, pit_bad = 0, passes = 0, was = 0;
    int in_road = 0, posts = 0;
    fx32 lap = 0, ymax = 0;

    n = vrx_circuit_load(VRX_CIRCUIT_BIG_DUKES);
    s = vrx_track_segments();
    VRX_ASSERT(n == 1024 && vrx_track_has_relief());
    for (i = 0; i < n; i++) {
        const fx32 *next = s[(i + 1) % n].center;
        fx32 to_pit = dist_xz(s[i].center, 0, PIT_Z);
        int in = to_pit < FXM(6);

        lap = fx32_add(lap, dist_xz(s[i].center, next[0], next[2]));
        ymax = s[i].center[1] > ymax ? s[i].center[1] : ymax;
        if (in) {
            pit++;
            pit_bad += s[i].center[1] != 0 ||
                       s[i].surface_type != VRX_SURFACE_MUD;
        }
        passes += in && !was;
        was = in;
        for (j = i + 100; j < n && n - (j - i) >= 100; j += 3) {
            if (to_pit < FXM(15) &&
                dist_xz(s[j].center, 0, PIT_Z) < FXM(15)) {
                continue; /* the crossing itself */
            }
            close += dist_xz(s[i].center, s[j].center[0], s[j].center[2]) <
                     FXM(12);
        }
    }
    VRX_CHECK(lap > FXM(465) && lap < FXM(485), "lap about 476 m");
    VRX_CHECK(close == 0, "lanes apart everywhere but at the pit");
    VRX_CHECK(passes == 2 && pit > 40 && pit_bad == 0,
              "two roads through the pit, level and in mud");
    VRX_CHECK(ymax > FXM(1.2) && ymax < FXM(1.35), "the big ramp is 1.3 m");
    for (i = n - 60; i < n; i++) {
        VRX_CHECK(s[i].center[1] == 0, "grid on the flat");
    }

    scn = vrx_scenery_get();
    VRX_ASSERT(scn != NULL);
    for (i = 0; i < scn->post_count; i++) {
        for (side = 0; side < 2; side++) {
            const vrx_scenery_point *p = &scn->post[side][i];

            if (!scn->post_ok[side][i]) {
                continue;
            }
            posts++;
            for (j = 0; j < n; j++) {
                in_road += dist_xz(s[j].center, p->x, p->z) < FXM(5);
            }
        }
    }
    VRX_CHECK(posts > scn->post_count, "barriers stand on both sides");
    VRX_CHECK(in_road == 0, "no barrier on any road");
}

VRX_TEST(big_dukes_buggies_only)
{
    uint8_t cars[VRX_RACE_MAX_CARS];
    int k, ok = 1;

    VRX_CHECK(!vrx_circuit_allows_car(VRX_CIRCUIT_BIG_DUKES, 0) &&
                  vrx_circuit_allows_car(VRX_CIRCUIT_BIG_DUKES,
                                         VRX_CAR_PARAMS_BUGGY),
              "only the buggy may race");
    vrx_circuit_race_cars(VRX_CIRCUIT_BIG_DUKES, 0, 6, cars);
    for (k = 0; k < 6; k++) {
        ok &= cars[k] == VRX_CAR_PARAMS_BUGGY;
    }
    VRX_CHECK(ok, "six buggies");
}

/* One lap from the grid with the slow test driver. On the way: the race
 * start of Saturn runner command 7,5,0, pinned 2026-12-22. */
VRX_TEST(big_dukes_race)
{
    static vrx_race race;
    uint8_t cars[VRX_RACE_MAX_CARS];
    int t = 0, places = 0, i, air = 0;

    vrx_circuit_load(VRX_CIRCUIT_BIG_DUKES);
    vrx_circuit_race_cars(VRX_CIRCUIT_BIG_DUKES, 0, 6, cars);
    vrx_race_start_cars(&race, 6, 5, VRX_RACE_LAPS_DEFAULT, cars);
    while (race.player.tick < VRX_DETERMINISM_RACE_TICKS) {
        vrx_sim_input in;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
    }
    printf("    big dukes race start %08x\n", (unsigned)vrx_race_hash(&race));
    VRX_CHECK(vrx_race_hash(&race) == vrx_determinism_big_dukes_race_hash,
              "same race start as recorded");

    vrx_fx32_clear_flag();
    vrx_race_start_cars(&race, 6, 5, 1, cars);
    while (race.phase != VRX_RACE_FINISHED && t++ < 60 * 180) {
        vrx_sim_input in;
        vrx_track_ground g;
        const vrx_sim_state *p = &race.player;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
        air += vrx_track_ground_at(p->vehicle.position, p->track_hint, &g) &&
               fx32_sub(p->vehicle.position[1], g.height) > FXM(0.9);
    }
    /* Since D-CST-1 the test driver is not last any more: let the cars
     * behind it finish too. */
    while (race.finished_count < 6 && t++ < 60 * 180) {
        vrx_sim_input in;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
    }
    printf("    big dukes: tick %u, places", (unsigned)vrx_race_tick(&race));
    for (i = 0; i < 6; i++) {
        places |= 1 << race.finish_place[i];
        printf(" %d", race.finish_place[i]);
    }
    printf(", %d ticks in the air\n", air);
    VRX_CHECK(race.phase == VRX_RACE_FINISHED && places == 0x7E,
              "six finishers");
    VRX_CHECK(air > 30, "the ramps throw the car in the air");
    VRX_CHECK(!vrx_fx32_saturated(), "no saturation");
}

const vrx_test_case vrx_big_dukes_tests[] = {
    { "big dukes: layout", big_dukes_layout },
    { "big dukes: buggies only", big_dukes_buggies_only },
    { "big dukes: race", big_dukes_race },
};
const int vrx_big_dukes_count =
    (int)(sizeof vrx_big_dukes_tests / sizeof vrx_big_dukes_tests[0]);
