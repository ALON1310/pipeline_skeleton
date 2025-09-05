// plugins/rotator.c
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/**
 * plugin_transform - Rotate the entire string one position to the right.
 * @input: Input string (NULL treated as empty).
 *
 * Behavior:
 *   "abcd" -> "dabc"  (last character moves to the front; all chars preserved)
 *
 * Notes:
 *   - This transform DOES NOT modify the input buffer in-place.
 *   - It allocates a new string and returns it; the caller (framework/next
 *     stage) owns the returned buffer and must eventually free it.
 *
 * Returns:
 *   Newly allocated rotated string (or NULL on allocation failure).
 */
static const char* plugin_transform(const char* input) {
    if (!input) input = "";

    size_t n = strlen(input);
    if (n == 0) {
        return strdup("");  // empty stays empty
    }

    char* out = (char*)malloc(n + 1);
    if (!out) return NULL;

    // Move last char to the front, shift the rest right.
    out[0] = input[n - 1];
    memcpy(out + 1, input, n - 1);
    out[n] = '\0';
    return out;
}

/**
 * plugin_init - Initialization entry point for the rotator plugin.
 * @queue_size: Maximum size of the plugin’s queues.
 *
 * Registers the rotation transform with the common plugin framework.
 */
__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "rotator", queue_size);
}
