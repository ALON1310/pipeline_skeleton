// plugins/uppercaser.c
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

static void uppercase(char* s) {
    if (!s) return;
    for (size_t i = 0; s[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 'a' && c <= 'z') s[i] = (char)(c - ('a' - 'A'));
    }
}

/* MUST: modify input in-place AND return a newly-allocated copy */
static const char* plugin_transform(const char* input) {
    if (!input) return NULL;

    /* 1) in-place on caller's buffer (tests pass char[]) */
    char* in_place = (char*)input;      /* safe for test's usage */
    uppercase(in_place);

    /* 2) return a duplicate of the modified content */
    return strdup(in_place);
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "uppercaser", queue_size);
}
