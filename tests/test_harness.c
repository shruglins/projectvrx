#include "test_harness.h"

int vrx_failures = 0;
int vrx_checks = 0;

void vrx_fail(const char *file, int line, const char *expr, const char *msg)
{
    vrx_failures++;
    printf("  FAIL %s:%d: %s (%s)\n", file, line, expr, msg);
}

void vrx_run_all(const vrx_test_case *tests, int count)
{
    int i;
    int failed = 0;

    for (i = 0; i < count; i++) {
        int before = vrx_failures;
        printf("[ RUN ] %s\n", tests[i].name);
        tests[i].fn();
        if (vrx_failures == before)
            printf("[ OK  ] %s\n", tests[i].name);
        else
            failed++;
    }

    printf("\n%d test(s), %d check(s), %d failure(s)\n",
           count, vrx_checks, vrx_failures);

    if (vrx_failures != 0) {
        printf("RESULT: FAIL (%d test(s) failed)\n", failed);
    } else {
        printf("RESULT: PASS\n");
    }
}
