#include "test_harness.h"

#include <stdio.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_road_marks.h"
#include "math/fx_vec3.h"
#include "physics/vrx_car_params.h"
#include "world/vrx_circuits.h"
#include "world/vrx_raised.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

/* Maple Valley and Trial Mountain (suite 22, D-ASP-1..4): the layout the
 * generator made, the bridge, the road marks, and a lap with six cars. */

#define FXM(m) ((fx32)((m) * 65536))

static fx32 dist_xz(const vrx_track_segment *a, const vrx_track_segment *b)
{
    fx_vec3 d = { fx32_sub(a->center[0], b->center[0]), 0,
                  fx32_sub(a->center[2], b->center[2]) };
    return fx_vec3_len(d);
}

/* Loads the circuit and checks what both share. */
static void check_layout(int circuit, fx32 lap_lo, fx32 lap_hi, fx32 top)
{
    const vrx_track_segment *s;
    const vrx_scenery *scn;
    int i, j, n, close = 0, asphalt = 0, posts = 0, marks;
    fx32 lap = 0, high = 0, low = 0;

    n = vrx_circuit_load(circuit);
    s = vrx_track_segments();
    VRX_CHECK(n == 640 && vrx_track_has_relief(),
              "640 segments, relief");
    for (i = 0; i < n; i++) {
        lap = fx32_add(lap, dist_xz(&s[i], &s[(i + 1) % n]));
        high = s[i].center[1] > high ? s[i].center[1] : high;
        low = s[i].center[1] < low ? s[i].center[1] : low;
        asphalt += s[i].surface_type == VRX_SURFACE_DRY_ASPHALT;
        for (j = i + 50; j < n; j += 3) {
            fx32 dy = fx32_sub(s[i].center[1], s[j].center[1]);
            fx32 need = fx32_add(
                fx32_add(s[i].width >> 1, s[i].barrier),
                fx32_add(s[j].width >> 1, s[j].barrier));

            if (n - (j - i) < 50 || dy > FXM(3) || dy < -FXM(3)) {
                continue; /* the same bit of road, or bridge and road */
            }
            close += dist_xz(&s[i], &s[j]) < need;
        }
    }
    VRX_CHECK(lap > lap_lo && lap < lap_hi, "lap length");
    VRX_CHECK(asphalt == n, "asphalt all round");
    VRX_CHECK(high > top - FXM(0.1) && high < top + FXM(0.1) &&
                  low > -FXM(0.2), "heights as generated");
    printf("    lap %.0f m, height %.2f..%.2f m, %d pairs inside each "
           "other's barriers\n", (double)fx32_to_float(lap),
           (double)fx32_to_float(low), (double)fx32_to_float(high), close);
    for (i = n - 14; i < n; i++) {
        VRX_CHECK(s[i].center[1] > -FXM(0.05) && s[i].center[1] < FXM(0.05),
                  "grid on the flat");
    }
    scn = vrx_scenery_get();
    VRX_CHECK(scn != NULL, "scenery placed");
    for (i = 0; i < scn->post_count; i++) {
        posts += scn->post_ok[0][i] + scn->post_ok[1][i];
    }
    VRX_CHECK(posts + scn->posts_replaced > scn->post_count * 3 / 2, "barriers on both sides");
    marks = vrx_road_marks_init_circuit(vrx_circuit_get(circuit)->road_marks,
                                        NULL, 0);
    printf("    %d road marks, %d of %d posts\n", marks, posts,
           2 * scn->post_count);
    VRX_CHECK(marks > 300 && marks < VRX_ROAD_MARKS_MAX,
              "asphalt marks, none left out");
    vrx_road_marks_init(VRX_ROAD_MARKS_NONE);
}

VRX_TEST(maple_valley_layout)
{
    const vrx_raised *r;

    check_layout(VRX_CIRCUIT_MAPLE_VALLEY, FXM(935), FXM(965), FXM(5.0));
    r = vrx_raised_get();
    VRX_CHECK(r != NULL && r->open_first <= r->open_last,
              "a straight raised stretch with a bridge over a road");
}

VRX_TEST(trial_mountain_layout)
{
    check_layout(VRX_CIRCUIT_TRIAL_MOUNTAIN, FXM(885), FXM(915), FXM(2.5));
}

/* One lap from the grid with the slow test driver in car `car`. */
static void check_lap(int circuit, int car)
{
    static vrx_race race;
    uint8_t cars[VRX_RACE_MAX_CARS];
    int t = 0, places = 0, i;

    vrx_circuit_load(circuit);
    vrx_fx32_clear_flag();
    VRX_CHECK(vrx_circuit_race_cars(circuit, car, 6, cars) == car,
              "any car may race here");
    vrx_race_start_cars(&race, 6, 5, 1, cars);
    while (race.phase != VRX_RACE_FINISHED && t++ < 60 * 240) {
        vrx_sim_input in;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
    }
    for (i = 0; i < 6; i++) {
        places |= 1 << race.finish_place[i];
    }
    printf("    %s, car %d: finished at tick %u, opponents",
           vrx_circuit_get(circuit)->name, car,
           (unsigned)vrx_race_tick(&race));
    for (i = 1; i < 6; i++) {
        printf(" %u", (unsigned)race.finish_tick[i]);
    }
    printf("\n");
    VRX_CHECK(race.phase == VRX_RACE_FINISHED && places == 0x7E,
              "six finishers");
    VRX_CHECK(!vrx_fx32_saturated(), "no saturation");
}

