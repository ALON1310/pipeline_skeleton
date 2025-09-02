/*
 * analyzer - skeleton main.c
 * This is a minimal scaffold that compiles. You will implement full logic:
 *  - Parse args, load plugins with dlopen/dlsym, attach chain
 *  - Read lines from stdin (strip trailing \n), send via first plugin
 *  - Propagate <END>, wait for finish, cleanup, dlclose
 *
 * IMPORTANT: Replace placeholders and complete per assignment.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <errno.h>

#include "plugins/plugin_sdk.h"

static void print_usage(void) {
    // Keep this usage aligned with the assignment, adjust if you add more plugins.
    puts("Usage: ./analyzer <queue_size> <plugin1> <plugin2> ... <pluginN>");
    puts("");
    puts("Arguments:");
    puts("  queue_size    Maximum number of items in each plugin's queue");
    puts("  plugin1..N    Names of plugins to load (without .so extension)");
    puts("");
    puts("Available plugins:");
    puts("  logger      - Logs all strings that pass through");
    puts("  typewriter  - Simulates typewriter effect with delays");
    puts("  uppercaser  - Converts strings to uppercase");
    puts("  rotator     - Move every character to the right; last char wraps");
    puts("  flipper     - Reverses the order of characters");
    puts("  expander    - Expands each character with spaces");
    puts("");
    puts("Example:");
    puts("  ./analyzer 20 uppercaser rotator logger");
    puts("  echo 'hello' | ./analyzer 20 uppercaser rotator logger");
    puts("  echo '<END>' | ./analyzer 20 uppercaser rotator logger");
}

int main(int argc, char** argv) {
    (void)argv;

    // Placeholder - minimal validation to allow compilation/run
    if (argc < 3) {
        fprintf(stderr, "[ERROR] missing arguments\n");
        print_usage();
        return 1;
    }

    char *endp = NULL;
    long qsz = strtol(argv[1], &endp, 10);
    if (endp == argv[1] || qsz <= 0) {
        fprintf(stderr, "[ERROR] invalid queue_size\n");
        print_usage();
        return 1;
    }

    fprintf(stderr, "[INFO] Skeleton main.c: TODO implement full pipeline.\n");
    fprintf(stderr, "[INFO] queue_size=%ld, plugins specified=%d\n", qsz, argc - 2);

    // Exit 0 to indicate skeleton runs; replace with full logic later.
    return 0;
}
