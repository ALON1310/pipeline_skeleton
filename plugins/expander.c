// plugins/expander.c
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/**
 * plugin_transform - Insert a single space between every two characters.
 * @input: Input string (NULL treated as empty).
 *
 * Examples:
 *   "abc" -> "a b c"
 *   "a"   -> "a"
 *   ""    -> ""
 *
 * Notes:
 *   - This transform DOES NOT modify the input buffer in-place.
 *   - It allocates a new string and returns it; the caller (framework/next
 *     stage) owns the returned buffer and must eventually free it.
 *
 * Returns:
 *   Newly allocated spaced string (or NULL on allocation failure).
 */
static const char* plugin_transform(const char* input) {
    if (!input) input = "";

    size_t n = strlen(input);
    if (n == 0) return strdup("");
    if (n == 1) return strdup(input);

    // Output length = n + (n - 1) = 2n - 1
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

/**
 * plugin_init - Initialization entry point for the expander plugin.
 * @queue_size: Maximum size of the plugin’s queues.
 *
 * Registers the spacing transform with the common plugin framework.
 */
__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "expander", queue_size);
}
