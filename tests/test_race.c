#include "test_harness.h"

#include <stdlib.h>
#include <string.h>

#include "ai/vrx_line.h"
#include "ai/vrx_opponent.h"
#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "core/vrx_sim.h"
#include "graphics/vrx_hud.h"
#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_road_quads.h"
#include "graphics/vrx_scene.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "physics/vrx_contact.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_lap.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

/* Race tests (suite 18, S5): several cars, lines, opponents, contact,
 * grid and positions (D-S5-13..18). */

static vrx_race g_race;

static void track_setup(void)
{
    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
}

/* ---- S5-1: several cars --------------------------------------------- */

/* A race of one car is the S4 game: same state and lap, bit for bit. */
VRX_TEST(race_one_car_is_the_old_game)
{
    vrx_sim_state sim;
    vrx_lap_state lap;
    uint32_t t;
    int same = 1;

    track_setup();
    vrx_sim_reset(&sim);
    vrx_lap_init(&lap);
    vrx_race_init(&g_race, 1);
    for (t = 0; t < 1200; t++) {
        vrx_sim_input in;

        vrx_determinism_drive(&sim, &in);
        vrx_sim_step(&sim, &in);
        vrx_lap_update(&lap, sim.vehicle.position, sim.tick);
        vrx_determinism_drive(&g_race.player, &in);
        vrx_race_step(&g_race, &in);
        same &= vrx_state_hash(&sim) == vrx_state_hash(&g_race.player);
    }
    VRX_CHECK(same, "player state as without the race");
    VRX_CHECK(memcmp(&lap, &g_race.lap[0], sizeof lap) == 0,
              "player lap as without the race");
    VRX_CHECK(vrx_race_tick(&g_race) == 1200, "race tick is the player's");
    VRX_CHECK(vrx_race_body(&g_race, 1) == NULL, "no car 1");
}

/* Six cars, opponents parked: the player is still unchanged, the parked
 * cars do not move and every car has its own lap state. */
VRX_TEST(race_six_cars_parked)
{
    vrx_sim_state sim;
    uint32_t t;
    int i, still = 1;

    track_setup();
    vrx_sim_reset(&sim);
    vrx_race_init(&g_race, 6);
    for (i = 1; i < 6; i++) {
        /* On the far straight (x = -80), facing -Z. */
        vrx_opponent_place(&g_race.opponent[i - 1], fx32_from_int(-80),
                           fx32_from_int(40 - 10 * i), (fx_turn)32768);
    }
    for (t = 0; t < 600; t++) {
        vrx_sim_input in;

        vrx_determinism_drive(&sim, &in);
        vrx_sim_step(&sim, &in);
        vrx_race_step(&g_race, &in);
    }
    VRX_CHECK(vrx_state_hash(&sim) == vrx_state_hash(&g_race.player),
              "player unchanged by parked cars");
    for (i = 1; i < 6; i++) {
        const vrx_vehicle_state *b = vrx_race_body(&g_race, i);

        still &= b != NULL && b->position[0] == fx32_from_int(-80) &&
                 b->position[2] == fx32_from_int(40 - 10 * i);
        still &= g_race.lap[i].phase == VRX_LAP_WAITING;
    }
    VRX_CHECK(still, "parked cars stay put, lap clocks wait");
    VRX_CHECK(g_race.lap[0].phase == VRX_LAP_RUNNING,
              "player's clock runs");
    VRX_CHECK(vrx_race_segment(&g_race, 3) > 100 &&
                  vrx_race_segment(&g_race, 3) < 156,
              "car 3 found on the far straight");
}

/* Opponent cars reach both backends in their own colours. */
static uint8_t g_fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                    VRX_RENDER_BYTES_PER_PIXEL];

