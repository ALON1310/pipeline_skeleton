#ifndef MONITOR_H
#define MONITOR_H

#include <pthread.h>

/*
 * Monitor: a stateful condition-variable wrapper that *remembers* signals
 * until a waiter consumes them. Each monitor_signal() adds one “token”;
 * monitor_wait() blocks until a token exists, then consumes exactly one.
 *
 * This prevents the classic lost-signal race (signal before wait).
 */

typedef struct {
    pthread_mutex_t mutex;     /* protects both 'condition' and 'signaled' */
    pthread_cond_t  condition; /* condition variable for wait/signal */
    int             signaled;  /* counting tokens; >0 means pending signals */
} monitor_t;

/* Initialize / destroy */
int  monitor_init(monitor_t* monitor);
void monitor_destroy(monitor_t* monitor);

/* Signal: add exactly one token and wake exactly one waiter */
void monitor_signal(monitor_t* monitor);

/* Manual reset: clear all pending tokens (usually not needed by queue) */
void monitor_reset(monitor_t* monitor);

/* Wait until a token is available; consume exactly one and return 0. */
int  monitor_wait(monitor_t* monitor);

#endif /* MONITOR_H */
