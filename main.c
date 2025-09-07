// main.c — analyzer (release-friendly; debug prints only under DEBUG)

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

/* Plugin interface typedefs (resolved at runtime via dlsym) */
typedef const char* (*plugin_init_fn)(int queue_size);
typedef const char* (*plugin_place_work_fn)(const char* str);
typedef const char* (*plugin_wait_finished_fn)(void);
typedef const char* (*plugin_fini_fn)(void);
typedef void (*plugin_attach_fn)(const char* (*next_place_work)(const char*));

typedef struct {
    char name[64];
    void* handle;
    plugin_init_fn init;
    plugin_place_work_fn place;
    plugin_wait_finished_fn wait;
    plugin_fini_fn fini;
    plugin_attach_fn attach;
} plugin_t;

/* Print the full CLI usage to STDOUT (errors go to STDERR separately). */
static void print_usage(void) {
    printf("Usage: ./analyzer <queue_size> <plugin1> <plugin2> ... <pluginN>\n\n");
    printf("Arguments:\n");
    printf("  queue_size    Maximum number of items in each plugin's queue\n");
    printf("  plugin1..N    Names of plugins to load (without .so extension)\n\n");
    printf("Available plugins:\n");
    printf("  logger        - Logs all strings that pass through\n");
    printf("  typewriter    - Simulates typewriter effect with delays\n");
    printf("  uppercaser    - Converts strings to uppercase\n");
    printf("  rotator       - Move every character to the right.  Last character moves to the beginning.\n");
    printf("  flipper       - Reverses the order of characters\n");
    printf("  expander      - Expands each character with spaces\n\n");
    printf("Example:\n");
    printf("  ./analyzer 20 uppercaser rotator logger\n");
    printf("  echo 'hello' | ./analyzer 20 uppercaser rotator logger\n");
    printf("  echo '<END>' | ./analyzer 20 uppercaser rotator logger\n");
}

/* Parse a base-10 integer from string; return 1 on success, 0 on failure. */
static int parse_int(const char* s, long* out) {
    if (!s || !*s) return 0;
    char *endp = NULL;
    long v = strtol(s, &endp, 10);
    if (endp == s || *endp != '\0') return 0;
    *out = v;
    return 1;
}

