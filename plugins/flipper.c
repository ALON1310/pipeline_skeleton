// plugins/flipper.c
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/**
 * plugin_transform - Reverse the input string in-place and return a copy.
 * @input: Input string (expected writable).
 *
 * Behavior:
 *  1. Modifies the caller's buffer by reversing its characters in place.
 *  2. Returns a new strdup() of the reversed string.
 *
 * Example: "abc" -> "cba".
 */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;

    char* s = (char*)input;
    size_t i = 0, j = strlen(s);
    if (j > 0) {
        j--;
        while (i < j) {
            char tmp = s[i];
            s[i++] = s[j];
            s[j--] = tmp;
        }
    }

    return strdup(s);
}

/**
 * plugin_init - Initialization entry point for flipper plugin.
 * @queue_size: Maximum size of input/output queues.
 *
 * Registers plugin_transform with the common plugin framework.
 * Declared weak so that unit tests can override with their own init.
 */
__attribute__((weak)) __attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "flipper", queue_size);
}
