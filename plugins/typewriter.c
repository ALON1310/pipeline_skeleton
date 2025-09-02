#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

static const char* plugin_transform(const char* input) {
    // TODO: implement transformation. For now: return a duplicate (pass-through).
    if (!input) return NULL;
    char* dup = strdup(input);
    return dup; // ownership passes along pipeline in real implementation
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "typewriter", queue_size);
}
