#include "test_harness.h"

#include <string.h>

#include "core/vrx_sim.h"
#include "math/fx_trig.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_lap.h"
#include "world/vrx_track.h"

/* Lap timing tests (suite 13, S3c, D-S3-39/D-S3-40). Scripted positions
 * check the gate rules; the last tests drive the real car. */

static vrx_lap_state lap;
static uint32_t tick;

static void setup(void)
{
    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_lap_init(&lap);
    tick = 0;
}

/* One update on the centerline of segment `seg` (wrapped), half way to
 * the next one so the nearest segment is unambiguous. */
static vrx_lap_event at(int seg)
{
    const vrx_track_segment *segs = vrx_track_segments();
    const vrx_track_segment *a, *b;
    fx32 p[3];
    int i;

    seg = ((seg % 256) + 256) % 256;
    a = &segs[seg];
    b = &segs[(seg + 1) % 256];
    for (i = 0; i < 3; i++) {
        p[i] = (a->center[i] + b->center[i]) / 2;
    }
    return vrx_lap_update(&lap, p, ++tick);
}

/* Walk segment by segment from `from` to `to` (either direction);
 * returns the number of completed laps reported. */
static int walk(int from, int to)
{
    int done = 0;
    int dir = to >= from ? 1 : -1;
    int s;
    for (s = from; s != to + dir; s += dir) {
        done += at(s) == VRX_LAP_EVENT_COMPLETED;
    }
    return done;
}

VRX_TEST(lap_full_laps_count)
{
    setup();
    VRX_CHECK(walk(250, 255) == 0 && lap.phase == VRX_LAP_WAITING,
              "clock waits for the line");
    VRX_CHECK(at(256) == VRX_LAP_EVENT_STARTED, "first crossing starts");
    VRX_CHECK(walk(257, 511) == 0 && lap.next_checkpoint == 0,
              "all gates taken, line not crossed yet");
    VRX_CHECK(at(512) == VRX_LAP_EVENT_COMPLETED, "lap completes at the line");
    VRX_CHECK(lap.laps_completed == 1 && lap.last_ticks == 256 &&
              lap.best_ticks == 256, "256 one-tick steps = 256 ticks");
    /* Second lap 20 ticks slower: best stays. */
    tick += 20;
    VRX_CHECK(walk(513, 768) == 1, "second lap counts");
    VRX_CHECK(lap.last_ticks == 276 && lap.best_ticks == 256,
              "last updates, best keeps the faster lap");
}

VRX_TEST(lap_wiggle_and_reverse_never_count)
{
    int i, done = 0;

    setup();
    done += walk(250, 260);
    for (i = 0; i < 5; i++) {
        done += walk(260, 250);
        done += walk(250, 260);
    }
    VRX_CHECK(done == 0, "wiggling on the line counts nothing");
    VRX_CHECK(lap.next_checkpoint == 1, "the last forward crossing restarted");

    /* A whole lap backwards, then forwards over the line. */
    done = walk(260, -10) + walk(-10, 5);
    VRX_CHECK(done == 0 && lap.laps_completed == 0,
              "a reversed lap counts nothing");

    /* Right after a valid lap, wiggling must not add a second one. */
    done = walk(5, 260);
    VRX_CHECK(done == 1, "valid lap");
    done = walk(260, 250) + walk(250, 260);
    VRX_CHECK(done == 0 && lap.laps_completed == 1, "no extra lap at the line");
}

VRX_TEST(lap_infield_cut_never_counts)
{
    fx32 p[3] = { 0, 0, 0 };
    int x, done = 0;

    setup();
    walk(250, 266);
    /* Straight across the infield from x = 0 to x = -80, then home on the
     * road: gate 1 (top curve) is skipped. */
    for (x = 0; x >= -80; x--) {
        p[0] = fx32_from_int(x);
        p[2] = fx32_from_int(20);
        done += vrx_lap_update(&lap, p, ++tick) == VRX_LAP_EVENT_COMPLETED;
    }
    done += walk(119, 260);
    VRX_CHECK(done == 0 && lap.laps_completed == 0, "the cut lap is void");
    VRX_CHECK(lap.phase == VRX_LAP_RUNNING && lap.next_checkpoint == 1,
              "crossing the line starts a fresh lap");
    VRX_CHECK(walk(261, 513) == 1, "the next clean lap counts");

    /* Far off the road, parallel to it: gates are out of reach. */
    setup();
    walk(250, 258);
    for (x = 5; x < 60; x++) {
        p[0] = fx32_from_int(20); /* half width 6 + margin 9 = 15 m */
        p[2] = fx32_from_int(x);
        vrx_lap_update(&lap, p, ++tick);
    }
    VRX_CHECK(lap.next_checkpoint == 1, "no gate taken from 20 m off center");
}

VRX_TEST(lap_restart_keeps_last_and_best)
{
    setup();
    walk(250, 515);
    VRX_CHECK(lap.laps_completed == 1 && lap.best_ticks > 0, "one lap done");
    vrx_lap_restart(&lap);
    VRX_CHECK(lap.phase == VRX_LAP_UNSEEN && lap.laps_completed == 0 &&
              lap.current_ticks == 0, "current run cleared");
    VRX_CHECK(lap.best_ticks == 256 && lap.last_ticks == 256, "times kept");
    vrx_lap_init(&lap);
    VRX_CHECK(lap.best_ticks == 0 && lap.last_ticks == 0, "init clears all");
}

