/* Suite 16: determinism check (S4-1). The Saturn disc runs the same script
 * against the same table (platforms/saturn). */

#include "test_harness.h"

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_hud_values.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_circuits.h"
#include "world/vrx_lap.h"
#include "world/vrx_track.h"

VRX_TEST(determinism_hashes_match)
{
    vrx_sim_state s;
    vrx_sim_input in;
    uint32_t t, i;

    VRX_CHECK(vrx_track_init(vrx_track_circuit_v1,
                             VRX_TRACK_CIRCUIT_V1_COUNT) > 0, "track init");
    vrx_sim_reset(&s);
    for (t = 1; t <= VRX_DETERMINISM_TICKS; t++) {
        vrx_determinism_input(t - 1, &in);
        vrx_sim_step(&s, &in);
        if (t % VRX_DETERMINISM_INTERVAL == 0) {
            i = t / VRX_DETERMINISM_INTERVAL - 1;
            printf("    tick %u: %08x\n", (unsigned)t,
                   (unsigned)vrx_state_hash(&s));
            VRX_CHECK(vrx_state_hash(&s) == vrx_determinism_expected[i],
                      "same state as the recorded PC and Saturn runs");
        }
    }
}

VRX_TEST(determinism_driven_laps_match)
{
    vrx_sim_state s;
    vrx_sim_input in;
    vrx_lap_state lap;
    uint32_t hud_hash = VRX_HUD_HASH_START;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_sim_reset(&s);
    vrx_lap_init(&lap);
    while (lap.laps_completed < VRX_DETERMINISM_LAPS && s.tick < 60 * 240) {
        vrx_determinism_drive(&s, &in);
        vrx_sim_step(&s, &in);
        if (vrx_lap_update(&lap, s.vehicle.position, s.tick) ==
            VRX_LAP_EVENT_COMPLETED) {
            printf("    lap %u: %u ticks\n", (unsigned)lap.laps_completed,
                   (unsigned)lap.last_ticks);
            VRX_CHECK(lap.last_ticks ==
                          vrx_determinism_lap_ticks[lap.laps_completed - 1],
                      "same lap time as recorded");
        }
        if (s.tick % VRX_HUD_HASH_INTERVAL == 0) {
            vrx_hud_values hud;

            vrx_hud_values_get(&hud, &s, &lap);
            hud_hash = vrx_hud_hash(hud_hash, &hud);
        }
    }
    printf("    state %08x\n", (unsigned)vrx_state_hash(&s));
    VRX_CHECK(lap.laps_completed == VRX_DETERMINISM_LAPS, "laps driven");
    VRX_CHECK(vrx_state_hash(&s) == vrx_determinism_laps_hash,
              "same state after the laps as recorded");
    printf("    HUD %08x\n", (unsigned)hud_hash);
    VRX_CHECK(hud_hash == vrx_hud_laps_hash, "same HUD as recorded");
}

/* The start of the real race: every car close together. */
VRX_TEST(determinism_race_start_matches)
{
    static vrx_race race;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_race_start(&race, 6, 5, VRX_RACE_LAPS_DEFAULT);
    while (race.player.tick < VRX_DETERMINISM_RACE_TICKS) {
        vrx_sim_input in;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
    }
    printf("    race %08x\n", (unsigned)vrx_race_hash(&race));
    VRX_CHECK(vrx_race_hash(&race) == vrx_determinism_race_hash,
              "same race start as recorded");
}

/* The same start on the figure 8 (Saturn runner command 4). */
VRX_TEST(determinism_offroad_race_start_matches)
{
    static vrx_race race;

    vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    vrx_race_start(&race, 6, 5, VRX_RACE_LAPS_DEFAULT);
    while (race.player.tick < VRX_DETERMINISM_RACE_TICKS) {
        vrx_sim_input in;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
    }
    printf("    figure 8 race %08x\n", (unsigned)vrx_race_hash(&race));
    VRX_CHECK(vrx_race_hash(&race) == vrx_determinism_offroad_race_hash,
              "same race start on the figure 8 as recorded");
}

