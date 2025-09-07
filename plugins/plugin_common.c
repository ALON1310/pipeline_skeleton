// plugins/plugin_common.c
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "plugin_common.h"
#include "sync/consumer_producer.h"
#include "sync/monitor.h"

/* per-plugin transform signature */
typedef const char* (*transform_fn_t)(const char*);

/* global state (one per .so) */
static consumer_producer_t in_q;
static consumer_producer_t out_q;
static pthread_t            worker;
static transform_fn_t       g_transform = NULL;
static char                 g_name[32] = {0};
static int                  g_initialized = 0;

static const char*        (*g_next_place)(const char*) = NULL;
static monitor_t           finished_mon;
static int                 finished_inited = 0;

static int is_end_token(const char* s) { return s && strcmp(s, "<END>") == 0; }

static void* worker_main(void* arg) {
    (void)arg;
    for (;;) {
        char* in = consumer_producer_get(&in_q);
        if (in == NULL) {
            break; /* finished signaled & drained */
        }

        if (is_end_token(in)) {
            if (g_next_place) (void)g_next_place("<END>");
            free(in);
            if (finished_inited) monitor_signal(&finished_mon);
            break;
        }

        const char* out = g_transform ? g_transform(in) : NULL;

        if (g_next_place) {
            if (out) {
                (void)g_next_place(out);
                free((void*)out);
            } else {
                (void)g_next_place("");
            }
        } else {
            if (out) {
                consumer_producer_put(&out_q, out);
                free((void*)out);
            } else {
                char* empty = (char*)malloc(1);
                if (empty) {
                    empty[0] = '\0';
                    consumer_producer_put(&out_q, empty);
                    free(empty);
                }
            }
        }

        free(in);
    }

    if (!g_next_place) {
        consumer_producer_signal_finished(&out_q);
    }
    return NULL;
}

__attribute__((visibility("default")))
const char* common_plugin_init(transform_fn_t tf, const char* name, int queue_size) {
    if (g_initialized) return NULL;
    if (!tf || !name || queue_size <= 0) return "invalid arguments";

    const char* err = consumer_producer_init(&in_q, queue_size);
    if (err) return err;

    err = consumer_producer_init(&out_q, queue_size);
    if (err) { consumer_producer_destroy(&in_q); return err; }

    if (monitor_init(&finished_mon) != 0) {
        consumer_producer_destroy(&in_q);
        consumer_producer_destroy(&out_q);
        return "monitor_init failed";
    }
    finished_inited = 1;

    g_transform = tf;
    snprintf(g_name, sizeof(g_name), "%s", name);
    g_next_place = NULL;

    if (pthread_create(&worker, NULL, worker_main, NULL) != 0) {
        if (finished_inited) { monitor_destroy(&finished_mon); finished_inited = 0; }
        consumer_producer_destroy(&in_q);
        consumer_producer_destroy(&out_q);
        return "pthread_create failed";
    }

    g_initialized = 1;
    return NULL;
}

__attribute__((visibility("default")))
const char* plugin_place_work(const char* s) {
    if (!g_initialized) return "not initialized";
    if (!s) s = "";
    /* no extra duplication here; queue duplicates synchronously */
    return consumer_producer_put(&in_q, s);
}

__attribute__((visibility("default")))
const char* plugin_wait_finished(void) {
    if (!g_initialized) return NULL;

    if (g_next_place) {
        if (finished_inited) (void)monitor_wait(&finished_mon);
        return NULL;
    } else {
        for (;;) {
            char* out = consumer_producer_get(&out_q);
            if (out == NULL) break;
            free(out);
        }
        return NULL;
    }
}

__attribute__((visibility("default")))
const char* plugin_fini(void) {
    if (!g_initialized) return NULL;

    consumer_producer_signal_finished(&in_q);
    pthread_join(worker, NULL);

    if (finished_inited) {
        monitor_destroy(&finished_mon);
        finished_inited = 0;
    }

    consumer_producer_destroy(&in_q);
    consumer_producer_destroy(&out_q);

    g_transform   = NULL;
    g_name[0]     = '\0';
    g_next_place  = NULL;
    g_initialized = 0;
    return NULL;
}

__attribute__((visibility("default")))
void plugin_attach(const char* (*next_place_work)(const char*)) {
    g_next_place = next_place_work;
}

__attribute__((visibility("default")))
const char* plugin_get_name(void) {
    return g_name;
}

/* optional debug log helpers (no-op unless DEBUG) */
static void log_v(const char* level, const char* name, const char* msg) {
#ifdef DEBUG
    if (!level) level = "INFO";
    if (!name || !*name) name = (g_name[0] ? g_name : "plugin");
    fprintf(stderr, "[%s][%s] - %s\n", level, name, msg ? msg : "");
    fflush(stderr);
#else
    (void)level; (void)name; (void)msg;
#endif
}

__attribute__((visibility("default")))
void log_error(plugin_context_t* context, const char* message) {
    (void)context;
    log_v("ERROR", g_name, message);
}

__attribute__((visibility("default")))
void log_info(plugin_context_t* context, const char* message) {
    (void)context;
    log_v("INFO", g_name, message);
}
