#include "test_harness.h"

/* Test suites register their cases here as the project grows
   (test_fixed.c, test_vehicle.c, test_track.c, ...). */

extern const vrx_test_case vrx_harness_selftest_tests[];
extern const int vrx_harness_selftest_count;

int main(void)
{
    const vrx_test_case all[] = {
        /* expanded per suite in S1+ */
    };
    (void)all;

    printf("Project VRX test runner\n\n");

    vrx_run_all(vrx_harness_selftest_tests, vrx_harness_selftest_count);

    return vrx_failures == 0 ? 0 : 1;
}
