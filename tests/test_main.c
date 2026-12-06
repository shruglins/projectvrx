#include "test_harness.h"

/* Test suites register their cases here as the project grows
   (test_fixed.c, test_vehicle.c, test_track.c, ...). */

extern const vrx_test_case vrx_harness_selftest_tests[];
extern const int vrx_harness_selftest_count;

extern const vrx_test_case vrx_fixed_tests[];
extern const int vrx_fixed_count;

int main(void)
{
    printf("Project VRX test runner\n\n");

    vrx_run_all(vrx_harness_selftest_tests, vrx_harness_selftest_count);
    vrx_run_all(vrx_fixed_tests, vrx_fixed_count);

    return vrx_failures == 0 ? 0 : 1;
}