VRX_TEST(race_opponents_drawn)
{
    static vrx_render_scene opp[2];
    static vrx_car_spin spin[2];
    static vrx_quad storage[700];
    vrx_render_scene scene;
    vrx_quad_list list;
    vrx_view view;
    vrx_opponent o;
    vrx_sim_state sim;
    int px[2] = { 0, 0 }, qx[2] = { 0, 0 };
    size_t i;
    int k;

    track_setup();
    vrx_scenery_init();
    vrx_render_init(NULL);
    vrx_sim_reset(&sim);
    memset(&scene, 0, sizeof scene);
    vrx_scene_set_car(&scene, &sim);
    scene.draw_ground = 1;
    scene.draw_track = 1;
    scene.draw_scenery = 1;
    scene.camera_follow = 0;
    scene.camera_look_at = 1;
    scene.camera_position[1] = fx32_from_int(3);
    scene.camera_position[2] = fx32_from_int(-8);
    scene.camera_target[2] = fx32_from_int(10);
    for (k = 0; k < 2; k++) {
        vrx_opponent_reset(&o);
        vrx_opponent_place(&o, fx32_from_int(k ? 3 : -3),
                           fx32_from_int(12 + 8 * k), 0);
        memset(&opp[k], 0, sizeof opp[k]);
        vrx_scene_set_body(&opp[k], &o.body, 0);
    }

    vrx_render_set_opponents(opp, 2);
    vrx_render_frame(&scene, g_fb, NULL);
    for (i = 0; i < sizeof g_fb; i += 3) {
        for (k = 0; k < 2; k++) {
            px[k] += memcmp(&g_fb[i], vrx_palette[VRX_COLOR_OPPONENT + k],
                            3) == 0;
        }
    }
    vrx_render_set_opponents(NULL, 0);
    /* 100: the car models of 2026-12-20 show glass and lights too. */
    VRX_CHECK(px[0] > 100 && px[1] > 100, "PC: both opponents visible");

    vrx_road_quads_init();
    memset(spin, 0, sizeof spin);
    vrx_quad_list_init(&list, storage, 700);
    vrx_view_set(&view, &scene);
    vrx_object_quads_set_opponents(opp, spin, 2);
    vrx_object_quads_add(&list, &view, &scene, &spin[0], 0);
    vrx_object_quads_set_opponents(NULL, NULL, 0);
    for (i = 0; i < list.count; i++) {
        for (k = 0; k < 2; k++) {
            qx[k] += list.quads[i].color == VRX_COLOR_OPPONENT + k;
        }
    }
    VRX_CHECK(qx[0] >= 3 && qx[1] >= 3, "quads: both opponents drawn");
}


/* ---- S5-2: racing and overtaking lines ------------------------------ */

static fx32 absf(fx32 x)
{
    return x < 0 ? -x : x;
}

VRX_TEST(line_on_the_road_and_smooth)
{
    const vrx_track_segment *segs;
    int n, i, line, inside = 1, smooth = 1;

    track_setup();
    n = vrx_line_init();
    segs = vrx_track_segments();
    VRX_CHECK(n == 256 && vrx_line_count() == 256, "line per segment");
    for (line = 0; line < VRX_LINE_COUNT; line++) {
        for (i = 0; i < n; i++) {
            fx32 o = vrx_line_offset(line, i);
            fx32 d = vrx_line_offset(line, i + 1) - o;

            inside &= absf(o) <= segs[i].width / 2 - VRX_LINE_EDGE;
            smooth &= absf(d) < VRX_HALF;
        }
    }
    VRX_CHECK(inside, "both lines 1.5 m inside the road edge");
    VRX_CHECK(smooth, "no step over 0.5 m between segments");
    VRX_CHECK(vrx_line_offset(0, -1) == vrx_line_offset(0, 255) &&
                  vrx_line_offset(0, 256) == vrx_line_offset(0, 0),
              "segment index wraps");
}

/* Circuit v1 turns left: out wide on the straights, in at the apex; the
 * overtaking line runs well inside the racing line in both places. */
