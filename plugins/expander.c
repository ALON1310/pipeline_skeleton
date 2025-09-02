#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/* Transform: duplicate each char (e.g., "abc" -> "aabbcc") */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;
    size_t n = strlen(input);
    char* out = (char*)malloc(2 * n + 1);
    if (!out) return NULL;
    for (size_t i = 0; i < n; ++i) {
        out[2*i]     = input[i];
        out[2*i + 1] = input[i];
    }
    out[2*n] = '\0';
    return out;
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "expander", queue_size);
}
