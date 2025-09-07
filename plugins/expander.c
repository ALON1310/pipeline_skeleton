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

/* Insert a single space between every two characters. */
static const char* plugin_transform(const char* input) {
    if (!input) input = "";
    size_t n = strlen(input);
    if (n == 0) return c_strdup("");
    if (n == 1) return c_strdup(input);

    size_t out_len = 2 * n - 1;
    char* out = (char*)malloc(out_len + 1);
    if (!out) return NULL;

    size_t j = 0;
    for (size_t i = 0; i < n; ++i) {
        out[j++] = input[i];
        if (i + 1 < n) out[j++] = ' ';
    }
    out[out_len] = '\0';
    return out;
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "expander", queue_size);
}
