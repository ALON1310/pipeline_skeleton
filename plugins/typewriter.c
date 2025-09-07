// plugins/typewriter.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>       // nanosleep
#include <errno.h>      // errno for EINTR handling
#include "plugin_common.h"

/**
 * plugin_transform - Typewriter effect: print input char-by-char with delay.
 * @input: Input string (NULL treated as empty).
 *
 * Behavior:
 *  - Writes each character to STDOUT with ~100ms delay between characters.
 *  - Flushes output after every character to ensure immediate visibility.
 *  - Handles interruptions (EINTR) to guarantee full 100ms delay per character.
 *  - Returns a newly allocated duplicate of the input for pipeline pass-through.
 *
 * Returns:
 *  - strdup() of the input string (caller owns and must free).
 */
static const char* plugin_transform(const char* input) {
    if (!input) input = "";

    // print prefix once
    printf("[typewriter] ");
    fflush(stdout);

    struct timespec req = { .tv_sec = 0, .tv_nsec = 100000000L }; // 100ms
    struct timespec rem;

    for (const char* p = input; *p != '\0'; ++p) {
        fputc(*p, stdout);
        fflush(stdout);

        // Sleep ~100ms, handle interruptions by resuming the remaining time
        struct timespec cur = req;
        while (nanosleep(&cur, &rem) == -1 && errno == EINTR) {
            cur = rem;
        }
    }

    fputc('\n', stdout);
    fflush(stdout);
    
    return strdup(input);
}

/**
 * plugin_init - Initialization entry point for typewriter plugin.
 * @queue_size: Maximum size of input/output queues.
 *
 * Registers plugin_transform with the common plugin framework.
 *
 * Returns:
 *  - NULL on success, or constant error string on failure.
 */
__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, "typewriter", queue_size);
}
