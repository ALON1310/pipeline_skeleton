#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/* Rotate right by one: "abcd" -> "dabc". */
static const char* plugin_transform(const char* input) {
    if (!input) input = "";
    size_t n = strlen(input);
    if (n == 0) {
        char* out = (char*)malloc(1);
        if (!out) return NULL;
        out[0] = '\0';
        return out;
    }
    char* out = (char*)malloc(n + 1);
    if (!out) return NULL;
    out[0] = input[n - 1];
    memcpy(out + 1, input, n - 1);
    out[n] = '\0';
    return out;
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "rotator", queue_size);
}
