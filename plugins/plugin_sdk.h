#ifndef PLUGIN_SDK_H
#define PLUGIN_SDK_H

#ifdef __cplusplus
extern "C" {
#endif

// Plugin interface functions every plugin .so must export

// Get the plugin's name
const char* plugin_get_name(void);

// Initialize the plugin with the specified queue size
// Returns NULL on success, or an error message on failure
const char* plugin_init(int queue_size);

// Finalize the plugin - terminate thread gracefully
// Returns NULL on success, or an error message on failure
const char* plugin_fini(void);

// Place work (a string) into the plugin's queue
// Returns NULL on success, or an error message on failure
const char* plugin_place_work(const char* str);

// Attach this plugin to the next plugin in the chain
void plugin_attach(const char* (*next_place_work)(const char*));

// Wait until the plugin has finished processing all work
// Returns NULL on success, or an error message on failure
const char* plugin_wait_finished(void);

#ifdef __cplusplus
}
#endif

#endif // PLUGIN_SDK_H
