/*
 * Skeleton common plugin infrastructure.
 * This version is intentionally minimal; fill in full threading/queue logic.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

static consumer_producer_t g_queue;      // single queue per .so in this skeleton
static plugin_context_t g_ctx = {
    .name = NULL,
    .queue = &g_queue,
    .consumer_thread = 0,
    .next_place_work = NULL,
    .process_function = NULL,
    .initialized = 0,
    .finished = 0
};

void log_error(plugin_context_t* context, const char* message) {
    fprintf(stderr, "[ERROR][%s] %s\n", context && context->name ? context->name : "plugin", message);
}

void log_info(plugin_context_t* context, const char* message) {
    fprintf(stderr, "[INFO][%s] %s\n", context && context->name ? context->name : "plugin", message);
}

void* plugin_consumer_thread(void* arg) {
    (void)arg;
    // TODO: pop strings from queue, process, forward to next_place_work, handle <END>
    // In skeleton we just mark finished immediately.
    g_ctx.finished = 1;
    return NULL;
}

// Exported API
const char* plugin_get_name(void) {
    return g_ctx.name ? g_ctx.name : "unknown";
}

const char* common_plugin_init(const char* (*process_function)(const char*),
                               const char* name,
                               int queue_size) {
    g_ctx.name = name;
    g_ctx.process_function = process_function;
    g_ctx.initialized = 1;
    g_ctx.finished = 0;

    const char* err = consumer_producer_init(&g_queue, queue_size);
    if (err) return err;

    // In a full implementation, create the consumer thread here.
    // pthread_create(&g_ctx.consumer_thread, NULL, plugin_consumer_thread, &g_ctx);
    return NULL;
}

const char* plugin_fini(void) {
    // In a full implementation, join the thread and destroy queue.
    // if (g_ctx.consumer_thread) pthread_join(g_ctx.consumer_thread, NULL);
    consumer_producer_destroy(&g_queue);
    g_ctx.initialized = 0;
    return NULL;
}

const char* plugin_place_work(const char* str) {
    // In the skeleton we accept the string and ignore it to avoid leaks; real code should enqueue.
    (void)str;
    return NULL;
}

void plugin_attach(const char* (*next_place_work)(const char*)) {
    g_ctx.next_place_work = next_place_work;
}

const char* plugin_wait_finished(void) {
    // In full impl, wait until queue drained & thread finished. Here: immediate success.
    return NULL;
}
