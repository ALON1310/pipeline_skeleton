// plugins/uppercaser.c
#include <stdlib.h>
#include <string.h>
#include "plugin_sdk.h"   // exposes common_plugin_init / plugin_place_work / ...

/*
 * In-place ASCII uppercase:
 * - Converts 'a'..'z' to 'A'..'Z' directly on the given buffer.
 * - Leaves non-ASCII bytes untouched so UTF-8 multi-byte sequences remain valid.
 * - Matches the unit test that includes this file and calls `uppercase(s)`.
 */
static void uppercase(char* s) {
    if (!s) return;
    for (size_t i = 0; s[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 'a' && c <= 'z') {
            s[i] = (char)(c - ('a' - 'A'));
        }
    }
}

/*
 * Heap-allocating version used by the plugin pipeline:
 * Returns a new string (caller must free) that is the uppercased copy of `in`.
 */
static char* uppercase_dup(const char* in) {
    if (!in) return NULL;
    size_t n = strlen(in);
    char* out = (char*)malloc(n + 1);
    if (!out) return NULL;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)in[i];
        out[i] = (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : (char)c;
    }
    out[n] = '\0';
    return out;
}

/* Plugin's process function: produce a NEW uppercased string. */
static const char* upper_process(const char* in) {
    char* out = uppercase_dup(in);
    return out ? out : "<OOM>";
}

/* Standard plugin wrappers */
const char* uppercaser_init(void) {
    return common_plugin_init(upper_process, "uppercaser", 256);
}

const char* uppercaser_place_work(const char* str) {
    return plugin_place_work(str);
}

const char* uppercaser_wait_finished(void) {
    return plugin_wait_finished();
}

const char* uppercaser_fini(void) {
    return plugin_fini();
}
