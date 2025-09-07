#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

static char* c_strdup(const char* s) {
    if (!s) s = "";
    size_t n = strlen(s) + 1;
    char* p = (char*)malloc(n);
    if (!p) return NULL;
    memcpy(p, s, n);
    return p;
}

/* Print to STDOUT and pass-through the string. */
static const char* plugin_transform(const char* input) {
    if (!input) input = "";
    printf("[logger] %s\n", input);
    fflush(stdout);
    return c_strdup(input);
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "logger", queue_size);
}
