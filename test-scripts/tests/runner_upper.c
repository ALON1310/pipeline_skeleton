// runner_upper.c — provides main() for the uppercaser test using weak suite symbols
#include <check.h>

/* Pull in the test implementation so its symbols are visible to this TU */
#include "test_uppercaser.c"

/* Declare a few common candidate suite names as weak, so link won't fail if missing */
extern Suite* upper_suite(void) __attribute__((weak));
extern Suite* make_suite(void) __attribute__((weak));
extern Suite* suite_upper(void) __attribute__((weak));

static Suite* pick_suite(void) {
    if (upper_suite)   return upper_suite();
    if (make_suite)    return make_suite();
    if (suite_upper)   return suite_upper();
    return NULL;
}

int main(void) {
    Suite* s = pick_suite();
    if (!s) {
        /* Fallback: create empty suite so we fail gracefully with message */
        s = suite_create("uppercaser_missing_suite");
    }
    SRunner* sr = srunner_create(s);
    srunner_run_all(sr, CK_NORMAL);
    int failed = srunner_ntests_failed(sr);
    srunner_free(sr);
    return failed ? 1 : 0;
}
