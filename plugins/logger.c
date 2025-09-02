#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/* Transform: just duplicate (identity) */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;
    return strdup(input);
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "logger", queue_size);
}