VRX_TEST(line_shape_on_circuit_v1)
{
    static const int straight[2] = { 0, 128 }, apex[2] = { 64, 192 };
    int k;

    track_setup();
    vrx_line_init();
    for (k = 0; k < 2; k++) {
        fx32 rs = vrx_line_offset(VRX_LINE_RACING, straight[k]);
        fx32 ra = vrx_line_offset(VRX_LINE_RACING, apex[k]);

        VRX_CHECK(rs > 3 * VRX_ONE, "racing line wide on the straight");
        VRX_CHECK(ra < -4 * VRX_ONE, "racing line inside at the apex");
        VRX_CHECK(rs - vrx_line_offset(VRX_LINE_OVERTAKE, straight[k]) >
                      3 * VRX_ONE,
                  "overtaking line 3 m inside on the straight");
        VRX_CHECK(vrx_line_offset(VRX_LINE_OVERTAKE, apex[k]) - ra >
                      3 * VRX_ONE,
                  "overtaking line 3 m wide at the apex");
    }
}

VRX_TEST(line_speeds)
{
    int n, i, line, ok = 1, brake = 1;

    track_setup();
    n = vrx_line_init();
    for (line = 0; line < VRX_LINE_COUNT; line++) {
        for (i = 0; i < n; i++) {
            fx32 v = vrx_line_speed(line, i), w = vrx_line_speed(line, i + 1);
            fx32 a[2], b[2];
            fx_vec3 d;

            ok &= v > 10 * VRX_ONE && v <= VRX_LINE_V_TOP;
            vrx_line_point(i, line ? VRX_ONE : 0, a);
            vrx_line_point(i + 1, line ? VRX_ONE : 0, b);
            d.x = b[0] - a[0];
            d.y = 0;
            d.z = b[1] - a[1];
            /* v^2 <= w^2 + 2 a ds, with 1 % slack for rounding. */
            brake &= (int64_t)v * v <=
                     ((int64_t)w * w +
                      (int64_t)2 * VRX_LINE_A_BRAKE * fx_vec3_len(d)) /
                         100 * 101;
        }
    }
    VRX_CHECK(ok, "speeds between 10 m/s and the top speed");
    VRX_CHECK(brake, "every slowdown reachable at the braking limit");
    VRX_CHECK(vrx_line_speed(0, 64) < 20 * VRX_ONE &&
                  vrx_line_speed(0, 64) > 15 * VRX_ONE,
              "40 m curve taken at 15-20 m/s");
    VRX_CHECK(vrx_line_speed(0, 116) > 30 * VRX_ONE,
              "over 30 m/s down the straight");
}

VRX_TEST(line_sqrt)
{
    VRX_CHECK(vrx_line_sqrt(4 * VRX_ONE) == 2 * VRX_ONE, "sqrt 4");
    VRX_CHECK(vrx_line_sqrt(2 * VRX_ONE) == 92681, "sqrt 2 rounded down");
    VRX_CHECK(vrx_line_sqrt(0) == 0 && vrx_line_sqrt(-5) == 0, "sqrt <= 0");
    VRX_CHECK(vrx_line_sqrt(VRX_INT32_MAX_FX) == 11863283, "sqrt of max");
}


/* ---- S5-3: opponent control ----------------------------------------- */

/* Opponent k on line `line` at segment seg, facing along the track. */
static void put(int k, int seg, int line, int held)
{
    const vrx_track_segment *sg = &vrx_track_segments()[seg];
    vrx_opponent *o = &g_race.opponent[k - 1];
    fx32 p[2];

    vrx_line_point(seg, line ? VRX_ONE : 0, p);
    vrx_opponent_place(o, p[0], p[1], fx_atan2(sg->tangent[0], sg->tangent[2]));
    o->held = (uint16_t)held;
    o->line = (uint16_t)line;
    o->blend = line ? VRX_ONE : 0;
}

/* Player parked off the road, braking, out of everyone's way. */
static void park_player(void)
{
    g_race.player.vehicle.position[0] = fx32_from_int(-40);
}

static void race_run(int ticks)
{
    static const vrx_sim_input brake = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    int t;

    for (t = 0; t < ticks; t++) {
        vrx_race_step(&g_race, &brake);
    }
}

static fx32 gap(int a, int b)
{
    const vrx_vehicle_state *x = vrx_race_body(&g_race, a);
    const vrx_vehicle_state *y = vrx_race_body(&g_race, b);
    fx_vec3 d = { x->position[0] - y->position[0], 0,
                  x->position[2] - y->position[2] };
    return fx_vec3_len(d);
}

