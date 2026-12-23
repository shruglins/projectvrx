#include "test_harness.h"

#include <string.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "core/vrx_sim.h"
#include "graphics/vrx_hud_values.h"
#include "physics/vrx_car_params.h"
#include "physics/vrx_car_tune.h"
#include "physics/vrx_drivetrain.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_circuits.h"
#include "world/vrx_track.h"

/* Upgrades and damage (suite 26, career mode, D-CRR-2, D-CRR-3). */

static vrx_race g_race;
static const vrx_sim_input g_flat_out = { VRX_ONE, VRX_ZERO, VRX_ZERO };

static vrx_car_tune levels(int speed, int accel, int grip, int brake)
{
    vrx_car_tune t;

    vrx_car_tune_levels(speed, accel, grip, brake, &t);
    return t;
}

VRX_TEST(tune_levels)
{
    vrx_car_tune t = levels(0, 0, 0, 0);

    VRX_ASSERT(t.speed == 0 && t.accel == 0 && t.grip == 0 && t.brake == 0);
    t = levels(-3, 5, 99, 0);
    VRX_CHECK(t.speed == 0, "no level below 0");
    VRX_CHECK(t.accel == levels(0, 5, 0, 0).accel &&
                  t.grip == levels(0, 0, 5, 0).grip, "none above the top");
}

/* A car with level 0 everywhere, damage on but none taken, is the car as
 * built. */
VRX_TEST(tune_as_built_is_bit_identical)
{
    vrx_car_tune t = levels(0, 0, 0, 0);
    int i;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_race_start(&g_race, 6, 5, 3);
    for (i = 0; i < 6; i++) {
        vrx_race_tune_car(&g_race, i, &t);
    }
    vrx_race_set_damage(&g_race, 0, VRX_ONE);
    while (vrx_race_tick(&g_race) < VRX_DETERMINISM_RACE_TICKS) {
        vrx_sim_input in;

        vrx_determinism_drive(&g_race.player, &in);
        vrx_race_step(&g_race, &in);
    }
    VRX_ASSERT(vrx_race_hash(&g_race) == vrx_determinism_race_hash);
    VRX_CHECK(!vrx_race_damage_on(&g_race) && vrx_race_damage(&g_race) == 0,
              "damage off stays off");
}

/* Flat out on the test circuit's start straight, held there: speed (m/s) after `ticks`, and the ticks to
 * 27.8 m/s (100 km/h). */
static fx32 flat_out(int car, const vrx_car_tune *t, fx32 damage, int ticks,
                     int *to_100)
{
    static vrx_sim_state s;
    int i;

    vrx_sim_reset_car(&s, car);
    vrx_sim_set_tune(&s, t);
    vrx_sim_set_damage(&s, 1, damage);
    *to_100 = 0;
    for (i = 0; i < ticks; i++) {
        vrx_sim_step(&s, &g_flat_out);
        s.vehicle.position[2] = VRX_ZERO; /* no end to the straight */
        if (*to_100 == 0 && s.vehicle.velocity[2] >= (fx32)1821900) {
            *to_100 = i + 1;
        }
    }
    return s.vehicle.velocity[2];
}

static double ratio(fx32 a, fx32 b)
{
    return (double)a / (double)b;
}

