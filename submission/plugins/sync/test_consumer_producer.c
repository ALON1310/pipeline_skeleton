// Minimal self-test for plugins/sync/consumer_producer.{h,c}
//  exits 0 on success, 1 on failure.

#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "plugins/sync/consumer_producer.h"
#include "plugins/sync/monitor.h"

static void msleep(int ms) {
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
    while (nanosleep(&ts, &ts) == -1) {}
}

static int streq(const char* a, const char* b) {
    return a && b && strcmp(a,b) == 0;
}

/* ---- Test 1: FIFO + blocking when full (capacity = 1) ----
   Flow:
   - put("one") → ok
   - start thread that tries put("two") → must block while queue is full
   - after ~50ms, verify it's still blocked; then get() → frees slot
   - join producer thread; get() again → "two"
   - signal_finished; next get() on empty → NULL
*/
typedef struct { consumer_producer_t *q; const char* s; int done; pthread_mutex_t mu; } put_ctx_t;

static void* put_worker(void* p) {
    put_ctx_t* c = (put_ctx_t*)p;
    const char* err = consumer_producer_put(c->q, c->s);
    if (err) {
        fprintf(stderr, "put failed unexpectedly: %s\n", err);
        return NULL;
    }
    pthread_mutex_lock(&c->mu);
    c->done = 1;
    pthread_mutex_unlock(&c->mu);
    return NULL;
}

static int test_fifo_and_blocking(void) {
    consumer_producer_t q;
    const char* err = consumer_producer_init(&q, 1);
    if (err) { fprintf(stderr, "init failed: %s\n", err); return 1; }

    // First put → occupies the sole slot
    if ((err = consumer_producer_put(&q, "one")) != NULL) {
        fprintf(stderr, "first put failed: %s\n", err);
        return 1;
    }

    put_ctx_t ctx = { .q=&q, .s="two", .done=0, .mu=PTHREAD_MUTEX_INITIALIZER };
    pthread_t pt;
    if (pthread_create(&pt, NULL, put_worker, &ctx) != 0) return 1;

    // Ensure the second put is blocked for a bit
    msleep(50);
    pthread_mutex_lock(&ctx.mu);
    int blocked = (ctx.done == 0);
    pthread_mutex_unlock(&ctx.mu);
    if (!blocked) { fprintf(stderr, "second put was not blocked while queue full\n"); return 1; }

    // Free a slot
    char* g = consumer_producer_get(&q);
    if (!g || !streq(g,"one")) { fprintf(stderr, "get: expected 'one'\n"); free(g); return 1; }
    free(g);

    // Now the blocked put should complete
    pthread_join(pt, NULL);

    // Next get → "two"
    g = consumer_producer_get(&q);
    if (!g || !streq(g,"two")) { fprintf(stderr, "get: expected 'two'\n"); free(g); return 1; }
    free(g);

    // Finished semantics
    consumer_producer_signal_finished(&q);
    g = consumer_producer_get(&q);
    if (g != NULL) { fprintf(stderr, "expected NULL after finished+empty\n"); free(g); return 1; }

    consumer_producer_destroy(&q);
    return 0;
}

/* ---- Test 2: producer put after finished must fail; empty-string roundtrip ---- */
static int test_finished_and_empty_string(void) {
    consumer_producer_t q;
    const char* err = consumer_producer_init(&q, 2);
    if (err) { fprintf(stderr, "init failed: %s\n", err); return 1; }

    // Empty string should pass through and be identical
    if ((err = consumer_producer_put(&q, "")) != NULL) {
        fprintf(stderr, "put empty failed: %s\n", err); return 1;
    }
    char* g = consumer_producer_get(&q);
    if (!g || !streq(g,"")) { fprintf(stderr, "empty string mismatch\n"); free(g); return 1; }
    free(g);

    consumer_producer_signal_finished(&q);

    // put after finished should fail (any non-NULL error is acceptable)
    err = consumer_producer_put(&q, "x");
    if (err == NULL) { fprintf(stderr, "put after finished unexpectedly succeeded\n"); return 1; }

    // get on finished+empty returns NULL
    g = consumer_producer_get(&q);
    if (g != NULL) { fprintf(stderr, "expected NULL after finished\n"); free(g); return 1; }

    consumer_producer_destroy(&q);
    return 0;
}

/* ---- Test 3: multi-producer & multi-consumer stress (loss-free) ---- */
typedef struct { consumer_producer_t *q; int base; int n; } prod_args_t;
typedef struct { consumer_producer_t *q; int *count; pthread_mutex_t *mu; } cons_args_t;

static void* prod(void* p) {
    prod_args_t* a = (prod_args_t*)p;
    char buf[64];
    for (int i=0; i<a->n; ++i) {
        snprintf(buf, sizeof buf, "P%d:%d", a->base, i);
        const char* err = consumer_producer_put(a->q, buf);
        if (err) { fprintf(stderr, "producer put failed: %s\n", err); return NULL; }
    }
    return NULL;
}

static void* cons(void* p) {
    cons_args_t* a = (cons_args_t*)p;
    for (;;) {
        char* s = consumer_producer_get(a->q);
        if (!s) break; // finished + drained
        pthread_mutex_lock(a->mu);
        (*a->count)++;
        pthread_mutex_unlock(a->mu);
        free(s);
    }
    return NULL;
}

static int test_mpmc_loss_free(void) {
    consumer_producer_t q;
    const char* err = consumer_producer_init(&q, 8);
    if (err) { fprintf(stderr, "init failed: %s\n", err); return 1; }

    const int N = 200; // per producer
    prod_args_t pa1 = { .q=&q, .base=1, .n=N };
    prod_args_t pa2 = { .q=&q, .base=2, .n=N };

    int consumed = 0;
    pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
    cons_args_t ca1 = { .q=&q, .count=&consumed, .mu=&mu };
    cons_args_t ca2 = { .q=&q, .count=&consumed, .mu=&mu };

    pthread_t p1,p2,c1,c2;
    pthread_create(&p1,NULL,prod,&pa1);
    pthread_create(&p2,NULL,prod,&pa2);
    pthread_create(&c1,NULL,cons,&ca1);
    pthread_create(&c2,NULL,cons,&ca2);

    pthread_join(p1,NULL);
    pthread_join(p2,NULL);

    // Done producing → allow consumers to drain and stop
    consumer_producer_signal_finished(&q);

    pthread_join(c1,NULL);
    pthread_join(c2,NULL);

    if (consumed != 2*N) {
        fprintf(stderr, "loss detected: expected %d, got %d\n", 2*N, consumed);
        consumer_producer_destroy(&q);
        return 1;
    }

    consumer_producer_destroy(&q);
    return 0;
}

int main(void) {
    int rc = 0;
    rc |= test_fifo_and_blocking();
    rc |= test_finished_and_empty_string();
    rc |= test_mpmc_loss_free();

    if (rc != 0) {
        fprintf(stderr, "[FAIL] consumer_producer tests\n");
        return 1;
    }
    printf("[PASS] consumer_producer tests\n");
    return 0;
}