VRX_TEST(opponent_follows_the_racing_line)
{
    vrx_opponent *o;
    fx32 worst = 0;
    int t, barrier = 0;

    track_setup();
    vrx_race_init(&g_race, 2);
    park_player();
    put(1, 252, VRX_LINE_RACING, 0);
    o = &g_race.opponent[0];
    for (t = 0; t < 60 * 75; t++) {
        vrx_track_hit h;

        race_run(1);
        barrier += o->barrier_contact;
        vrx_track_detect(o->body.position, o->track_hint, &h);
        if (t > 120) {
            fx32 d = absf(h.lateral_offset -
                          vrx_line_offset(VRX_LINE_RACING, h.segment));
            worst = d > worst ? d : worst;
        }
    }
    printf("    3 laps: best %u ticks, worst %.2f m off the line\n",
           (unsigned)g_race.lap[1].best_ticks, fx32_to_float(worst));
    VRX_CHECK(g_race.lap[1].laps_completed >= 3, "three laps in 75 s");
    VRX_CHECK(g_race.lap[1].best_ticks > 20 * 60 &&
                  g_race.lap[1].best_ticks < 26 * 60,
              "lap between 20 and 26 s");
    VRX_CHECK(worst < VRX_ONE, "within 1 m of the line");
    VRX_CHECK(barrier == 0, "never touches the barrier");
    VRX_CHECK(o->line == VRX_LINE_RACING, "nobody to overtake");
}

/* A parked car on the racing line: go round it on the overtaking line,
 * then come back. */
VRX_TEST(opponent_overtakes_a_parked_car)
{
    fx32 closest = 1 << 30;
    int t, used_overtake = 0;

    track_setup();
    vrx_race_init(&g_race, 3);
    park_player();
    put(1, 240, VRX_LINE_RACING, 0);
    put(2, 20, VRX_LINE_RACING, 1); /* parked on the straight */
    for (t = 0; t < 60 * 12; t++) {
        fx32 d;

        race_run(1);
        used_overtake |= g_race.opponent[0].line == VRX_LINE_OVERTAKE;
        d = gap(1, 2);
        closest = d < closest ? d : closest;
    }
    printf("    closest %.2f m\n", fx32_to_float(closest));
    VRX_CHECK(used_overtake, "took the overtaking line");
    VRX_CHECK(closest > 2 * VRX_ONE, "passed with room");
    VRX_CHECK(g_race.opponent[0].track_hint > 60 &&
                  g_race.opponent[0].track_hint < 200,
              "well past it");
    VRX_CHECK(g_race.opponent[0].line == VRX_LINE_RACING,
              "back on the racing line");
}

/* Both lines blocked by parked cars side by side: wait behind them. */
VRX_TEST(opponent_waits_when_both_lines_are_blocked)
{
    fx32 closest = 1 << 30;
    int t;

    track_setup();
    vrx_race_init(&g_race, 4);
    park_player();
    put(1, 240, VRX_LINE_RACING, 0);
    put(2, 20, VRX_LINE_RACING, 1);
    put(3, 20, VRX_LINE_OVERTAKE, 1);
    for (t = 0; t < 60 * 15; t++) {
        fx32 a, b;

        race_run(1);
        a = gap(1, 2);
        b = gap(1, 3);
        a = a < b ? a : b;
        closest = a < closest ? a : closest;
    }
    printf("    closest %.2f m, speed %.2f m/s\n", fx32_to_float(closest),
           fx32_to_float(g_race.opponent[0].body.wheel_speed[0]));
    VRX_CHECK(closest > 4 * VRX_ONE, "stops a car length behind");
    VRX_CHECK(g_race.opponent[0].body.wheel_speed[0] < VRX_HALF,
              "standing");
}

