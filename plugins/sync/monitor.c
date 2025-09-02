#include "monitor.h"

// Initialize the monitor: mutex + condition variable + flag
int monitor_init(monitor_t* m) {
    if (!m) return -1;

    // Initialize mutex (for exclusive access)
    if (pthread_mutex_init(&m->mutex, NULL) != 0) return -1;

    // Initialize condition variable (for signaling between threads)
    if (pthread_cond_init(&m->condition, NULL) != 0) {
        pthread_mutex_destroy(&m->mutex);
        return -1;
    }

    // Initial state: not signaled
    m->signaled = 0;
    return 0;
}

// Destroy the monitor: free system resources
void monitor_destroy(monitor_t* m) {
    if (!m) return;

    // Clean up condition variable and mutex
    pthread_cond_destroy(&m->condition);
    pthread_mutex_destroy(&m->mutex);
}

// Signal the monitor: mark as signaled and wake up *all* waiting threads
void monitor_signal(monitor_t* m) {
    if (!m) return;

    pthread_mutex_lock(&m->mutex);

    // Set the flag: from now on, any waiter will see "already signaled"
    m->signaled = 1;

    // Wake up everyone waiting (broadcast, not just one thread)
    pthread_cond_broadcast(&m->condition);

    pthread_mutex_unlock(&m->mutex);
}

// Reset the monitor: clear the signal flag so it can be reused
void monitor_reset(monitor_t* m) {
    if (!m) return;

    pthread_mutex_lock(&m->mutex);

    // Mark as not signaled again
    m->signaled = 0;

    pthread_mutex_unlock(&m->mutex);
}

// Wait until monitor is signaled
int monitor_wait(monitor_t* m) {
    if (!m) return -1;

    pthread_mutex_lock(&m->mutex);

    // While not signaled → block this thread
    while (!m->signaled) {
        // This will release the mutex and wait for a signal
        pthread_cond_wait(&m->condition, &m->mutex);
        // When woken up, mutex is locked again, so we re-check the flag
    }

    pthread_mutex_unlock(&m->mutex);
    return 0;
}
