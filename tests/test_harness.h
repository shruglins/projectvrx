#ifndef VRX_TEST_HARNESS_H
#define VRX_TEST_HARNESS_H

/* Minimal test framework: no external dependencies.
 *
 * Usage in a test file:
 *   #include "test_harness.h"
 *   VRX_TEST(my_test) { VRX_CHECK(1 == 1, "identity"); }
 *
 * Register the function in tests/test_main.c. VRX_CHECK records a failure
 * with file/line info and continues; the runner exits non-zero if any test
 * recorded a failure. */

#include <stdio.h>

typedef struct vrx_test_case {
    const char *name;
    void (*fn)(void);
} vrx_test_case;

extern int vrx_failures;
extern int vrx_checks;

void vrx_fail(const char *file, int line, const char *expr, const char *msg);

#define VRX_CHECK(expr, msg)                                            \
    do {                                                                \
        vrx_checks++;                                                   \
        if (!(expr))                                                    \
            vrx_fail(__FILE__, __LINE__, #expr, (msg));                 \
    } while (0)

#define VRX_ASSERT(expr) VRX_CHECK(expr, #expr)

#define VRX_TEST(fn) static void fn(void)

/* Run only the tests whose name contains one of these texts (the test
 * program's arguments); count 0 = all. */
void vrx_run_only(char **texts, int count);

void vrx_run_all(const vrx_test_case *tests, int count);

#endif /* VRX_TEST_HARNESS_H */