VRX_TEST(tune_player_speed_and_acceleration)
{
    vrx_car_tune none = levels(0, 0, 0, 0), speed = levels(5, 0, 0, 0);
    vrx_car_tune accel = levels(0, 5, 0, 0);
    int t0, t1, ticks = 9000;
    fx32 v0, v;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    v0 = flat_out(0, &none, 0, ticks, &t0);
    v = flat_out(0, &speed, 0, ticks, &t1);
    VRX_CHECK(ratio(v, v0) > 1.115 && ratio(v, v0) < 1.135,
              "five speed levels: 12.5 % more top speed");
    v = flat_out(0, &accel, 0, ticks, &t1);
    VRX_CHECK(ratio(v, v0) > 0.995 && ratio(v, v0) < 1.005,
              "acceleration leaves the top speed alone");
    VRX_CHECK(t0 > 0 && t1 > 0 && t1 * 100 < t0 * 90,
              "and takes over 10 % off 0-100 km/h");
    v = flat_out(0, &none, VRX_ONE, ticks, &t1);
    VRX_CHECK(ratio(v, v0) > 0.78 && ratio(v, v0) < 0.82,
              "a wreck has 20 % less top speed");
    VRX_CHECK(t1 > t0 * 5 / 4, "and is slow to get there");
    /* Even a bit of every upgrade survives in a wreck. */
    accel = levels(5, 5, 5, 0);
    VRX_CHECK(flat_out(0, &accel, VRX_ONE, ticks, &t1) > v,
              "upgrades still count when damaged");
    /* The buggy too. */
    v0 = flat_out(VRX_CAR_PARAMS_BUGGY, &none, 0, ticks, &t0);
    v = flat_out(VRX_CAR_PARAMS_BUGGY, &speed, 0, ticks, &t1);
    VRX_CHECK(ratio(v, v0) > 1.05, "the buggy gets faster");
}

/* Grip: the same steering turns the car's path further. */
VRX_TEST(tune_player_grip)
{
    static vrx_sim_state s;
    vrx_car_tune t = levels(0, 0, 5, 0);
    fx32 turned[2];
    int k, i;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    for (k = 0; k < 2; k++) {
        vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };

        vrx_sim_reset(&s);
        vrx_sim_set_tune(&s, k ? &t : NULL);
        for (i = 0; i < 400; i++) {
            vrx_sim_step(&s, &in);
            s.vehicle.position[2] = VRX_ZERO;
        }
        in.throttle = VRX_ZERO;
        in.steering = (fx32)2048; /* full lock: the tyres slide */
        for (i = 0; i < 60; i++) {
            vrx_sim_step(&s, &in);
        }
        turned[k] = s.vehicle.velocity[0];
    }
    VRX_CHECK(turned[0] > 0 && turned[1] > turned[0] + turned[0] / 20,
              "more grip turns the car harder");
}

/* Straight into the barrier at speed; returns the damage. */
static fx32 wall_hit(int on)
{
    int i;

    vrx_race_init(&g_race, 1);
    vrx_race_set_damage(&g_race, on, 0);
    for (i = 0; i < 1200 && !g_race.player.barrier_contact; i++) {
        vrx_race_step(&g_race, &g_flat_out);
    }
    VRX_ASSERT(g_race.player.barrier_contact);
    return vrx_race_damage(&g_race);
}

VRX_TEST(damage_from_the_barrier)
{
    fx32 d;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    VRX_CHECK(wall_hit(0) == 0, "off: a hit costs nothing");
    d = wall_hit(1);
    VRX_CHECK(d > VRX_ONE / 50 && d < VRX_ONE / 2, "on: a hit costs");
    /* A touch below the free speed change costs nothing more. */
    vrx_sim_hit(&g_race.player, VRX_SIM_HIT_FREE, 0, VRX_SIM_HIT_WALL);
    VRX_CHECK(vrx_race_damage(&g_race) == d, "a scrape is free");
}

VRX_TEST(damage_from_a_car)
{
    vrx_hud_race hud;
    int i;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_race_start(&g_race, 6, 5, 3);
    vrx_race_set_damage(&g_race, 1, 0);
    /* The car ahead of the player's stays on the grid. */
    for (i = 0; i < 900 && !g_race.contact[0]; i++) {
        vrx_race_step(&g_race, &g_flat_out);
        g_race.opponent[3].held = 1;
    }
    VRX_ASSERT(g_race.contact[0] && !g_race.player.barrier_contact);
    VRX_CHECK(vrx_race_damage(&g_race) > 0, "hitting a car costs");
    vrx_hud_race_get(&hud, &g_race);
    VRX_CHECK(hud.damage > 0 && hud.damage <= 100, "and shows");
    vrx_race_set_damage(&g_race, 0, 0);
    vrx_hud_race_get(&hud, &g_race);
    VRX_CHECK(hud.damage == -1, "nothing to show when off");
    vrx_race_set_damage(&g_race, 1, 5 * VRX_ONE);
    vrx_sim_hit(&g_race.player, 40 * VRX_ONE, 0, VRX_SIM_HIT_CAR);
    VRX_CHECK(vrx_race_damage(&g_race) == VRX_ONE, "never over 100 %");
}

