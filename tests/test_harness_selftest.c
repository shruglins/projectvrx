/* Placeholder wiring test: proves the harness itself works.
   Replaced by real test_fixed.c / test_vehicle.c / test_track.c in S1+. */

#include "test_harness.h"

VRX_TEST(harness_runs_and_counts)
{
    VRX_CHECK(vrx_checks >= 0, "check counter initialized");
    VRX_CHECK(1 + 1 == 2, "arithmetic sanity");
}

const vrx_test_case vrx_harness_selftest_tests[] = {
    { "harness_runs_and_counts", harness_runs_and_counts },
};
const int vrx_harness_selftest_count =
    (int)(sizeof(vrx_harness_selftest_tests) /
          sizeof(vrx_harness_selftest_tests[0]));