/* Same start, same race: bit-identical. */
VRX_TEST(opponent_runs_repeat)
{
    vrx_vehicle_state first[5];
    int run, k, same = 1;

    for (run = 0; run < 2; run++) {
        track_setup();
        vrx_race_init(&g_race, 6);
        park_player();
        for (k = 1; k < 6; k++) {
            put(k, 250 - 7 * k, k & 1, 0);
            g_race.opponent[k - 1].skill = VRX_ONE - 2600 * (5 - k);
        }
        race_run(60 * 30);
        for (k = 0; k < 5; k++) {
            if (run == 0) {
                first[k] = g_race.opponent[k].body;
            } else {
                same &= memcmp(&first[k], &g_race.opponent[k].body,
                               sizeof first[k]) == 0;
            }
        }
    }
    VRX_CHECK(same, "two runs give the same cars");
}


/* ---- S5-4: car-to-car contact --------------------------------------- */

static vrx_vehicle_state car_at(fx32 x, fx32 z, fx_turn yaw, fx32 vx, fx32 vz)
{
    vrx_opponent o;

    vrx_opponent_reset(&o);
    o.body.position[0] = x;
    o.body.position[2] = z;
    o.body.rotation[0] = yaw;
    o.body.velocity[0] = vx;
    o.body.velocity[2] = vz;
    return o.body;
}

static int apart(const vrx_vehicle_state *a, const vrx_vehicle_state *b)
{
    int i, j;

    for (i = 0; i < VRX_CONTACT_CIRCLES; i++) {
        for (j = 0; j < VRX_CONTACT_CIRCLES; j++) {
            fx32 p[2], q[2];
            fx_vec3 d;

            vrx_contact_circle(a, i, p);
            vrx_contact_circle(b, j, q);
            d.x = q[0] - p[0];
            d.y = 0;
            d.z = q[1] - p[1];
            if (fx_vec3_len(d) < 2 * VRX_CONTACT_RADIUS - 64) {
                return 0;
            }
        }
    }
    return 1;
}

/* Side by side, closing at 4 m/s: pushed apart and moving apart, momentum
 * kept. The middle of the body is 0.35 m ahead of the CoM, so a side
 * hit also turns the cars a little. */
VRX_TEST(contact_side_by_side)
{
    vrx_vehicle_state a = car_at(0, 0, 0, 2 * VRX_ONE, 10 * VRX_ONE);
    vrx_vehicle_state b = car_at(fx32_from_float(1.5f), 0, 0, -2 * VRX_ONE,
                                 10 * VRX_ONE);
    fx32 sum = a.velocity[0] + b.velocity[0];

    VRX_CHECK(vrx_contact_solve(&a, &b) == 1, "touch");
    VRX_CHECK(apart(&a, &b), "no overlap left");
    VRX_CHECK(a.velocity[0] < 0 && b.velocity[0] > 0, "moving apart");
    VRX_CHECK(b.velocity[0] - a.velocity[0] > fx32_from_float(0.3f) &&
                  b.velocity[0] - a.velocity[0] < fx32_from_float(0.8f),
              "separating at 0.3-0.8 m/s");
    VRX_CHECK(abs(a.velocity[0] + b.velocity[0] - sum) <= 2,
              "momentum kept");
    VRX_CHECK(a.velocity[2] == 10 * VRX_ONE && b.velocity[2] == 10 * VRX_ONE,
              "no friction along: same speed forward");
    VRX_CHECK(abs(a.angular_velocity[1]) < fx32_from_float(0.6f) &&
                  a.angular_velocity[1] == -b.angular_velocity[1],
              "equal and opposite turn under 0.6 rad/s");
}

/* Nose into the rear corner of a car ahead: both turn. */
VRX_TEST(contact_off_centre_turns_both)
{
    vrx_vehicle_state a = car_at(0, 0, 0, 0, 12 * VRX_ONE);
    vrx_vehicle_state b = car_at(fx32_from_float(1.0f),
                                 fx32_from_float(3.2f), 0, 0, 6 * VRX_ONE);

    VRX_CHECK(vrx_contact_solve(&a, &b) == 1, "touch");
    VRX_CHECK(a.velocity[2] < 12 * VRX_ONE && b.velocity[2] > 6 * VRX_ONE,
              "speed passed forward");
    VRX_CHECK(a.angular_velocity[1] != 0 && b.angular_velocity[1] != 0,
              "both turn");
    VRX_CHECK(apart(&a, &b), "no overlap left");
}