/* Metres to a stop from 25 m/s with the brakes at this level. */
static fx32 stopping_distance(int car, fx32 friction_at, int level)
{
    static vrx_sim_state s;
    static const vrx_sim_input stop = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    vrx_car_tune t = levels(0, 0, 0, level);
    fx32 from = 0;
    int i;

    vrx_sim_reset_car(&s, car);
    vrx_sim_set_tune(&s, &t);
    s.vehicle.position[0] = friction_at; /* off the road: grass */
    s.vehicle.velocity[2] = 25 * VRX_ONE;
    for (i = 0; i < 4; i++) {
        s.vehicle.wheel_speed[i] = 25 * VRX_ONE;
    }
    from = s.vehicle.position[2];
    for (i = 0; i < 1200 && s.vehicle.velocity[2] > 0; i++) {
        vrx_sim_step(&s, &stop);
    }
    return s.vehicle.position[2] - from;
}

VRX_TEST(tune_player_brakes)
{
    static const int car[2] = { 0, VRX_CAR_PARAMS_BUGGY };
    int c, side, level;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    for (c = 0; c < 2; c++) {
        for (side = 0; side < 2; side++) {
            fx32 at = side * 10 * VRX_ONE, first = 0, before = 0;

            for (level = 0; level <= VRX_TUNE_LEVELS; level++) {
                fx32 d = stopping_distance(car[c], at, level);

                first = level == 0 ? d : first;
                VRX_CHECK(level == 0 || d < before - VRX_ONE / 4,
                          "every level stops the car sooner");
                before = d;
            }
            VRX_CHECK(ratio(before, first) > 0.80 &&
                          ratio(before, first) < 0.88,
                      "all five: about 15 % shorter");
        }
    }
}

/* Reverse (D-CRR-8). */
static void hold_pedals(vrx_sim_state *s, fx32 throttle, fx32 brake,
                        int ticks)
{
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };

    in.throttle = throttle;
    in.brake = brake;
    while (ticks-- > 0) {
        vrx_sim_step(s, &in);
    }
}

VRX_TEST(reverse_gear)
{
    static vrx_sim_state s;
    static const vrx_sim_input brake = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    int car, i;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    for (car = 0; car < VRX_CAR_PARAMS_COUNT; car++) {
        vrx_sim_reset_car(&s, car);
        hold_pedals(&s, VRX_ZERO, VRX_ONE, 200);
        VRX_CHECK(s.vehicle.velocity[2] == 0 && !s.reversing,
                  "no reverse unless it is switched on");
        vrx_sim_set_reverse(&s, 1);
        hold_pedals(&s, VRX_ZERO, VRX_ONE, 17);
        VRX_CHECK(!s.reversing && s.vehicle.velocity[2] == 0, "not at once");
        hold_pedals(&s, VRX_ZERO, VRX_ZERO, 1);
        hold_pedals(&s, VRX_ZERO, VRX_ONE, 17);
        VRX_CHECK(!s.reversing, "the brake has to be held");
        hold_pedals(&s, VRX_ZERO, VRX_ONE, 30);
        VRX_CHECK(s.reversing && s.vehicle.velocity[2] < 0 &&
                      s.vehicle.gear == -VRX_ONE && s.vehicle.throttle > 0,
                  "then the car goes backwards");
        hold_pedals(&s, VRX_ZERO, VRX_ONE, 400);
        VRX_CHECK(s.vehicle.velocity[2] < -6 * VRX_ONE &&
                      s.vehicle.velocity[2] >= -VRX_SIM_REVERSE_SPEED - 6554,
                  "up to about 8 m/s");
        hold_pedals(&s, VRX_ONE, VRX_ZERO, 10);
        VRX_CHECK(s.reversing && s.vehicle.velocity[2] < 0 &&
                      s.vehicle.brake == VRX_ONE,
                  "the throttle brakes it first");
        hold_pedals(&s, VRX_ONE, VRX_ZERO, 200);
        VRX_CHECK(!s.reversing && s.vehicle.velocity[2] > 3 * VRX_ONE &&
                      s.vehicle.gear >= VRX_ONE,
                  "and drives it forward again");
    }
    /* The countdown holds the brake; the player's own counts from GO. */
    vrx_race_start(&g_race, 1, 0, 3);
    vrx_race_set_reverse(&g_race, 1);
    while (g_race.phase == VRX_RACE_COUNTDOWN) {
        vrx_race_step(&g_race, &brake);
        VRX_ASSERT(!g_race.player.reversing);
    }
    for (i = 0; i < 17; i++) {
        vrx_race_step(&g_race, &brake);
    }
    VRX_CHECK(!g_race.player.reversing, "nothing left from the countdown");
    vrx_race_step(&g_race, &brake);
    VRX_CHECK(g_race.player.reversing, "0.3 s after GO");
}

