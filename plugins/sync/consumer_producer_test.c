// plugins/sync/consumer_producer_test.c
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <time.h>
#include "consumer_producer.h"

/* strdup substitute (C only) */
static char* c_strdup(const char* s) {
    size_t n = strlen(s) + 1;
    char* p = (char*)malloc(n);
    if (!p) return NULL;
    memcpy(p, s, n);
    return p;
}

static void msleep(long ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) == -1) {}
}

/* Test 1: basic put/get FIFO */
static void test_basic_fifo(void) {
    consumer_producer_t q;
    assert(consumer_producer_init(&q, 2) == NULL);
    assert(consumer_producer_put(&q, "A") == NULL);
    assert(consumer_producer_put(&q, "B") == NULL);
    char* a = consumer_producer_get(&q); assert(a && strcmp(a, "A") == 0); free(a);
    char* b = consumer_producer_get(&q); assert(b && strcmp(b, "B") == 0); free(b);
    consumer_producer_signal_finished(&q);
    assert(consumer_producer_get(&q) == NULL);
    consumer_producer_destroy(&q);
}

/* Test 2: consumer blocks on empty until producer puts */
typedef struct { consumer_producer_t* q; char* got; } c_arg_t;
static void* consumer_thread(void* arg) {
    c_arg_t* a = (c_arg_t*)arg;
    a->got = consumer_producer_get(a->q);
    return NULL;
}
static void test_block_on_empty(void) {
    consumer_producer_t q; assert(consumer_producer_init(&q, 2) == NULL);
    c_arg_t a = { .q = &q, .got = NULL };
    pthread_t t; pthread_create(&t, NULL, consumer_thread, &a);
    msleep(120);                               /* should still be blocked */
    assert(a.got == NULL);
    assert(consumer_producer_put(&q, "X") == NULL);
    pthread_join(t, NULL);
    assert(a.got && strcmp(a.got, "X") == 0); free(a.got);
    consumer_producer_signal_finished(&q);
    consumer_producer_destroy(&q);
}

/* Test 3: producer blocks on full until consumer gets */
typedef struct { consumer_producer_t* q; const char* msg; const char* err; } p_arg_t;
static void* producer_thread(void* arg) {
    p_arg_t* a = (p_arg_t*)arg;
    a->err = consumer_producer_put(a->q, a->msg);
    return NULL;
}
static void test_block_on_full(void) {
    consumer_producer_t q; assert(consumer_producer_init(&q, 1) == NULL);
    assert(consumer_producer_put(&q, "1") == NULL); /* queue now full */

    p_arg_t p = { .q = &q, .msg = "2", .err = "unset" };
    pthread_t t; pthread_create(&t, NULL, producer_thread, &p);
    msleep(120);                               /* producer should be blocked */
    assert(strcmp(p.err, "unset") == 0);
    char* one = consumer_producer_get(&q); free(one); /* free space */
    pthread_join(t, NULL);
    assert(p.err == NULL);                     /* put succeeded after space */
    consumer_producer_signal_finished(&q);
    consumer_producer_destroy(&q);
}

/* Test 4: finished rejects further puts and get returns NULL after drain */
static void test_finished_semantics(void) {
    consumer_producer_t q; assert(consumer_producer_init(&q, 2) == NULL);
    assert(consumer_producer_put(&q, "A") == NULL);
    consumer_producer_signal_finished(&q);
    const char* e = consumer_producer_put(&q, "B");  /* should be rejected */
    assert(e && strstr(e, "finished"));
    char* a = consumer_producer_get(&q); assert(a && strcmp(a, "A") == 0); free(a);
    assert(consumer_producer_get(&q) == NULL);       /* drained */
    consumer_producer_destroy(&q);
}

int main(void) {
    test_basic_fifo();
    test_block_on_empty();
    test_block_on_full();
    test_finished_semantics();
    printf("consumer_producer_test: OK\n");
    return 0;
}
