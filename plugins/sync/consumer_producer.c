#include <stdlib.h>
#include <string.h>
#include "consumer_producer.h"

/*
 * Thread-safe bounded queue of strings (char*).
 *
 * Design:
 * - Use a single mutex (the one embedded in not_empty_monitor) to protect ALL shared state:
 *   count, head, tail, items, finished.
 * - Use two condition variables (the condition fields of not_empty_monitor and not_full_monitor).
 *   Both are always associated with the SAME mutex, so we never miss signals.
 * - "finished" state is stored in finished_monitor.signaled (no header change required).
 * - Producer: consumer_producer_put() duplicates (cp_strdup) the string before enqueueing.
 * - Consumer: consumer_producer_get() returns a heap-allocated string which the caller must free.
 * - When finished is signaled, put() fails immediately, and get() returns NULL if the queue is empty.
 * - No busy-waiting: blocking threads always use pthread_cond_wait.
 */

static const char* ERR_OOM     = "out of memory";
static const char* ERR_INVALID = "invalid queue";

/* Portable strdup replacement under -std=c11 */
static char* cp_strdup(const char* s) {
    if (!s) return NULL;
    size_t n = strlen(s) + 1;
    char* p = (char*)malloc(n);
    if (!p) return NULL;
    memcpy(p, s, n);
    return p;
}

/* Short-hands to keep the code readable */
#define Q_MUTEX(q)    ((q)->not_empty_monitor.mutex)
#define CV_NOT_EMPTY  ((q)->not_empty_monitor.condition)
#define CV_NOT_FULL   ((q)->not_full_monitor.condition)
#define Q_FINISHED(q) ((q)->finished_monitor.signaled)

/*
 * Initialize a bounded queue with the given capacity.
 * Returns NULL on success, or a string describing the error.
 */
const char* consumer_producer_init(consumer_producer_t* q, int capacity) {
    if (!q || capacity <= 0) return "invalid queue init";

    q->capacity = capacity;
    q->count = 0;
    q->head = 0;
    q->tail = 0;

    q->items = (char**)calloc((size_t)capacity, sizeof(char*));
    if (!q->items) return ERR_OOM;

    if (monitor_init(&q->not_full_monitor)  != 0) return "monitor init failed";
    if (monitor_init(&q->not_empty_monitor) != 0) return "monitor init failed";
    if (monitor_init(&q->finished_monitor)  != 0) return "monitor init failed";

    Q_FINISHED(q) = 0;
    return NULL;
}

/*
 * Destroy the queue and its resources.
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

    q->capacity = q->count = q->head = q->tail = 0;
}

/*
 * Producer: insert a string into the queue.
 * - Blocks if the queue is full (until space is available or finished is signaled).
 * - Fails immediately if finished was already signaled.
 * - Returns NULL on success, or a string describing the error.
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

    /* Queue is not empty anymore: wake one consumer */
    pthread_cond_signal(&CV_NOT_EMPTY);

    pthread_mutex_unlock(&Q_MUTEX(q));
    return NULL;
}

/*
 * Consumer: retrieve a string from the queue.
 * - Blocks if the queue is empty (until an item arrives or finished is signaled).
 * - Returns NULL if the queue is finished AND empty.
 * - Otherwise returns a heap-allocated string (caller must free).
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

    /* There is now at least one free slot: wake one producer */
    pthread_cond_signal(&CV_NOT_FULL);

    pthread_mutex_unlock(&Q_MUTEX(q));
    return out;
}

/*
 * Signal that no more items will be produced (graceful shutdown).
 * - Marks the queue as finished.
 * - Broadcasts to wake all waiting producers and consumers.
 * - Also signals the finished_monitor for external waiters (if anyone calls wait_finished()).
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
 * Wait until finished was signaled. Useful for higher-level shutdown sequences.
 */
int consumer_producer_wait_finished(consumer_producer_t* q) {
    if (!q) return -1;
    return monitor_wait(&q->finished_monitor);
}