/* Finish tick of a race of two, the opponent with these levels alone on the
 * road. */
static uint32_t opponent_time(int circuit, int car, const vrx_car_tune *tune)
{
    uint8_t cars[VRX_RACE_MAX_CARS] = { 0 };
    static const vrx_sim_input stand = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    fx32 aside;

    cars[0] = cars[1] = (uint8_t)car;
    vrx_circuit_load(circuit);
    vrx_race_start_cars(&g_race, 2, 1, 1, cars);
    vrx_race_tune_car(&g_race, 1, tune);
    aside = g_race.player.vehicle.position[0] + 100 * VRX_ONE;
    while (g_race.finish_place[1] == 0 && vrx_race_tick(&g_race) < 20000) {
        vrx_race_step(&g_race, &stand);
        g_race.player.vehicle.position[0] = aside; /* off the road */
    }
    return g_race.finish_tick[1];
}

static uint32_t opponent_lap(int circuit, int car, int level)
{
    vrx_car_tune t = levels(level, level, level, level);

    return opponent_time(circuit, car, &t);
}

/* Manual transmission (D-TRN-2). */
static int gear_of(const vrx_sim_state *s)
{
    return (int)(s->vehicle.gear >> 16);
}

/* A step on the start straight, which has no end here. */
static void straight_step(vrx_sim_state *s, const vrx_sim_input *in)
{
    vrx_sim_step(s, in);
    s->vehicle.position[2] = VRX_ZERO;
}

VRX_TEST(manual_gears)
{
    static const vrx_sim_input gas = { VRX_ONE, VRX_ZERO, VRX_ZERO };
    static const vrx_sim_input brake = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    static vrx_sim_state s;
    fx32 top;
    int i;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_sim_reset(&s);
    vrx_sim_shift(&s, 1);
    straight_step(&s, &gas);
    VRX_CHECK(gear_of(&s) == 1, "the automatic takes no orders");

    vrx_sim_reset(&s);
    vrx_sim_set_reverse(&s, 1);
    vrx_sim_set_manual(&s, 1);
    for (i = 0; i < 1200; i++) {
        straight_step(&s, &gas);
        VRX_ASSERT(gear_of(&s) == 1);
    }
    /* First gear ends at the redline: 6500 rpm is 19.4 m/s. */
    top = s.vehicle.velocity[2];
    VRX_CHECK(top > fx32_from_int(18) && top < fx32_from_int(20),
              "the limiter holds first gear");
    vrx_sim_shift(&s, 1);
    straight_step(&s, &gas);
    VRX_ASSERT(gear_of(&s) == 2);
    straight_step(&s, &gas);
    VRX_CHECK(gear_of(&s) == 2, "one gear for one press");
    for (i = 0; i < 240; i++) {
        straight_step(&s, &gas);
    }
    VRX_ASSERT(s.vehicle.velocity[2] > top + VRX_ONE);
    vrx_sim_shift(&s, -1);
    straight_step(&s, &gas);
    VRX_CHECK(gear_of(&s) == 2, "too fast for first: refused");
    for (i = 0; i < 6; i++) {
        vrx_sim_shift(&s, 1);
        straight_step(&s, &gas);
    }
    VRX_ASSERT(gear_of(&s) == VRX_DRIVETRAIN_GEARS);

    /* Braking to a stop in fifth, then reverse, then forward in first. */
    for (i = 0; i < 900 && s.vehicle.velocity[2] != 0; i++) {
        straight_step(&s, &brake);
    }
    VRX_CHECK(gear_of(&s) == VRX_DRIVETRAIN_GEARS, "stays in fifth");
    for (i = 0; i < 120; i++) {
        straight_step(&s, &brake);
    }
    VRX_ASSERT(gear_of(&s) == -1 && s.vehicle.velocity[2] < 0);
    vrx_sim_shift(&s, 1);
    straight_step(&s, &brake);
    VRX_CHECK(gear_of(&s) == -1, "no gears in reverse");
    for (i = 0; i < 180; i++) {
        straight_step(&s, &gas);
    }
    VRX_ASSERT(gear_of(&s) == 1 && s.vehicle.velocity[2] > 0);

    /* Fifth pulls away too, slowly. */
    vrx_sim_reset(&s);
    vrx_sim_set_manual(&s, 1);
    s.vehicle.gear = fx32_from_int(VRX_DRIVETRAIN_GEARS);
    for (i = 0; i < 120; i++) {
        straight_step(&s, &gas);
    }
    VRX_ASSERT(gear_of(&s) == VRX_DRIVETRAIN_GEARS &&
               s.vehicle.velocity[2] > VRX_ONE);
}

