#include "test_harness.h"

/* Test suites register their cases here as the project grows
   (test_fixed.c, test_vehicle.c, test_track.c, ...). */

extern const vrx_test_case vrx_harness_selftest_tests[];
extern const int vrx_harness_selftest_count;

extern const vrx_test_case vrx_fixed_tests[];
extern const int vrx_fixed_count;

extern const vrx_test_case vrx_trig_tests[];
extern const int vrx_trig_count;

extern const vrx_test_case vrx_vec3_tests[];
extern const int vrx_vec3_count;

extern const vrx_test_case vrx_mat3_tests[];
extern const int vrx_mat3_count;

extern const vrx_test_case vrx_vehicle_tests[];
extern const int vrx_vehicle_count;

extern const vrx_test_case vrx_physics_tests[];
extern const int vrx_physics_count;

extern const vrx_test_case vrx_suspension_tests[];
extern const int vrx_suspension_count;

extern const vrx_test_case vrx_scenarios_tests[];
extern const int vrx_scenarios_count;

extern const vrx_test_case vrx_render_tests[];
extern const int vrx_render_count;

extern const vrx_test_case vrx_track_tests[];
extern const int vrx_track_count;

extern const vrx_test_case vrx_collision_tests[];
extern const int vrx_collision_count;

extern const vrx_test_case vrx_lap_tests[];
extern const int vrx_lap_count;

extern const vrx_test_case vrx_hud_tests[];
extern const int vrx_hud_count;

extern const vrx_test_case vrx_debug_tests[];
extern const int vrx_debug_count;

extern const vrx_test_case vrx_determinism_tests[];
extern const int vrx_determinism_count;

extern const vrx_test_case vrx_quads_tests[];
extern const int vrx_quads_count;

extern const vrx_test_case vrx_race_tests[];
extern const int vrx_race_count;

extern const vrx_test_case vrx_ground_tests[];
extern const int vrx_ground_count;

extern const vrx_test_case vrx_menu_tests[];
extern const int vrx_menu_count;

extern const vrx_test_case vrx_asphalt_tests[];
extern const int vrx_asphalt_count;

extern const vrx_test_case vrx_sidewinder_tests[];
extern const int vrx_sidewinder_count;
extern const vrx_test_case vrx_big_dukes_tests[];
extern const int vrx_big_dukes_count;

extern const vrx_test_case vrx_sound_tests[];
extern const int vrx_sound_count;

extern const vrx_test_case vrx_tune_tests[];
extern const int vrx_tune_count;

extern const vrx_test_case vrx_career_tests[];
extern const int vrx_career_count;

extern const vrx_test_case vrx_records_tests[];
extern const int vrx_records_count;

extern const vrx_test_case vrx_replay_tests[];
extern const int vrx_replay_count;
extern const vrx_test_case vrx_reversed_tests[];
extern const int vrx_reversed_count;

extern const vrx_test_case vrx_ghost_tests[];
extern const int vrx_ghost_count;

extern const vrx_test_case vrx_two_tests[];
extern const int vrx_two_count;

extern const vrx_test_case vrx_night_tests[];
extern const int vrx_night_count;
extern const vrx_test_case vrx_shadow_tests[];
extern const int vrx_shadow_count;
extern const vrx_test_case vrx_weather_tests[];
extern const int vrx_weather_count;
extern const vrx_test_case vrx_show_tests[];
extern const int vrx_show_count;

int main(int argc, char **argv)
{
    vrx_run_only(argv + 1, argc - 1);
    printf("Project VRX test runner\n\n");

    vrx_run_all(vrx_harness_selftest_tests, vrx_harness_selftest_count);
    vrx_run_all(vrx_fixed_tests, vrx_fixed_count);
    vrx_run_all(vrx_trig_tests, vrx_trig_count);
    vrx_run_all(vrx_vec3_tests, vrx_vec3_count);
    vrx_run_all(vrx_mat3_tests, vrx_mat3_count);
    vrx_run_all(vrx_vehicle_tests, vrx_vehicle_count);
    vrx_run_all(vrx_physics_tests, vrx_physics_count);
    vrx_run_all(vrx_suspension_tests, vrx_suspension_count);
    vrx_run_all(vrx_scenarios_tests, vrx_scenarios_count);
    vrx_run_all(vrx_render_tests, vrx_render_count);
    vrx_run_all(vrx_track_tests, vrx_track_count);
    vrx_run_all(vrx_collision_tests, vrx_collision_count);
    vrx_run_all(vrx_lap_tests, vrx_lap_count);
    vrx_run_all(vrx_hud_tests, vrx_hud_count);
    vrx_run_all(vrx_debug_tests, vrx_debug_count);
    vrx_run_all(vrx_determinism_tests, vrx_determinism_count);
    vrx_run_all(vrx_quads_tests, vrx_quads_count);
    vrx_run_all(vrx_race_tests, vrx_race_count);
    vrx_run_all(vrx_ground_tests, vrx_ground_count);
    vrx_run_all(vrx_menu_tests, vrx_menu_count);
    vrx_run_all(vrx_sidewinder_tests, vrx_sidewinder_count);
    vrx_run_all(vrx_asphalt_tests, vrx_asphalt_count);
    vrx_run_all(vrx_big_dukes_tests, vrx_big_dukes_count);
    vrx_run_all(vrx_sound_tests, vrx_sound_count);
    vrx_run_all(vrx_tune_tests, vrx_tune_count);
    vrx_run_all(vrx_career_tests, vrx_career_count);
    vrx_run_all(vrx_records_tests, vrx_records_count);
    vrx_run_all(vrx_replay_tests, vrx_replay_count);
    vrx_run_all(vrx_reversed_tests, vrx_reversed_count);
    vrx_run_all(vrx_ghost_tests, vrx_ghost_count);
    vrx_run_all(vrx_two_tests, vrx_two_count);
    vrx_run_all(vrx_night_tests, vrx_night_count);
    vrx_run_all(vrx_shadow_tests, vrx_shadow_count);
    vrx_run_all(vrx_weather_tests, vrx_weather_count);
    vrx_run_all(vrx_show_tests, vrx_show_count);

    return vrx_failures == 0 ? 0 : 1;
}