VRX_TEST(contact_none_leaves_cars_alone)
{
    vrx_vehicle_state a = car_at(0, 0, 0, VRX_ONE, 0);
    vrx_vehicle_state b = car_at(fx32_from_float(1.75f), 0, 0, -VRX_ONE, 0);
    vrx_vehicle_state a0 = a, b0 = b;

    VRX_CHECK(vrx_contact_solve(&a, &b) == 0, "1.75 m apart: no touch");
    VRX_CHECK(memcmp(&a, &a0, sizeof a) == 0 && memcmp(&b, &b0, sizeof b) == 0,
              "untouched");
    b = car_at(0, 7 * VRX_ONE, 0, 0, 0);
    VRX_CHECK(vrx_contact_solve(&a, &b) == 0, "far: no touch");
}

/* In a race: an opponent dropped onto the player is pushed off it. */
VRX_TEST(contact_in_the_race)
{
    track_setup();
    vrx_race_init(&g_race, 3);
    vrx_opponent_place(&g_race.opponent[0], fx32_from_float(0.9f),
                       fx32_from_float(1.0f), 0);
    vrx_opponent_place(&g_race.opponent[1], fx32_from_int(-80), 0,
                       (fx_turn)32768);
    race_run(1);
    VRX_CHECK(g_race.contact[0] && g_race.contact[1] && !g_race.contact[2],
              "player and car 1 touched, car 2 did not");
    race_run(10);
    VRX_CHECK(apart(vrx_race_body(&g_race, 0), vrx_race_body(&g_race, 1)),
              "apart within 10 ticks");
}

/* An opponent that cannot get going is put back on its line. */
VRX_TEST(contact_stuck_opponent_recovers)
{
    vrx_opponent *o;
    fx32 p[2];
    int t, moved_at = -1;

    track_setup();
    vrx_race_init(&g_race, 2);
    park_player();
    o = &g_race.opponent[0];
    vrx_opponent_place(o, fx32_from_int(-5), fx32_from_int(30), 0);
    o->held = 0;
    o->skill = 0; /* wants 0 m/s: never moves on its own */
    for (t = 0; t < 400 && moved_at < 0; t++) {
        race_run(1);
        if (o->body.position[0] != fx32_from_int(-5)) {
            moved_at = t;
        }
    }
    vrx_line_point(o->track_hint, 0, p);
    VRX_CHECK(moved_at >= (int)VRX_OPP_STUCK_TICKS &&
                  moved_at <= (int)VRX_OPP_STUCK_TICKS + 2,
              "put back after 3 s");
    VRX_CHECK(o->body.position[0] == p[0] && o->body.position[2] == p[1],
              "on the racing line");
}


/* ---- S5-5: starting grid, countdown, positions ---------------------- */

VRX_TEST(race_grid)
{
    int i, j, behind = 1, facing = 1, clear = 1;

    track_setup();
    vrx_race_start(&g_race, 6, 5, 3);
    VRX_CHECK(g_race.phase == VRX_RACE_COUNTDOWN && g_race.laps == 3,
              "counting down, 3 laps");
    for (i = 0; i < 6; i++) {
        const vrx_vehicle_state *b = vrx_race_body(&g_race, i);

        /* Start straight: x = 0, driving +Z, line at z = 0. */
        behind &= b->position[2] < -4 * VRX_ONE &&
                  b->position[2] > -30 * VRX_ONE;
        facing &= b->rotation[0] == 0;
        for (j = i + 1; j < 6; j++) {
            clear &= apart(b, vrx_race_body(&g_race, j));
        }
    }
    VRX_CHECK(behind, "all six behind the line");
    VRX_CHECK(facing, "all facing the way round");
    VRX_CHECK(clear, "nobody overlaps");
    VRX_CHECK(vrx_race_body(&g_race, 0)->position[2] <
                  vrx_race_body(&g_race, 5)->position[2],
              "player at the back (slot 5)");
    VRX_CHECK(vrx_race_body(&g_race, 1)->position[0] > 0 &&
                  vrx_race_body(&g_race, 2)->position[0] < 0,
              "pole on the right, second on the left");
    VRX_CHECK(g_race.position[1] == 1 && g_race.position[0] == 6,
              "grid order: car 1 first, player last");
    VRX_CHECK(g_race.player.track_hint > 240, "player's segment found");
}

