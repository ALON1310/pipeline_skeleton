// plugins/typewriter.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>   // nanosleep
#include <errno.h>  // EINTR
#include "plugin_common.h"

static char* c_strdup(const char* s) {
    if (!s) s = "";
    size_t n = strlen(s) + 1;
    char* p = (char*)malloc(n);
    if (!p) return NULL;
    memcpy(p, s, n);
    return p;
}

static const char* plugin_transform(const char* input) {
    if (!input) input = "";

    printf("[typewriter] ");
    fflush(stdout);

    struct timespec req = { .tv_sec = 0, .tv_nsec = 100000000L }; // ~100ms
    struct timespec rem;

    for (const char* p = input; *p; ++p) {
        fputc(*p, stdout);
        fflush(stdout);
        struct timespec cur = req;
        while (nanosleep(&cur, &rem) == -1 && errno == EINTR) cur = rem;
    }

    fputc('\n', stdout);
    fflush(stdout);
    return c_strdup(input);
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "typewriter", queue_size);
}
