#include "test_harness.h"

#include <string.h>

int vrx_failures = 0;
int vrx_checks = 0;

void vrx_fail(const char *file, int line, const char *expr, const char *msg)
{
    vrx_failures++;
    printf("  FAIL %s:%d: %s (%s)\n", file, line, expr, msg);
}

static char **g_only;
static int g_only_count;

void vrx_run_only(char **texts, int count)
{
    g_only = texts;
    g_only_count = count;
}

static int wanted(const char *name)
{
    int i;

    for (i = 0; i < g_only_count; i++) {
        if (strstr(name, g_only[i]) != NULL) {
            return 1;
        }
    }
    return g_only_count == 0;
}

void vrx_run_all(const vrx_test_case *tests, int count)
{
    int i;
    int failed = 0;

    for (i = 0; i < count; i++) {
        int before = vrx_failures;
        if (!wanted(tests[i].name)) {
            continue;
        }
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