VRX_TEST(asphalt_one_lap)
{
    check_lap(VRX_CIRCUIT_MAPLE_VALLEY, 0);
    check_lap(VRX_CIRCUIT_MAPLE_VALLEY, VRX_CAR_PARAMS_BUGGY);
    check_lap(VRX_CIRCUIT_TRIAL_MOUNTAIN, 0);
    check_lap(VRX_CIRCUIT_TRIAL_MOUNTAIN, VRX_CAR_PARAMS_BUGGY);
}

/* The start of the real race (Saturn runner commands 7,3,0 and 7,4,0). */
static uint32_t race_start_hash(int circuit)
{
    static vrx_race race;
    uint8_t cars[VRX_RACE_MAX_CARS];

    vrx_circuit_load(circuit);
    vrx_circuit_race_cars(circuit, 0, 6, cars);
    vrx_race_start_cars(&race, 6, 5, VRX_RACE_LAPS_DEFAULT, cars);
    while (race.player.tick < VRX_DETERMINISM_RACE_TICKS) {
        vrx_sim_input in;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
    }
    printf("    %s race %08x\n", vrx_circuit_get(circuit)->name,
           (unsigned)vrx_race_hash(&race));
    return vrx_race_hash(&race);
}

VRX_TEST(asphalt_race_starts_match)
{
    VRX_CHECK(race_start_hash(VRX_CIRCUIT_MAPLE_VALLEY) ==
                  vrx_determinism_maple_race_hash, "Maple Valley as recorded");
    VRX_CHECK(race_start_hash(VRX_CIRCUIT_TRIAL_MOUNTAIN) ==
                  vrx_determinism_trial_race_hash,
              "Trial Mountain as recorded");
    vrx_circuit_load(VRX_CIRCUIT_TEST);
}

/* The large scenery (D-SCN-1): tables within bounds, and nothing in the way
 * of the cars: at road level only tunnels come inside the barriers. */
static void check_props(int circuit)
{
    const vrx_track_segment *segs;
    const vrx_scenery *scn;
    const vrx_props *props;
    int n = vrx_circuit_load(circuit), i, j, k, bad = 0, inside = 0;

    segs = vrx_track_segments();
    scn = vrx_scenery_get();
    VRX_CHECK(scn != NULL && scn->props != NULL, "has large scenery");
    props = scn->props;
    VRX_CHECK(props->count <= VRX_PROPS_MAX, "room for every prop");
    for (i = 0; i < props->count; i++) {
        const vrx_prop *p = &props->prop[i];
        const vrx_prop_point *point = &props->point[p->first_point];

        bad += p->points > VRX_PROPS_MAX_POINTS;
        for (j = 0; j < p->faces; j++) {
            const vrx_prop_face *f = &props->face[p->first_face + j];

            for (k = 0; k < 4; k++) {
                bad += f->v[k] >= p->points;
            }
            bad += VRX_COLOR_BASE(f->color) >= VRX_COLOR_COUNT;
            bad += (f->flags & (VRX_PROP_NEAR | VRX_PROP_DISTANT)) == 0;
        }
        for (j = 0; j < p->points && p->kind != VRX_PROP_TUNNEL; j++) {
            fx32 x = p->x + (fx32)((int64_t)point[j].x * 65536 / 100);
            fx32 z = p->z + (fx32)((int64_t)point[j].z * 65536 / 100);

            for (k = 0; k < n && point[j].y < 300; k++) {
                int64_t dx = (int64_t)x - segs[k].center[0];
                int64_t dz = (int64_t)z - segs[k].center[2];
                int64_t lim = (int64_t)(segs[k].width >> 1) +
                              segs[k].barrier - FXM(0.5);

                if (dx * dx + dz * dz < lim * lim) {
                    inside++;
                    break;
                }
            }
        }
    }
    printf("    %s: %d props, %d barrier posts and %d trees replaced\n",
           vrx_circuit_get(circuit)->name, props->count, scn->posts_replaced,
           props->trees);
    VRX_CHECK(bad == 0, "faces, corners and colours exist");
    VRX_CHECK(inside == 0, "nothing on the road side of the barriers");
}

VRX_TEST(asphalt_large_scenery)
{
    check_props(VRX_CIRCUIT_TRIAL_MOUNTAIN);
    check_props(VRX_CIRCUIT_MAPLE_VALLEY);
    check_props(VRX_CIRCUIT_TEST);
    vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    VRX_CHECK(vrx_scenery_get()->props == NULL, "none on the dirt circuits");
    vrx_circuit_load(VRX_CIRCUIT_TEST);
}

const vrx_test_case vrx_asphalt_tests[] = {
    { "asphalt: large scenery", asphalt_large_scenery },
    { "asphalt: Maple Valley layout", maple_valley_layout },
    { "asphalt: Trial Mountain layout", trial_mountain_layout },
    { "asphalt: one lap, six cars", asphalt_one_lap },
    { "asphalt: race starts match", asphalt_race_starts_match },
};
const int vrx_asphalt_count =
    (int)(sizeof vrx_asphalt_tests / sizeof vrx_asphalt_tests[0]);
