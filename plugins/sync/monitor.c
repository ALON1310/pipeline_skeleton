// plugins/sync/monitor.c
#define _POSIX_C_SOURCE 200809L
#include "monitor.h"
#include <errno.h>
#include <pthread.h>

/*
 * Counting monitor: each monitor_signal() adds exactly one token.
 * monitor_wait() blocks until at least one token exists, then consumes one.
 * This solves the lost-signal race when signal happens before wait.
 */

int monitor_init(monitor_t* m) {
    if (!m) return EINVAL;
    int rc = pthread_mutex_init(&m->mutex, NULL);
    if (rc != 0) return rc;
    rc = pthread_cond_init(&m->condition, NULL);
    if (rc != 0) {
        (void)pthread_mutex_destroy(&m->mutex);
        return rc;
    }
    m->signaled = 0;
    return 0;
}

void monitor_destroy(monitor_t* m) {
    if (!m) return;
    (void)pthread_cond_destroy(&m->condition);
    (void)pthread_mutex_destroy(&m->mutex);
}

void monitor_signal(monitor_t* m) {
    if (!m) return;
    pthread_mutex_lock(&m->mutex);
    if (m->signaled < 0) m->signaled = 0;    /* defensive */
    m->signaled += 1;                        /* add one token */
    pthread_cond_signal(&m->condition);      /* wake exactly one waiter */
    pthread_mutex_unlock(&m->mutex);
}

void monitor_reset(monitor_t* m) {
    if (!m) return;
    pthread_mutex_lock(&m->mutex);
    m->signaled = 0;
    pthread_mutex_unlock(&m->mutex);
}

int monitor_wait(monitor_t* m) {
    if (!m) return EINVAL;
    int rc = pthread_mutex_lock(&m->mutex);
    if (rc != 0) return rc;

    while (m->signaled == 0) {
        rc = pthread_cond_wait(&m->condition, &m->mutex);
        if (rc != 0) { pthread_mutex_unlock(&m->mutex); return rc; }
    }
    m->signaled -= 1;                         /* consume one token */

    rc = pthread_mutex_unlock(&m->mutex);
    return rc;
}
