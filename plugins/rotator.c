#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/* Transform: rotate each letter by +1 (z→a, Z→A) */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;
    size_t n = strlen(input);
    char* out = strdup(input);
    if (!out) return NULL;
    for (size_t i = 0; i < n; ++i) {
        char c = out[i];
        if (c >= 'a' && c <= 'z') out[i] = (c == 'z') ? 'a' : (c + 1);
        else if (c >= 'A' && c <= 'Z') out[i] = (c == 'Z') ? 'A' : (c + 1);
    }
    return out;
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "rotator", queue_size);
}
