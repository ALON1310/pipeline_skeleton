#include <stdlib.h>
#include <string.h>
#include "consumer_producer.h"

/*
 * Thread-safe bounded queue of strings (char*).
 *
 * Design:
 * - Protect ALL shared state (capacity, count, head, tail, items, finished)
 *   using the single mutex inside not_empty_monitor.
 * - Use the two condition variables (in not_empty_monitor / not_full_monitor).
 *   Both are associated with the SAME mutex to avoid missed signals.
 * - "finished" is represented by finished_monitor.signaled (no header change).
 * - producer: consumer_producer_put() duplicates (cp_strdup) and enqueues.
 * - consumer: consumer_producer_get() returns heap string; caller must free.
 * - If finished is signaled: put() fails immediately; get() returns NULL when
 *   the queue is empty.
 * - No busy-waiting: always block with pthread_cond_wait.
 */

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

/* Shorthands for readability */
#define Q_MUTEX(q)    ((q)->not_empty_monitor.mutex)
#define CV_NOT_EMPTY  ((q)->not_empty_monitor.condition)
#define CV_NOT_FULL   ((q)->not_full_monitor.condition)
#define Q_FINISHED(q) ((q)->finished_monitor.signaled)

/*
 * Initialize a bounded queue with the given capacity.
 * Returns NULL on success, or a constant error string on failure.
 */
const char* consumer_producer_init(consumer_producer_t* q, int capacity) {
    if (!q || capacity <= 0) return "invalid queue init";

    q->capacity = capacity;
    q->count = 0;
    q->head = 0;
    q->tail = 0;
    q->items = NULL;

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

    Q_FINISHED(q) = 0;
    return NULL;
}

/*
 * Destroy the queue and its resources.
 * Frees any remaining enqueued strings and destroys the monitors.
 */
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

    q->capacity = 0;
    q->count = 0;
    q->head = 0;
    q->tail = 0;
}

/*
 * Producer: insert a string into the queue.
 * - Blocks if the queue is full (until space is available or finished is set).
 * - Fails immediately if finished was already signaled.
 * - Returns NULL on success, or a constant error string on failure.
 */
const char* consumer_producer_put(consumer_producer_t* q, const char* item) {
    if (!q || !q->items || !item) return ERR_INVALID;

    pthread_mutex_lock(&Q_MUTEX(q));

    if (Q_FINISHED(q)) {
        pthread_mutex_unlock(&Q_MUTEX(q));
        return "queue finished";
    }

    while (q->count == q->capacity && !Q_FINISHED(q)) {
        pthread_cond_wait(&CV_NOT_FULL, &Q_MUTEX(q));
    }

    if (Q_FINISHED(q)) {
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

    /* Wake one consumer: queue transitioned from empty -> non-empty */
    pthread_cond_signal(&CV_NOT_EMPTY);

    pthread_mutex_unlock(&Q_MUTEX(q));
    return NULL;
}

/*
 * Consumer: retrieve a string from the queue.
 * - Blocks if empty (until an item arrives or finished is signaled).
 * - Returns NULL if queue is finished AND empty.
 * - Otherwise returns a heap-allocated string; caller must free().
 */
char* consumer_producer_get(consumer_producer_t* q) {
    if (!q || !q->items) return NULL;

    pthread_mutex_lock(&Q_MUTEX(q));

    while (q->count == 0 && !Q_FINISHED(q)) {
        pthread_cond_wait(&CV_NOT_EMPTY, &Q_MUTEX(q));
    }

    if (q->count == 0 && Q_FINISHED(q)) {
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

/*
 * Signal that no more items will be produced (graceful shutdown).
 * - Marks the queue as finished under the mutex.
 * - Broadcasts to wake all waiters on both conditions.
 * - Signals the finished monitor for external waiters.
 */
void consumer_producer_signal_finished(consumer_producer_t* q) {
    if (!q) return;

    pthread_mutex_lock(&Q_MUTEX(q));
    Q_FINISHED(q) = 1;
    pthread_cond_broadcast(&CV_NOT_FULL);
    pthread_cond_broadcast(&CV_NOT_EMPTY);
    pthread_mutex_unlock(&Q_MUTEX(q));

    /* External waiters */
    monitor_signal(&q->finished_monitor);
}

/*
 * Wait until finished was signaled.
 * Returns 0 on success, non-zero on failure.
 */
int consumer_producer_wait_finished(consumer_producer_t* q) {
    if (!q) return -1;
    return monitor_wait(&q->finished_monitor);
}
