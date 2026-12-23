#include "test_harness.h"

#include <string.h>

#include "ai/vrx_ghost.h"
#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_scene.h"
#include "world/vrx_circuits.h"
#include "world/vrx_weather.h"

/* Time trial (suite 31, D-GHO-1..). */

static vrx_ghost_run g_run;
static vrx_ghost g_loaded;
static uint8_t g_bytes[VRX_GHOST_SAVE_MAX];

/* A lap round the loaded track in `ticks`, evenly, through the lap states a
 * race would give. Returns what the tick over the line did. */
static int drive(vrx_ghost_run *run, vrx_lap_state *lap, uint32_t ticks)
{
    const vrx_track *trk = vrx_track_get();
    int n = trk->header.segment_count;
    vrx_vehicle_state body;
    uint32_t t;

    memset(&body, 0, sizeof body);
    for (t = 0; t <= ticks; t++) {
        int seg = (int)((uint64_t)t * (uint32_t)n / ticks) % n;
        vrx_lap_event event = VRX_LAP_EVENT_NONE;

        seg = (seg + trk->checkpoints[0]) % n;
        memcpy(body.position, vrx_track_segments()[seg].center,
               sizeof body.position);
        body.rotation[0] = (fx_turn)(t * 100u);
        lap->segment = (int16_t)seg;
        lap->phase = VRX_LAP_RUNNING;
        lap->current_ticks = t;
        if (t == ticks) {
            event = VRX_LAP_EVENT_COMPLETED;
            lap->last_ticks = ticks;
            lap->current_ticks = 0;
        } else if (t == 0) {
            if (lap->last_ticks != 0) {
                continue; /* the tick that ended the lap before */
            }
            event = VRX_LAP_EVENT_STARTED;
        }
        if (vrx_ghost_run_tick(run, lap, event, &body)) {
            return 1;
        }
    }
    return 0;
}

VRX_TEST(ghost_best_lap)
{
    vrx_lap_state lap;
    vrx_vehicle_state body;

    vrx_weather_set(VRX_WEATHER_DRY);
    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_TEST) > 0);
    memset(&g_run, 0, sizeof g_run);
    vrx_lap_init(&lap);
    vrx_ghost_run_begin(&g_run);
    VRX_ASSERT(!vrx_ghost_pose(&g_run.best, 0, &body));
    VRX_ASSERT(drive(&g_run, &lap, 1802) == 1);
    VRX_CHECK(g_run.best.ticks == 1802 && g_run.improved &&
              g_run.result == 0, "the first lap is the best");
    VRX_CHECK(!g_run.has_delta, "nothing to compare with yet");

    VRX_ASSERT(drive(&g_run, &lap, 1862) == 0);
    VRX_CHECK(g_run.best.ticks == 1802 && !g_run.improved &&
              g_run.result == 60, "a slower lap keeps the ghost");

    VRX_ASSERT(drive(&g_run, &lap, 1702) == 1);
    VRX_CHECK(g_run.best.ticks == 1702 && g_run.improved &&
              g_run.result == -100, "a faster one replaces it");

    /* Poses: in place on a sample, between two, and up to the line. */
    VRX_ASSERT(vrx_ghost_pose(&g_run.best, 400, &body));
    VRX_ASSERT(body.rotation[0] == (fx_turn)40000u);
    VRX_ASSERT(vrx_ghost_pose(&g_run.best, 402, &body));
    VRX_ASSERT(body.rotation[0] == (fx_turn)40200u);
    VRX_ASSERT(vrx_ghost_pose(&g_run.best, 1701, &body));
    VRX_ASSERT(body.rotation[0] == (fx_turn)(1701u * 100u));
    VRX_CHECK(!vrx_ghost_pose(&g_run.best, 1702, &body), "over the line");

    /* Another road: not its ghost. */
    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_MAPLE_VALLEY) > 0);
    vrx_ghost_run_begin(&g_run);
    VRX_ASSERT(g_run.best.ticks == 0);
}

