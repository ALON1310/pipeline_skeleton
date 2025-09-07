// plugins/sync/consumer_producer.h
#ifndef CONSUMER_PRODUCER_H
#define CONSUMER_PRODUCER_H

#include "monitor.h"

/*
 * Bounded, thread-safe queue of strings (char*).
 * Ownership:
 *  - put(): duplicates input and takes ownership of the internal copy.
 *  - get(): returns a heap string; caller must free().
 *  - After finish is signaled: put() is rejected; get() returns NULL
 *    once the queue drains to empty.
 */
typedef struct {
    char**     items;
    int        capacity;
    int        count;
    int        head;
    int        tail;
    monitor_t  not_full_monitor;   /* condition for "space available" */
    monitor_t  not_empty_monitor;  /* condition for "item available"  */
    monitor_t  finished_monitor;   /* notifier for external waiters    */
    int        finished;           /* latched finish flag (0/1), never consumed */
} consumer_producer_t;

const char* consumer_producer_init(consumer_producer_t* q, int capacity);
void        consumer_producer_destroy(consumer_producer_t* q);
const char* consumer_producer_put(consumer_producer_t* q, const char* item);
char*       consumer_producer_get(consumer_producer_t* q);
void        consumer_producer_signal_finished(consumer_producer_t* q);
int         consumer_producer_wait_finished(consumer_producer_t* q);

#endif /* CONSUMER_PRODUCER_H */
