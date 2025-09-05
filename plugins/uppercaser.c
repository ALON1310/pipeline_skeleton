// plugins/uppercaser.c
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/**
 * uppercase - Convert a writable C string to uppercase in place.
 * @s: Writable string buffer; modified directly.
 *
 * Notes:
 *  - Only ASCII 'a'..'z' are converted to 'A'..'Z'.
 *  - Non-alphabetic characters are left unchanged.
 */
static void uppercase(char* s) {
    if (!s) return;
    for (size_t i = 0; s[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 'a' && c <= 'z') s[i] = (char)(c - ('a' - 'A'));
    }
}

/**
 * plugin_transform - Convert input to uppercase.
 * @input: Input string. Expected to be writable (in-place modification).
 *
 * Behavior:
 *  1) Modify the caller's buffer in place (uppercase).
 *  2) Return a newly allocated duplicate of the modified content.
 *
 * Returns:
 *  - Newly allocated string (caller owns and must free), or NULL on error.
 */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;

    char* in_place = (char*)input;  // tests provide a writable buffer
    uppercase(in_place);

    return strdup(in_place);
}

/**
 * plugin_init - Initialization entry point for the uppercaser plugin.
 * @queue_size: Maximum size of the plugin queues.
 *
 * Registers the transform with the common plugin framework.
 *
 * Returns:
 *  - NULL on success, or a constant error string on failure.
 */
__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "uppercaser", queue_size);
}
