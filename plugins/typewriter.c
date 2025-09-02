#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/* Transform: identity with a prefix "[typed] " */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;
    const char* prefix = "[typed] ";
    size_t n1 = strlen(prefix), n2 = strlen(input);
    char* out = (char*)malloc(n1 + n2 + 1);
    if (!out) return NULL;
    memcpy(out, prefix, n1);
    memcpy(out + n1, input, n2 + 1);
    return out;
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "typewriter", queue_size);
}