VRX_TEST(ghost_delta)
{
    vrx_lap_state lap;
    vrx_vehicle_state body;
    uint32_t t;

    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8) > 0);
    memset(&g_run, 0, sizeof g_run);
    vrx_lap_init(&lap);
    vrx_ghost_run_begin(&g_run);
    VRX_ASSERT(drive(&g_run, &lap, 1500) == 1);
    /* Twice as slow for ten segments. */
    memset(&body, 0, sizeof body);
    for (t = 1; t <= 200; t++) {
        const vrx_track *trk = vrx_track_get();
        int n = trk->header.segment_count;

        lap.current_ticks = t;
        lap.segment = (int16_t)((trk->checkpoints[0] + (int)t * n / 3000) % n);
        VRX_ASSERT(!vrx_ghost_run_tick(&g_run, &lap, VRX_LAP_EVENT_NONE,
                                       &body));
    }
    VRX_ASSERT(g_run.has_delta && g_run.delta >= 80 && g_run.delta <= 100);
}

VRX_TEST(ghost_save)
{
    vrx_lap_state lap;
    uint32_t size;

    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_TEST) > 0);
    memset(&g_run, 0, sizeof g_run);
    vrx_lap_init(&lap);
    vrx_ghost_run_begin(&g_run);
    VRX_ASSERT(drive(&g_run, &lap, 1803) == 1);
    size = vrx_ghost_save(&g_run.best, 0x010203u, g_bytes);
    VRX_ASSERT(size > 0 && size <= VRX_GHOST_SAVE_MAX);
    memset(&g_loaded, 0, sizeof g_loaded);
    VRX_ASSERT(vrx_ghost_load(&g_loaded, 0x010203u, g_bytes, size));
    VRX_ASSERT(g_loaded.ticks == 1803 && g_loaded.count == g_run.best.count &&
               g_loaded.track_hash == g_run.best.track_hash);
    VRX_ASSERT(memcmp(g_loaded.sample, g_run.best.sample,
                      g_loaded.count * sizeof g_loaded.sample[0]) == 0 &&
               memcmp(g_loaded.reached, g_run.best.reached,
                      g_loaded.segments * sizeof g_loaded.reached[0]) == 0);
    VRX_CHECK(!vrx_ghost_load(&g_loaded, 0x010204u, g_bytes, size) &&
              g_loaded.ticks == 0, "another car, course or weather");
    VRX_CHECK(!vrx_ghost_load(&g_loaded, 0x010203u, g_bytes, size - 1),
              "cut off");
    VRX_CHECK(!vrx_ghost_load(&g_loaded, 0x010203u, g_bytes, 0), "no file");
    g_bytes[size / 2] ^= 1;
    VRX_CHECK(!vrx_ghost_load(&g_loaded, 0x010203u, g_bytes, size),
              "damaged");
}

/* A race of one without an end. */
VRX_TEST(ghost_endless_race)
{
    static vrx_race r;
    vrx_hud_race hud;

    VRX_ASSERT(vrx_circuit_load(VRX_CIRCUIT_TEST) > 0);
    vrx_race_start_cars(&r, 1, 0, 1, NULL);
    vrx_race_set_endless(&r);
    VRX_ASSERT(r.car_count == 1 && r.phase == VRX_RACE_COUNTDOWN);
    r.crossings[0] = 7;
    vrx_hud_race_get(&hud, &r);
    VRX_ASSERT(hud.lap == 7 && hud.laps == 0);
}

/* The ghost is in the picture, mixed with it; without it nothing changes. */
VRX_TEST(ghost_picture)
{
    static uint8_t plain[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * 3];
    static uint8_t with[sizeof plain];
    vrx_render_scene scene, ghost;
    vrx_sim_state sim;
    int i, differ = 0;

    vrx_sim_reset(&sim);
    memset(&scene, 0, sizeof scene);
    vrx_scene_set_car(&scene, &sim);
    scene.draw_ground = 1;
    scene.camera_follow = 1;
    ghost = scene;
    ghost.car_position[0] += 3 * VRX_ONE;
    ghost.car_position[2] += 6 * VRX_ONE;
    vrx_render_init(NULL);
    vrx_render_frame(&scene, plain, NULL);
    vrx_render_set_ghost(&ghost, 0.6f);
    vrx_render_frame(&scene, with, NULL);
    for (i = 0; i < (int)sizeof plain; i += 3) {
        differ += memcmp(&plain[i], &with[i], 3) != 0;
    }
    VRX_CHECK(differ > 500 && differ < 60000, "a car's worth of pixels");
    vrx_render_set_ghost(&ghost, 0.0f);
    vrx_render_frame(&scene, with, NULL);
    VRX_ASSERT(memcmp(plain, with, sizeof plain) == 0);
    vrx_render_set_ghost(NULL, 0.0f);
}


