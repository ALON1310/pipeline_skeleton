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

static void uppercase(char* s) {
    if (!s) return;
    for (size_t i = 0; s[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 'a' && c <= 'z') s[i] = (char)(c - ('a' - 'A'));
    }
}

static const char* plugin_transform(const char* input) {
    if (!input) return NULL;
    char* in_place = (char*)input;  /* writable in this framework */
    uppercase(in_place);
    return c_strdup(in_place);
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "uppercaser", queue_size);
}