VRX_TEST(race_countdown_holds_everyone)
{
    static const vrx_sim_input floor_it = { VRX_ONE, VRX_ZERO, 2048 };
    vrx_vehicle_state before[6];
    int i, t, still = 1, counts = 1;

    track_setup();
    vrx_race_start(&g_race, 6, 5, 3);
    for (i = 0; i < 6; i++) {
        before[i] = *vrx_race_body(&g_race, i);
    }
    counts &= vrx_race_countdown(&g_race) == 3;
    for (t = 0; t < (int)VRX_RACE_COUNTDOWN_TICKS - 1; t++) {
        vrx_race_step(&g_race, &floor_it);
        if (t == 60) {
            counts &= vrx_race_countdown(&g_race) == 2;
        }
        if (t == 150) {
            counts &= vrx_race_countdown(&g_race) == 1;
        }
    }
    for (i = 0; i < 6; i++) {
        const vrx_vehicle_state *b = vrx_race_body(&g_race, i);
        fx_vec3 d = { b->position[0] - before[i].position[0], 0,
                      b->position[2] - before[i].position[2] };

        still &= fx_vec3_len(d) < 3277; /* 5 cm: the player settles */
    }
    VRX_CHECK(counts, "3, 2, 1");
    VRX_CHECK(still, "nobody moves on the grid, throttle or not");
    vrx_race_step(&g_race, &floor_it);
    VRX_CHECK(g_race.phase == VRX_RACE_RUNNING &&
                  vrx_race_countdown(&g_race) == 0,
              "go after 3 s");
    VRX_CHECK(!g_race.opponent[0].held, "opponents let go");
}

/* One lap from the grid (one lap: D-MEM-9), the player on the slow test
 * driver: everyone else gets round first. Places stay a permutation all
 * the way, and the result is pinned. */
#define RACE_PIN_TICK 3029u
#define RACE_PIN_HASH 0xaf11e9c7u

VRX_TEST(race_one_lap_result)
{
    int i, t = 0, perm = 1, places = 0;

    track_setup();
    vrx_race_start(&g_race, 6, 5, 1);
    while (g_race.phase != VRX_RACE_FINISHED && t++ < 60 * 120) {
        vrx_sim_input in;
        int seen = 0;

        vrx_determinism_drive(&g_race.player, &in);
        vrx_race_step(&g_race, &in);
        for (i = 0; i < 6; i++) {
            seen |= 1 << (g_race.position[i] - 1);
            perm &= g_race.order[g_race.position[i] - 1] == i;
        }
        perm &= seen == 0x3F;
    }
    for (i = 0; i < 6; i++) {
        places |= 1 << g_race.finish_place[i];
    }
    printf("    finished at tick %u, hash %08x\n",
           (unsigned)vrx_race_tick(&g_race), (unsigned)vrx_race_hash(&g_race));
    VRX_CHECK(perm, "places are always 1..6, once each");
    VRX_CHECK(g_race.phase == VRX_RACE_FINISHED, "player finished");
    VRX_CHECK(places == 0x7E, "six finishers, places 1..6");
    VRX_CHECK(g_race.finish_place[0] == 6 && g_race.position[0] == 6,
              "slow test driver last");
    VRX_CHECK(g_race.lap[0].laps_completed == 1 &&
                  g_race.crossings[0] == 2,
              "player: lap 1 started at the line, then completed");
    VRX_CHECK(vrx_race_tick(&g_race) == RACE_PIN_TICK,
              "finish tick as pinned");
    VRX_CHECK(vrx_race_hash(&g_race) == RACE_PIN_HASH, "race hash as pinned");
}