VRX_TEST(lap_standing_start)
{
    vrx_sim_state sim;
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    int i;

    setup();
    vrx_sim_reset(&sim);
    for (i = 0; i < 600; i++) {
        vrx_sim_step(&sim, &in);
        vrx_lap_update(&lap, sim.vehicle.position, sim.tick);
    }
    VRX_CHECK(lap.phase == VRX_LAP_ARMED && lap.current_ticks == 0,
              "10 s of idling does not start the clock");
    in.throttle = VRX_ONE;
    for (i = 0; i < 60; i++) {
        vrx_sim_step(&sim, &in);
        vrx_lap_update(&lap, sim.vehicle.position, sim.tick);
    }
    VRX_CHECK(lap.phase == VRX_LAP_RUNNING, "moving starts the clock");
    VRX_CHECK(lap.start_tick >= 600 && lap.start_tick <= 615,
              "within 0.25 s of the throttle");
    VRX_CHECK(lap.laps_completed == 0, "leaving the spawn is not a lap");
}

/* Test driver: steer at a point a few segments ahead, hold a speed the
 * 22.75 m minimum radius allows. Fixed point, so it is repeatable. */
static void drive(const vrx_sim_state *sim, vrx_sim_input *in)
{
    const vrx_track_segment *segs = vrx_track_segments();
    const vrx_vehicle_state *v = &sim->vehicle;
    const vrx_track_segment *aim = &segs[(sim->track_hint + 5) % 256];
    fx_vec3 vel = { v->velocity[0], VRX_ZERO, v->velocity[2] };
    fx32 speed = fx_vec3_len(vel);
    fx_turn want = fx_atan2(fx32_sub(aim->center[0], v->position[0]),
                            fx32_sub(aim->center[2], v->position[2]));
    int32_t err = (int16_t)(uint16_t)(want - v->rotation[0]);

    if (err > 2048) {
        err = 2048;
    } else if (err < -2048) {
        err = -2048;
    }
    in->steering = (fx32)err;
    in->throttle = speed < fx32_from_int(11) ? VRX_ONE : VRX_ZERO;
    in->brake = speed > fx32_from_int(13) ? VRX_ONE : VRX_ZERO;
}

VRX_TEST(lap_simulated_drive)
{
    vrx_sim_state sim;
    vrx_sim_input in;
    uint32_t first[2] = { 0, 0 };
    int run, on_road;

    for (run = 0; run < 2; run++) {
        setup();
        vrx_sim_reset(&sim);
        vrx_fx32_clear_flag();
        on_road = 1;
        while (lap.laps_completed < 2 && sim.tick < 60 * 180) {
            drive(&sim, &in);
            vrx_sim_step(&sim, &in);
            on_road &= sim.surface == VRX_SURFACE_DRY_ASPHALT;
            if (vrx_lap_update(&lap, sim.vehicle.position, sim.tick) ==
                    VRX_LAP_EVENT_COMPLETED && lap.laps_completed == 1) {
                first[run] = lap.last_ticks;
            }
        }
        VRX_CHECK(lap.laps_completed == 2, "two full laps driven");
        VRX_CHECK(on_road, "the car stays on the road");
        VRX_CHECK(!vrx_fx32_saturated(), "no saturation over two laps");
    }
    printf("    lap 1 %.2f s, lap 2 %.2f s\n", first[0] / 60.0,
           lap.last_ticks / 60.0);
    VRX_CHECK(first[0] == first[1], "same lap time on every run");
    /* 489 m at 11-13 m/s is 38-45 s. */
    VRX_CHECK(first[0] > 60 * 35 && first[0] < 60 * 50, "lap 1 time sane");
    VRX_CHECK(lap.last_ticks < first[0], "flying lap beats standing start");
    VRX_CHECK(lap.best_ticks == lap.last_ticks, "best = the faster lap");
}

/* Flat out with the wheel held slightly to the outside, the car rides the
 * barrier all the way round (5.6 laps in 120 s, measured 2026-12-19). Those laps must count (integration of S3b-5 + S3c). */
VRX_TEST(lap_along_the_barrier_counts)
{
    vrx_sim_state sim;
    vrx_sim_input in = { VRX_ONE, VRX_ZERO, 256 };
    int t, contacts = 0;

    setup();
    vrx_sim_reset(&sim);
    for (t = 0; t < 60 * 120; t++) {
        vrx_sim_step(&sim, &in);
        contacts += sim.barrier_contact;
        vrx_lap_update(&lap, sim.vehicle.position, sim.tick);
    }
    printf("    along the barrier: %u laps in 120 s, %d contact ticks\n",
           (unsigned)lap.laps_completed, contacts);
    VRX_CHECK(contacts > 600, "the car rides the barrier");
    VRX_CHECK(lap.laps_completed == 5, "laps along the barrier count");
}

const vrx_test_case vrx_lap_tests[] = {
    { "lap: full laps count", lap_full_laps_count },
    { "lap: wiggle and reverse never count", lap_wiggle_and_reverse_never_count },
    { "lap: infield cut never counts", lap_infield_cut_never_counts },
    { "lap: restart keeps last and best", lap_restart_keeps_last_and_best },
    { "lap: standing start", lap_standing_start },
    { "lap: simulated drive on the circuit", lap_simulated_drive },
    { "lap: along the barrier counts", lap_along_the_barrier_counts },
};
const int vrx_lap_count = (int)(sizeof(vrx_lap_tests) /
                                sizeof(vrx_lap_tests[0]));