/* The Saturn's small save (D-SFT-3), of a real lap: the test driver's. */
VRX_TEST(ghost_pack)
{
    static vrx_race race;
    static vrx_ghost back;
    static uint8_t small[VRX_GHOST_PACK_MAX];
    uint8_t cars[VRX_RACE_MAX_CARS] = { 0 };
    uint32_t size, key, serial, t;
    fx32 worst = 0;
    int i, late = 0;

    vrx_weather_set(VRX_WEATHER_DRY);
    vrx_circuit_load(VRX_CIRCUIT_MAPLE_VALLEY);
    vrx_race_start_cars(&race, 1, 0, 1, cars);
    vrx_race_set_endless(&race);
    memset(&g_run, 0, sizeof g_run);
    vrx_ghost_run_begin(&g_run);
    for (t = 0; t < 20000u; t++) {
        vrx_sim_input input;

        vrx_determinism_drive(&race.player, &input);
        vrx_race_step(&race, &input);
        if (vrx_ghost_run_tick(&g_run, &race.lap[0], race.last_event[0],
                               vrx_race_body(&race, 0))) {
            break;
        }
    }
    VRX_CHECK(g_run.best.ticks > 0, "small save");
    size = vrx_ghost_pack(&g_run.best, 0x010203u, 7u, small);
    VRX_CHECK(size > 0 && size < 40u + g_run.best.ticks / 60u * 31u + 60u, "small save");
    VRX_CHECK(vrx_ghost_packed(small, size, &key, &serial), "small save");
    VRX_CHECK((int)key == 0x010203, "key");
    VRX_CHECK((int)serial == 7, "serial");
    VRX_CHECK(!vrx_ghost_unpack(&back, 0x010204u, small, size), "small save");
    VRX_CHECK(vrx_ghost_unpack(&back, 0x010203u, small, size), "small save");
    VRX_CHECK((int)back.ticks == (int)g_run.best.ticks, "back.ticks");
    VRX_CHECK(back.count == g_run.best.count, "back.count");
    for (t = 0; t < back.ticks; t++) {
        vrx_vehicle_state a, b;

        VRX_CHECK(vrx_ghost_pose(&g_run.best, t, &a), "small save");
        VRX_CHECK(vrx_ghost_pose(&back, t, &b), "small save");
        for (i = 0; i < 3; i++) {
            fx32 d = a.position[i] - b.position[i];

            d = d < 0 ? -d : d;
            worst = d > worst ? d : worst;
        }
    }
    VRX_CHECK(worst < VRX_ONE / 2, "small save");
    for (i = 0; i < back.segments; i++) {
        int d = back.reached[i] - g_run.best.reached[i];

        d = d < 0 ? -d : d;
        late = d > late ? d : late;
    }
    VRX_CHECK(late <= 6, "small save");
    small[80] ^= 1;
    VRX_CHECK(!vrx_ghost_unpack(&back, 0x010203u, small, size), "small save");
    vrx_circuit_load(VRX_CIRCUIT_TEST);
    small[80] ^= 1;
    VRX_CHECK(!vrx_ghost_unpack(&back, 0x010203u, small, size), "small save");
}

const vrx_test_case vrx_ghost_tests[] = {
    { "ghost: best lap", ghost_best_lap },
    { "ghost: difference on the way", ghost_delta },
    { "ghost: save", ghost_save },
    { "ghost: a race without an end", ghost_endless_race },
    { "ghost: picture", ghost_picture },
    { "ghost: small save", ghost_pack },
};
const int vrx_ghost_count =
    (int)(sizeof vrx_ghost_tests / sizeof vrx_ghost_tests[0]);