/* The race panel stays in its rows; the countdown shows in the middle. */
VRX_TEST(race_hud_panel)
{
    int x, y, outside = 0, top = 0, middle = 0;

    track_setup();
    vrx_race_init(&g_race, 6);
    memset(g_fb, 0, sizeof g_fb);
    vrx_hud_draw_race(g_fb, &g_race);
    for (x = 0; x < (int)sizeof g_fb; x++) {
        top += g_fb[x] != 0;
    }
    VRX_CHECK(top == 0, "nothing without a grid");

    vrx_race_start(&g_race, 6, 5, 3);
    vrx_hud_draw_race(g_fb, &g_race);
    for (y = 0; y < VRX_RENDER_HEIGHT; y++) {
        for (x = 0; x < VRX_RENDER_WIDTH; x++) {
            const uint8_t *p = &g_fb[(y * VRX_RENDER_WIDTH + x) * 3];
            int lit = p[0] | p[1] | p[2];

            if (!lit) {
                continue;
            }
            if (y < VRX_HUD_RACE_BOTTOM) {
                top++;
            } else if (y >= 160 && y < 240) {
                middle++;
            } else {
                outside++;
            }
        }
    }
    VRX_CHECK(top > 1000 && middle > 500, "panel and countdown drawn");
    VRX_CHECK(outside == 0, "nothing else touched");
}

/* Brake lights (D-BRK-1): on for everyone on the grid, off after the start,
 * then steady: an opponent's stay on 10 ticks or more nearly every time. */
VRX_TEST(race_brake_lights)
{
    static vrx_race race;
    vrx_sim_input in;
    int len[VRX_RACE_MAX_CARS], i, t, runs = 0, brief = 0;

    track_setup();
    vrx_race_start(&race, 6, 5, 3);
    memset(&in, 0, sizeof in);
    memset(len, 0, sizeof len);
    vrx_race_step(&race, &in);
    for (i = 0; i < 6; i++) {
        VRX_CHECK(vrx_race_braking(&race, i), "lit on the grid");
    }
    VRX_CHECK(!vrx_race_braking(&race, 6), "no such car");
    while (race.phase == VRX_RACE_COUNTDOWN) {
        vrx_race_step(&race, &in);
    }
    for (t = 0; t < 30 * 60; t++) {
        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
        VRX_CHECK(vrx_race_braking(&race, 0) == (in.brake > VRX_ZERO),
                  "the player's follow the brake");
        for (i = 1; i < 6; i++) {
            if (vrx_race_braking(&race, i)) {
                VRX_CHECK(t > 0, "off at the start");
                len[i]++;
            } else if (len[i] > 0) {
                runs++;
                brief += len[i] < 10;
                len[i] = 0;
            }
        }
    }
    printf("    opponents' brake lights: %d times, %d brief\n", runs, brief);
    VRX_CHECK(runs >= 5 && brief * 10 <= runs, "lit in corners, no flicker");
}

const vrx_test_case vrx_race_tests[] = {
    { "race: one car is the old game", race_one_car_is_the_old_game },
    { "race: six cars, opponents parked", race_six_cars_parked },
    { "race: opponents drawn on both backends", race_opponents_drawn },
    { "line: on the road and smooth", line_on_the_road_and_smooth },
    { "line: shape on circuit v1", line_shape_on_circuit_v1 },
    { "line: target speeds", line_speeds },
    { "line: integer square root", line_sqrt },
    { "opponent: follows the racing line", opponent_follows_the_racing_line },
    { "opponent: overtakes a parked car", opponent_overtakes_a_parked_car },
    { "opponent: waits when both lines are blocked",
      opponent_waits_when_both_lines_are_blocked },
    { "opponent: runs repeat", opponent_runs_repeat },
    { "contact: side by side", contact_side_by_side },
    { "contact: off centre turns both", contact_off_centre_turns_both },
    { "contact: none leaves cars alone", contact_none_leaves_cars_alone },
    { "contact: in the race", contact_in_the_race },
    { "contact: stuck opponent recovers", contact_stuck_opponent_recovers },
    { "race: starting grid", race_grid },
    { "race: countdown holds everyone", race_countdown_holds_everyone },
    { "race: one lap result", race_one_lap_result },
    { "race: HUD panel", race_hud_panel },
    { "race: brake lights", race_brake_lights },
};
const int vrx_race_count = (int)(sizeof vrx_race_tests / sizeof vrx_race_tests[0]);
