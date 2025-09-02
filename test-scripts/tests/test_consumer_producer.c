// File: test_consumer_producer_debug.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <stdint.h>
#include <assert.h>
#include "plugins/sync/consumer_producer.h"

#define RUNS  5    // how many items each producer generates
#define CAP   3    // queue capacity

static inline long now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec*1000 + t.tv_nsec/1000000;
}

static void log_event(const char *who, const char *op, const char *msg) {
    printf("%6ldms | %-8s %-10s %s\n", now_ms(), who, op, msg);
}

static void *producer(void *arg) {
    consumer_producer_t *q = arg;
    pthread_t tid = pthread_self();
    char who[32], buf[32];
    snprintf(who, sizeof who, "P%lu", (unsigned long)tid);

    for (int i = 0; i < RUNS; i++) {
        snprintf(buf, sizeof buf, "%s:%d", who, i);
        log_event(who, "put→", buf);
        const char *err = consumer_producer_put(q, buf);
        if (err) {
            log_event(who, "error→", err);
            break;
        }
        log_event(who, "done_put", buf);
        struct timespec ts = { .tv_sec=0, .tv_nsec=20*1000000 };
        nanosleep(&ts, NULL);
    }
    return NULL;
}

static void *consumer(void *arg) {
    consumer_producer_t *q = arg;
    pthread_t tid = pthread_self();
    char who[32];
    snprintf(who, sizeof who, "C%lu", (unsigned long)tid);

    while (1) {
        log_event(who, "get←", "");
        char *item = consumer_producer_get(q);
        if (!item) {
            log_event(who, "exit←", "NULL");
            break;
        }
        log_event(who, "got<<<", item);
        free(item);
        struct timespec ts = { .tv_sec=0, .tv_nsec=30*1000000 };
        nanosleep(&ts, NULL);
    }
    return NULL;
}

int main(void) {
    consumer_producer_t q;

    // 1) init
    if (consumer_producer_init(&q, CAP)) {
        fprintf(stderr, "ERROR: init failed\n");
        return 1;
    }
    log_event("main", "init", "queue ready");

    // 2) start 2× producers & consumers
    pthread_t p1, p2, c1, c2;
    pthread_create(&p1, NULL, producer, &q);
    pthread_create(&p2, NULL, producer, &q);
    pthread_create(&c1, NULL, consumer, &q);
    pthread_create(&c2, NULL, consumer, &q);

    // 3) wait producers, then close
    pthread_join(p1, NULL);
    pthread_join(p2, NULL);
    log_event("main", "signal", "finished");
    consumer_producer_signal_finished(&q);

    // 4) edge-case #1: put after finish must fail
    log_event("main", "test→", "put-after-finish");
    const char *err = consumer_producer_put(&q, "SHOULD_FAIL");
    assert(err != NULL);
    log_event("main", "ok→", err);

    // 5) wait consumers
    pthread_join(c1, NULL);
    pthread_join(c2, NULL);

    // 6) edge-case #2: wait_finished must return 0
    log_event("main", "test→", "wait_finished");
    int w = consumer_producer_wait_finished(&q);
    assert(w == 0);
    log_event("main", "ok→", "wait_finished == 0");

    // 7) cleanup
    consumer_producer_destroy(&q);
    log_event("main", "destroy", "done");

    return 0;
}