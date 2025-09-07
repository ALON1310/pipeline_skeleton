// plugins/sync/consumer_producer.c
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "consumer_producer.h"

/*
 * Thread-safe bounded queue of strings (char*).
 *
 * Design:
 * - A single mutex protects all shared state (capacity/count/head/tail/items/finished).
 *   We use the mutex embedded in not_empty_monitor for both conditions.
 * - Two condition variables (in not_empty_monitor / not_full_monitor) are used,
 *   both associated with the SAME mutex (POSIX allows this).
 * - "finished" is a latched int flag; it is NOT consumed. The finished_monitor
 *   is only for external waiters to be notified (tokens may be consumed there).
 * - put(): duplicates input and enqueues; blocks when full unless finished.
 * - get(): blocks when empty; returns NULL only when finished && empty.
 * - No busy-waiting: always use pthread_cond_wait under the mutex.
 */

/* Error strings are constant; callers never free them */
static const char* ERR_OOM     = "out of memory";
static const char* ERR_INVALID = "invalid queue";

/* Portable strdup for -std=c11 builds */
static char* cp_strdup(const char* s) {
    if (!s) return NULL;
    size_t n = strlen(s) + 1;
    char* p = (char*)malloc(n);
    if (!p) return NULL;
    memcpy(p, s, n);
    return p;
}

/* Shared mutex + CV macros (note: both CVs use the same mutex) */
#define Q_MUTEX(q)    ((q)->not_empty_monitor.mutex)
#define CV_NOT_EMPTY  ((q)->not_empty_monitor.condition)
#define CV_NOT_FULL   ((q)->not_full_monitor.condition)

/* Initialize a bounded queue with the given capacity. */
const char* consumer_producer_init(consumer_producer_t* q, int capacity) {
    if (!q || capacity <= 0) return "invalid queue init";

    q->capacity = capacity;
    q->count    = 0;
    q->head     = 0;
    q->tail     = 0;
    q->items    = NULL;
    q->finished = 0;

    q->items = (char**)calloc((size_t)capacity, sizeof(char*));
    if (!q->items) return ERR_OOM;

    if (monitor_init(&q->not_full_monitor) != 0) {
        free(q->items); q->items = NULL;
        return "monitor init failed";
    }
    if (monitor_init(&q->not_empty_monitor) != 0) {
        monitor_destroy(&q->not_full_monitor);
        free(q->items); q->items = NULL;
        return "monitor init failed";
    }
    if (monitor_init(&q->finished_monitor) != 0) {
        monitor_destroy(&q->not_empty_monitor);
        monitor_destroy(&q->not_full_monitor);
        free(q->items); q->items = NULL;
        return "monitor init failed";
    }
    return NULL;
}

/* Destroy the queue and all resources. */
void consumer_producer_destroy(consumer_producer_t* q) {
    if (!q) return;

    if (q->items) {
        for (int i = 0; i < q->capacity; ++i) {
            free(q->items[i]);
            q->items[i] = NULL;
        }
        free(q->items);
        q->items = NULL;
    }

    monitor_destroy(&q->finished_monitor);
    monitor_destroy(&q->not_empty_monitor);
    monitor_destroy(&q->not_full_monitor);

    q->capacity = q->count = q->head = q->tail = 0;
    q->finished = 0;
}

/* Producer: insert a string (blocks if full unless finished is set). */
const char* consumer_producer_put(consumer_producer_t* q, const char* item) {
    if (!q || !q->items || !item) return ERR_INVALID;

    pthread_mutex_lock(&Q_MUTEX(q));

    if (q->finished) {
        pthread_mutex_unlock(&Q_MUTEX(q));
        return "queue finished";
    }

    while (q->count == q->capacity && !q->finished) {
        pthread_cond_wait(&CV_NOT_FULL, &Q_MUTEX(q));
    }

    if (q->finished) {
        pthread_mutex_unlock(&Q_MUTEX(q));
        return "queue finished";
    }

    char* copy = cp_strdup(item);
    if (!copy) {
        pthread_mutex_unlock(&Q_MUTEX(q));
        return ERR_OOM;
    }

    q->items[q->tail] = copy;
    q->tail = (q->tail + 1) % q->capacity;
    q->count++;

    /* Wake one consumer: queue transitioned from empty -> not empty */
    pthread_cond_signal(&CV_NOT_EMPTY);

    pthread_mutex_unlock(&Q_MUTEX(q));
    return NULL;
}

/* Consumer: retrieve a string; NULL only if finished && empty. */
char* consumer_producer_get(consumer_producer_t* q) {
    if (!q || !q->items) return NULL;

    pthread_mutex_lock(&Q_MUTEX(q));

    while (q->count == 0 && !q->finished) {
        pthread_cond_wait(&CV_NOT_EMPTY, &Q_MUTEX(q));
    }

    if (q->count == 0 && q->finished) {
        pthread_mutex_unlock(&Q_MUTEX(q));
        return NULL;
    }

    char* out = q->items[q->head];
    q->items[q->head] = NULL;
    q->head = (q->head + 1) % q->capacity;
    q->count--;

    /* Wake one producer: queue transitioned from full -> has space */
    pthread_cond_signal(&CV_NOT_FULL);

    pthread_mutex_unlock(&Q_MUTEX(q));
    return out;
}

/* Signal that no more items will be produced (graceful shutdown). */
void consumer_producer_signal_finished(consumer_producer_t* q) {
    if (!q) return;

    pthread_mutex_lock(&Q_MUTEX(q));
    q->finished = 1;
    pthread_cond_broadcast(&CV_NOT_FULL);
    pthread_cond_broadcast(&CV_NOT_EMPTY);
    pthread_mutex_unlock(&Q_MUTEX(q));

    /* Notify external waiters (tokens here may be consumed independently) */
    monitor_signal(&q->finished_monitor);
}

/* Wait until 'finished' is set. Returns 0 on success, non-zero on error. */
int consumer_producer_wait_finished(consumer_producer_t* q) {
    if (!q) return -1;

    /* Fast path under the same mutex that protects 'finished' */
    pthread_mutex_lock(&Q_MUTEX(q));
    int fin = q->finished;
    pthread_mutex_unlock(&Q_MUTEX(q));
    if (fin) return 0;

    /* Otherwise wait on the counting monitor (remembers past signals) */
    return monitor_wait(&q->finished_monitor);
}
