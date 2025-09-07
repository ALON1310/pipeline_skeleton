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

/* Reverse in place, then return a copy. */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;
    char* s = (char*)input;        /* writable in this framework */
    size_t i = 0, j = strlen(s);
    if (j > 0) {
        j--;
        while (i < j) {
            char tmp = s[i];
            s[i++] = s[j];
            s[j--] = tmp;
        }
    }
    return c_strdup(s);
}

__attribute__((weak)) __attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "flipper", queue_size);
}
