// plugins/plugin_common.c
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "plugin_common.h"
#include "plugins/sync/consumer_producer.h"
#include "plugins/sync/monitor.h"

/* Transform function signature provided by each plugin */
typedef const char* (*transform_fn_t)(const char*);

/* ---------- Per-plugin (.so) internal state ---------- */
static consumer_producer_t in_q;   /* queue of char* (malloc'd) inputs  */
static consumer_producer_t out_q;  /* queue of char* (malloc'd) outputs */
static pthread_t            worker;
static transform_fn_t       g_transform = NULL;
static char                 g_name[32] = {0};
static int                  g_initialized = 0;

/* ---------- Worker thread: input -> transform -> output ---------- */
static void* worker_main(void* arg) {
    (void)arg;
    for (;;) {
        char* in = consumer_producer_get(&in_q);   /* blocks */
        if (in == NULL) break;                     /* finished & drained */

        const char* out = g_transform ? g_transform(in) : NULL;

        if (out) {
            consumer_producer_put(&out_q, out);    /* ownership passes */
        } else {
            char* empty = (char*)malloc(1);
            if (empty) { empty[0] = '\0'; consumer_producer_put(&out_q, empty); }
            else { consumer_producer_put(&out_q, ""); }
        }
        free(in); /* allocated in plugin_place_work */
    }
    consumer_producer_signal_finished(&out_q);
    return NULL;
}

/* ---------- Public API provided by this .so (except plugin_init) ---------- */

__attribute__((visibility("default")))
const char* common_plugin_init(transform_fn_t tf, const char* name, int queue_size) {
    if (g_initialized) return NULL;
    if (!tf || !name || queue_size <= 0) return "invalid arguments";

    const char* err = consumer_producer_init(&in_q, queue_size);
    if (err) return err;

    err = consumer_producer_init(&out_q, queue_size);
    if (err) { consumer_producer_destroy(&in_q); return err; }

    g_transform = tf;
    snprintf(g_name, sizeof(g_name), "%s", name);

    if (pthread_create(&worker, NULL, worker_main, NULL) != 0) {
        consumer_producer_destroy(&in_q);
        consumer_producer_destroy(&out_q);
        return "pthread_create failed";
    }

    g_initialized = 1;
    return NULL; /* success */
}

__attribute__((visibility("default")))
const char* plugin_place_work(const char* s) {
    if (!g_initialized) return "not initialized";
    if (!s) s = "";
    size_t n = strlen(s);
    char* dup = (char*)malloc(n + 1);
    if (!dup) return "oom";
    memcpy(dup, s, n + 1);

    const char* err = consumer_producer_put(&in_q, dup);
    if (err) { free(dup); return err; }
    return NULL;
}

__attribute__((visibility("default")))
const char* plugin_wait_finished(void) {
    if (!g_initialized) return NULL;
    char* out = consumer_producer_get(&out_q); /* may block */
    return out; /* caller takes ownership */
}

__attribute__((visibility("default")))
const char* plugin_fini(void) {
    if (!g_initialized) return NULL;

    consumer_producer_signal_finished(&in_q);
    pthread_join(worker, NULL);

    consumer_producer_destroy(&in_q);
    consumer_producer_destroy(&out_q);

    g_transform   = NULL;
    g_name[0]     = '\0';
    g_initialized = 0;
    return NULL;
}