/* The same start on the Sidewinder (Saturn runner command 7,2,0; D-SW-6). */
VRX_TEST(determinism_sidewinder_race_start_matches)
{
    static vrx_race race;

    vrx_circuit_load(VRX_CIRCUIT_SIDEWINDER);
    {
        /* six buggies, as race_begin on the disc (buggy-6, D-BUG-6) */
        uint8_t cars[VRX_RACE_MAX_CARS];

        vrx_circuit_race_cars(VRX_CIRCUIT_SIDEWINDER, 0, 6, cars);
        vrx_race_start_cars(&race, 6, 5, VRX_RACE_LAPS_DEFAULT, cars);
    }
    while (race.player.tick < VRX_DETERMINISM_RACE_TICKS) {
        vrx_sim_input in;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
    }
    printf("    sidewinder race %08x\n", (unsigned)vrx_race_hash(&race));
    VRX_CHECK(vrx_race_hash(&race) == vrx_determinism_sidewinder_race_hash,
              "same race start on the Sidewinder as recorded");
}

/* One lap of the figure 8 alone (runner command 5); the six-car lap is
 * checked in suite 19. */
VRX_TEST(determinism_offroad_lap_matches)
{
    static vrx_race race;
    const vrx_determinism_lap_race *want = &vrx_determinism_offroad_lap[0];
    int t = 0;

    vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    vrx_race_start(&race, want->cars, want->cars - 1, 1);
    while (race.phase != VRX_RACE_FINISHED && t++ < 60 * 120) {
        vrx_sim_input in;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
    }
    printf("    figure 8 alone: tick %u, race %08x\n",
           (unsigned)vrx_race_tick(&race), (unsigned)vrx_race_hash(&race));
    VRX_CHECK(race.phase == VRX_RACE_FINISHED, "lap finished");
    VRX_CHECK(vrx_race_tick(&race) == want->ticks &&
                  vrx_race_hash(&race) == want->hash,
              "same lap on the figure 8 as recorded");
}

VRX_TEST(determinism_hash_is_sensitive)
{
    vrx_sim_state a, b;

    vrx_sim_reset(&a);
    b = a;
    VRX_CHECK(vrx_state_hash(&a) == vrx_state_hash(&b), "equal states");
    b.vehicle.position[2] += 1;
    VRX_CHECK(vrx_state_hash(&a) != vrx_state_hash(&b), "one unit of z");
    b = a;
    b.vehicle.wheel_speed[3] += 1;
    VRX_CHECK(vrx_state_hash(&a) != vrx_state_hash(&b), "one unit of wheel");
}

/* The disc runs the same comparison against its hardware divider. */
VRX_TEST(determinism_inline_math_is_exact)
{
#if !VRX_FP_CHECK_OVERFLOW
    VRX_CHECK(vrx_determinism_math_errors(2000000u) == 0,
              "inline fx32 operations equal the reference versions");
    VRX_CHECK(!vrx_fx32_saturated(), "flag left clear");
    (void)fx32_mul(VRX_INT32_MAX_FX, VRX_INT32_MAX_FX);
    VRX_CHECK(vrx_fx32_saturated(), "inline path still reports saturation");
    vrx_fx32_clear_flag();
#endif
}

const vrx_test_case vrx_determinism_tests[] = {
    { "determinism: scripted run matches the table", determinism_hashes_match },
    { "determinism: driven laps match", determinism_driven_laps_match },
    { "determinism: race start matches", determinism_race_start_matches },
    { "determinism: figure 8 race start matches",
      determinism_offroad_race_start_matches },
    { "determinism: figure 8 lap matches", determinism_offroad_lap_matches },
    { "determinism: Sidewinder race start matches",
      determinism_sidewinder_race_start_matches },
    { "determinism: the hash notices one unit", determinism_hash_is_sensitive },
    { "determinism: inline math is exact", determinism_inline_math_is_exact },
};
const int vrx_determinism_count = (int)(sizeof(vrx_determinism_tests) /
                                        sizeof(vrx_determinism_tests[0]));
