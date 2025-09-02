// File: tests/test_busy_wait.c
#include <stdlib.h>
#include <check.h>
#include <pthread.h>
#include <time.h>
#include "plugins/sync/consumer_producer.h"

static void *getter(void *arg)
{
    consumer_producer_t *q = arg;
    /* should block in get() until we enqueue 3 items */
    for (int i = 0; i < 3; ++i) {
        char *s = consumer_producer_get(q);
        /* we expect a non‐NULL pointer each time */
        ck_assert_ptr_nonnull(s);
        free(s);
    }
    return NULL;
}

START_TEST(no_busy_wait)
{
    consumer_producer_t q;
    /* init with a small capacity so get() must block */
    ck_assert_ptr_eq(consumer_producer_init(&q, 2), NULL);

    pthread_t t;
    ck_assert_int_eq(pthread_create(&t, NULL, getter, &q), 0);

    /* give the thread a moment to block inside consumer_producer_get() */
    struct timespec ts = { .tv_sec = 0, .tv_nsec = 100 * 1000 * 1000 };
    nanosleep(&ts, NULL);

    /* now enqueue 3 items so that the getter can wake up and consume them */
    for (int i = 0; i < 3; ++i) {
        ck_assert_ptr_eq(consumer_producer_put(&q, "X"), NULL);
    }

    /* signal “no more” and join */
    consumer_producer_signal_finished(&q);
    ck_assert_int_eq(pthread_join(t, NULL), 0);

    consumer_producer_destroy(&q);
}
END_TEST

START_TEST(get_after_finished_returns_null)
{
    consumer_producer_t q;
    ck_assert_ptr_eq(consumer_producer_init(&q, 2), NULL);

    /* immediately mark finished on an empty queue */
    consumer_producer_signal_finished(&q);

    /* get() must return NULL without blocking */
    char *s = consumer_producer_get(&q);
    ck_assert_ptr_null(s);

    consumer_producer_destroy(&q);
}
END_TEST

START_TEST(put_after_finished_rejected)
{
    consumer_producer_t q;
    ck_assert_ptr_eq(consumer_producer_init(&q, 2), NULL);

    /* close the queue */
    consumer_producer_signal_finished(&q);

    /* any further put() must return an error */
    const char *err = consumer_producer_put(&q, "SHOULD_FAIL");
    ck_assert_ptr_nonnull(err);

    consumer_producer_destroy(&q);
}
END_TEST

Suite *busy_suite(void)
{
    Suite  *s  = suite_create("busy_wait");
    TCase  *tc = tcase_create("core");

    tcase_add_test(tc, no_busy_wait);
    tcase_add_test(tc, get_after_finished_returns_null);
    tcase_add_test(tc, put_after_finished_rejected);

    suite_add_tcase(s, tc);
    return s;
}

int main(void)
{
    SRunner *sr = srunner_create(busy_suite());
    srunner_run_all(sr, CK_ENV);
    int nf = srunner_ntests_failed(sr);
    srunner_free(sr);
    return (nf == 0) ? 0 : 1;
}