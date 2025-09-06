#ifndef CONSUMER_PRODUCER_H
#define CONSUMER_PRODUCER_H

#include "monitor.h"

/*
 * Bounded, thread-safe queue of strings (char*).
 * Ownership rules:
 *  - put(): takes ownership of the duplicated string (internal copy).
 *  - get(): returns a heap-allocated string; caller must free().
 *  - When finished is signaled, put() is rejected; get() returns NULL once
 *    the queue becomes empty.
 */
typedef struct {
    char**   items;
    int      capacity;
    int      count;
    int      head;
    int      tail;
    monitor_t not_full_monitor;
    monitor_t not_empty_monitor;
    monitor_t finished_monitor;
} consumer_producer_t;

const char* consumer_producer_init(consumer_producer_t* q, int capacity);
void        consumer_producer_destroy(consumer_producer_t* q);
const char* consumer_producer_put(consumer_producer_t* q, const char* item);
char*       consumer_producer_get(consumer_producer_t* q);
void        consumer_producer_signal_finished(consumer_producer_t* q);
int         consumer_producer_wait_finished(consumer_producer_t* q);

#endif /* CONSUMER_PRODUCER_H */
