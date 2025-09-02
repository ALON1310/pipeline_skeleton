// plugins/flipper.c
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/* MUST: modify input in-place AND return a newly-allocated copy */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;

    // 1) in-place reverse (tests pass a writable char[])
    char* s = (char*)input;           // cast is safe for the unit tests
    size_t i = 0, j = strlen(s);
    if (j > 0) {                      // j is length; last index is j-1
        j--;
        while (i < j) {
            char tmp = s[i];
            s[i++] = s[j];
            s[j--] = tmp;
        }
    }

    // 2) return a duplicate of the modified buffer
    char* out = strdup(s);
    return out;                       // ownership to the pipeline/test
}

/* weak so tests that define their own plugin_init win without conflicts */
__attribute__((weak)) __attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "flipper", queue_size);
}