int main(int argc, char** argv) {
    /* Step 1: CLI validation */
    if (argc < 3) {
        fprintf(stderr, "[ERR] invalid arguments\n");
        print_usage();
        return 1;
    }

    long qsz = 0;
    if (!parse_int(argv[1], &qsz) || qsz <= 0) {
        fprintf(stderr, "[ERR] queue_size must be a positive integer\n");
        print_usage();
        return 1;
    }

    int n_plugins = argc - 2;
    if (n_plugins <= 0) {
        fprintf(stderr, "[ERR] no plugins specified\n");
        print_usage();
        return 1;
    }

#ifdef DEBUG
    fprintf(stderr, "[DBG] q=%ld, n_plugins=%d\n", qsz, n_plugins);
#endif

    /* Step 2: Load plugin .so and resolve symbols */
    plugin_t* chain = (plugin_t*)calloc((size_t)n_plugins, sizeof(plugin_t));
    if (!chain) {
        fprintf(stderr, "[ERR] OOM\n");
        return 2;
    }

    for (int i = 0; i < n_plugins; ++i) {
        snprintf(chain[i].name, sizeof(chain[i].name), "%s", argv[2 + i]);

        /* Try output/<name>.so first, then plugins/<name>.so */
        char so_paths[2][256];
        snprintf(so_paths[0], sizeof(so_paths[0]), "output/%s.so", chain[i].name);
        snprintf(so_paths[1], sizeof(so_paths[1]), "plugins/%s.so", chain[i].name);

        void* handle = NULL;
        const char* last_err = NULL;
        for (int attempt = 0; attempt < 2 && !handle; ++attempt) {
#ifdef DEBUG
            fprintf(stderr, "[DBG] dlopen %s\n", so_paths[attempt]);
#endif
            handle = dlopen(so_paths[attempt], RTLD_NOW | RTLD_LOCAL);
            if (!handle) last_err = dlerror();
        }

        chain[i].handle = handle;
        if (!chain[i].handle) {
            fprintf(stderr, "[ERR] dlopen failed: %s\n", last_err ? last_err : "unknown");
            print_usage();
            /* Cleanup previously initialized plugins */
            for (int j = i - 1; j >= 0; --j) {
                const char* ferr = chain[j].fini();
                if (ferr) fprintf(stderr, "[WARN] fini error (%s): %s\n", chain[j].name, ferr);
                dlclose(chain[j].handle);
            }
            free(chain);
            return 1;
        }

        chain[i].init   = (plugin_init_fn)dlsym(chain[i].handle, "plugin_init");
        chain[i].place  = (plugin_place_work_fn)dlsym(chain[i].handle, "plugin_place_work");
        chain[i].wait   = (plugin_wait_finished_fn)dlsym(chain[i].handle, "plugin_wait_finished");
        chain[i].fini   = (plugin_fini_fn)dlsym(chain[i].handle, "plugin_fini");
        chain[i].attach = (plugin_attach_fn)dlsym(chain[i].handle, "plugin_attach");

        if (!chain[i].init || !chain[i].place || !chain[i].wait || !chain[i].fini || !chain[i].attach) {
            fprintf(stderr, "[ERR] dlsym missing in %s\n", chain[i].name);
            print_usage();
            dlclose(chain[i].handle);
            for (int j = i - 1; j >= 0; --j) {
                const char* ferr = chain[j].fini();
                if (ferr) fprintf(stderr, "[WARN] fini error (%s): %s\n", chain[j].name, ferr);
                dlclose(chain[j].handle);
            }
            free(chain);
            return 1;
        }

        /* Step 3: Initialize plugin */
        const char* err = chain[i].init((int)qsz);
        if (err) {
            fprintf(stderr, "[ERR] %s init: %s\n", chain[i].name, err);
            for (int j = i - 1; j >= 0; --j) {
                const char* ferr = chain[j].fini();
                if (ferr) fprintf(stderr, "[WARN] fini error (%s): %s\n", chain[j].name, ferr);
                dlclose(chain[j].handle);
            }
            dlclose(chain[i].handle);
            free(chain);
            return 2;
        }

#ifdef DEBUG
        fprintf(stderr, "[DBG] %s ready\n", chain[i].name);
#endif
    }

    /* Step 4: Attach plugins i -> i+1 */
    for (int i = 0; i < n_plugins - 1; ++i) {
        chain[i].attach(chain[i+1].place);
    }

    /* Step 5: Read stdin lines (<=1024), strip EOL, forward to first plugin */
    char buf[1025]; /* 1024 chars + NUL */
    int sent_end = 0;

    while (fgets(buf, sizeof(buf), stdin)) {
        size_t len = strlen(buf);

        /* Strip '\n' if present */
        if (len > 0 && buf[len-1] == '\n') { buf[--len] = '\0'; }
        /* Strip trailing '\r' (for CRLF) */
        if (len > 0 && buf[len-1] == '\r') { buf[--len] = '\0'; }

#ifdef DEBUG
        fprintf(stderr, "[DBG] stdin line: '%s'\n", buf);
#endif
        const char* perr = chain[0].place(buf);
        if (perr) fprintf(stderr, "[WARN] place_work error: %s\n", perr);

        if (strcmp(buf, "<END>") == 0) {
            sent_end = 1;
            break;
        }
    }

    /* If stdin ended without explicit <END>, inject it now (graceful shutdown). */
    if (!sent_end) {
        const char* perr = chain[0].place("<END>");
        if (perr) fprintf(stderr, "[WARN] place_work <END> error: %s\n", perr);
        sent_end = 1;
    }

    /* Step 6: Wait for plugins to finish (ascending order) */
    for (int i = 0; i < n_plugins; ++i) {
        const char* wr = chain[i].wait(); (void)wr;
        if (wr) fprintf(stderr, "[WARN] wait_finished error (%s): %s\n", chain[i].name, wr);
    }

    /* Step 7: Cleanup (finalize in reverse order) */
    for (int i = n_plugins - 1; i >= 0; --i) {
        const char* fr = chain[i].fini();
        if (fr) fprintf(stderr, "[WARN] fini error (%s): %s\n", chain[i].name, fr);
        dlclose(chain[i].handle);
    }
    free(chain);

    /* Step 8: Finalize */
    printf("Pipeline shutdown complete\n");
    fflush(NULL);
    return 0;
}