VRX_TEST(tune_opponent_brakes)
{
    static const int circuit[4][2] = {
        { VRX_CIRCUIT_TEST, 0 },
        { VRX_CIRCUIT_MAPLE_VALLEY, 0 },
        { VRX_CIRCUIT_TRIAL_MOUNTAIN, 0 },
        { VRX_CIRCUIT_OFFROAD_8, VRX_CAR_PARAMS_BUGGY }
    };
    int i;

    for (i = 0; i < 4; i++) {
        vrx_car_tune none = levels(0, 0, 0, 0), best = levels(0, 0, 0, 5);
        uint32_t a = opponent_time(circuit[i][0], circuit[i][1], &none);
        uint32_t b = opponent_time(circuit[i][0], circuit[i][1], &best);

        VRX_CHECK(b > 0 && b < a, "better brakes alone: faster");
    }
}

VRX_TEST(tune_opponents_go_faster)
{
    static const int circuit[2][2] = {
        { VRX_CIRCUIT_TEST, 0 },
        { VRX_CIRCUIT_SIDEWINDER, VRX_CAR_PARAMS_BUGGY }
    };
    int i;

    for (i = 0; i < 2; i++) {
        uint32_t a = opponent_lap(circuit[i][0], circuit[i][1], 0);
        uint32_t b = opponent_lap(circuit[i][0], circuit[i][1], 2);
        uint32_t c = opponent_lap(circuit[i][0], circuit[i][1], 5);

        VRX_ASSERT(a > 0 && b > 0 && c > 0);
        /* On the Sidewinder small upgrades change where it lands off the
         * jumps, so only the full set must pay. */
        VRX_CHECK(c * 100 < a * 95, "every upgrade: over 5 % faster");
        VRX_CHECK(i == 1 || (b < a && c < b), "and faster step by step");
    }
}

const vrx_test_case vrx_tune_tests[] = {
    { "tune: levels", tune_levels },
    { "tune: as built, bit for bit", tune_as_built_is_bit_identical },
    { "tune: top speed and acceleration",
      tune_player_speed_and_acceleration },
    { "tune: grip", tune_player_grip },
    { "tune: brakes", tune_player_brakes },
    { "tune: opponents' brakes", tune_opponent_brakes },
    { "tune: reverse gear", reverse_gear },
    { "tune: manual transmission", manual_gears },
    { "tune: damage from the barrier", damage_from_the_barrier },
    { "tune: damage from a car", damage_from_a_car },
    { "tune: opponents", tune_opponents_go_faster },
};
const int vrx_tune_count =
    (int)(sizeof vrx_tune_tests / sizeof vrx_tune_tests[0]);
