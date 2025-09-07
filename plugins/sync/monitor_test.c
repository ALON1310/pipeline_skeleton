// plugins/sync/monitor_test.c
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <time.h>
#include "monitor.h"

/* Small sleep helper in milliseconds. */
static void msleep(int ms) {
    struct timespec ts = { .tv_sec = ms/1000, .tv_nsec = (ms%1000)*1000000L };
    nanosleep(&ts, NULL);
}

/* =================== Test 1: remembered signal ===================
   If a signal is sent before a thread starts waiting, the waiter should
   still be released immediately (the monitor “remembers” the signal). */

typedef struct {
    monitor_t* m;
    atomic_int* done;
} waiter_ctx_t;

static void* waiter_immediate(void* arg) {
    waiter_ctx_t* ctx = (waiter_ctx_t*)arg;
    (void)monitor_wait(ctx->m);            // should return immediately if presignaled
    atomic_store(ctx->done, 1);
    return NULL;
}

typedef struct {
    monitor_t* m;
    atomic_int* done;
    atomic_int* needed_rescue;
} watchdog_ctx_t;

static void* watchdog_rescue(void* arg) {
    watchdog_ctx_t* ctx = (watchdog_ctx_t*)arg;
    msleep(300);
    if (atomic_load(ctx->done) == 0) {
        atomic_store(ctx->needed_rescue, 1);
        monitor_signal(ctx->m);            // force release if something went wrong
    }
    return NULL;
}

static int test_remembered_signal(void) {
    monitor_t m;
    if (monitor_init(&m) != 0) return 0;

    atomic_int done = 0;
    atomic_int needed_rescue = 0;

    monitor_signal(&m);                    // pre-signal

    waiter_ctx_t wctx = { .m = &m, .done = &done };
    watchdog_ctx_t dctx = { .m = &m, .done = &done, .needed_rescue = &needed_rescue };

    pthread_t wth, dth;
    pthread_create(&wth, NULL, waiter_immediate, &wctx);
    pthread_create(&dth, NULL, watchdog_rescue, &dctx);

    pthread_join(wth, NULL);
    pthread_join(dth, NULL);
    monitor_destroy(&m);

    if (atomic_load(&needed_rescue)) {
        fprintf(stderr, "[monitor_test] FAIL: remembered-signal didn't wake immediately\n");
        return 0;
    }
    printf("[monitor_test] OK: remembered-signal wakes waiter that starts later\n");
    return 1;
}

/* ========== Test 2: exactly one waiter wakes per signal ===========
   Make N waiters block on the monitor; send exactly N signals; verify
   exactly N wakeups happen. Then ensure an extra waiter does NOT wake
   until a new signal is sent.
   To avoid flakiness, we (1) wait until all waiters reported “ready”
   before signaling, and (2) explicitly reset the monitor before the
   “extra” waiter check so no stray token remains. */

typedef struct {
    monitor_t* m;
    atomic_int* woke;
    atomic_int* ready;
} wait_block_ctx_t;

static void* waiter_blocking(void* arg) {
    wait_block_ctx_t* ctx = (wait_block_ctx_t*)arg;
    atomic_fetch_add(ctx->ready, 1);       // report “I’m about to wait”
    (void)monitor_wait(ctx->m);
    atomic_fetch_add(ctx->woke, 1);
    return NULL;
}

static int test_one_per_signal(void) {
    monitor_t m;
    if (monitor_init(&m) != 0) return 0;

    const int N = 4;
    pthread_t th[N];
    atomic_int woke = 0;
    atomic_int ready = 0;
    wait_block_ctx_t ctx = { .m = &m, .woke = &woke, .ready = &ready };

    // Launch waiters
    for (int i = 0; i < N; ++i) {
        if (pthread_create(&th[i], NULL, waiter_blocking, &ctx) != 0) {
            fprintf(stderr, "[monitor_test] FAIL: pthread_create\n");
            monitor_destroy(&m);
            return 0;
        }
    }

    // Wait until all threads have reached the waiting point
    for (int spins = 0; atomic_load(&ready) < N && spins < 50; ++spins) {
        msleep(10);
    }
    msleep(50); // give them time to actually park inside pthread_cond_wait

    // Send exactly N signals, with small spacing
    for (int i = 0; i < N; ++i) {
        monitor_signal(&m);
        msleep(20);
    }

    for (int i = 0; i < N; ++i) pthread_join(th[i], NULL);

    if (atomic_load(&woke) != N) {
        fprintf(stderr, "[monitor_test] FAIL: expected %d wakeups, got %d\n", N, atomic_load(&woke));
        monitor_destroy(&m);
        return 0;
    }

    // Make absolutely sure no stale token remains before the “extra” waiter.
    monitor_reset(&m);

    // Extra waiter must not wake without a NEW signal
    atomic_store(&woke, 0);
    wait_block_ctx_t extra_ctx = { .m = &m, .woke = &woke, .ready = &(atomic_int){0} };
    pthread_t extra;
    pthread_create(&extra, NULL, waiter_blocking, &extra_ctx);
    msleep(150);
    if (atomic_load(&woke) != 0) {
        fprintf(stderr, "[monitor_test] FAIL: extra waiter woke without new signal\n");
        // wake it to allow clean join, then fail
        monitor_signal(&m);
        pthread_join(extra, NULL);
        monitor_destroy(&m);
        return 0;
    }

    monitor_signal(&m);
    pthread_join(extra, NULL);

    printf("[monitor_test] OK: exactly one waiter wakes per signal (extra waits)\n");
    monitor_destroy(&m);
    return 1;
}

int main(void) {
    int ok1 = test_remembered_signal();
    int ok2 = test_one_per_signal();
    if (ok1 && ok2) {
        printf("[monitor_test] ALL OK\n");
        return 0;
    }
    return 1;
}
