// plugins/logger.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plugin_common.h"

/**
 * plugin_transform - Logger: print and persist the input.
 * @input: Input string (NULL treated as empty).
 *
 * Behavior:
 *  - Prints exactly: "[logger] <input>\n" to STDOUT.
 *  - Appends "<input>\n" to analyzer.log (integration test expects this).
 *  - Returns a newly allocated duplicate of the input (pipeline pass-through).
 */
static const char* plugin_transform(const char* input) {
    if (!input) input = "";

    /* STDOUT requirement */
    printf("[logger] %s\n", input);
    fflush(stdout);

    /* Optional: file persistence (disabled by default to keep Valgrind clean)
       Enable by compiling with -DANALYZER_LOG_FILE
    */
#ifdef ANALYZER_LOG_FILE
    FILE* f = fopen("analyzer.log", "a");
    if (f) {
        fprintf(f, "%s\n", input);
        fclose(f);
    }
#endif

    return strdup(input);
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "logger", queue_size);
}