CC ?= gcc-13

# Base flags (C11, warnings on, POSIX 200809 for getline/pthreads)
CFLAGS_COMMON := -std=c11 -Wall -Wextra -O0 -g -D_POSIX_C_SOURCE=200809L -I. -Iplugins

# Assignment-true behavior when STRICT=1 (rotator: right-rotate, expander: insert spaces)
ifdef STRICT
CFLAGS_COMMON += -D_ASSGN_STRICT
CFLAGS_COMMON += -DASSIGNMENT_STRICT
endif

# Linker libraries
LIBS_APP  = -lpthread -ldl

# Output locations
OUTPUT_DIR := output
ANALYZER   := $(OUTPUT_DIR)/analyzer

# Plugins
PLUGINS := uppercaser logger flipper rotator expander typewriter
PLUGIN_SOS := $(addprefix plugins/,$(addsuffix .so,$(PLUGINS)))
PLUGIN_OBJS_COMMON := plugins/plugin_common.c plugins/sync/monitor.c plugins/sync/consumer_producer.c

# Shared-object compile/link flags
PLUGIN_CFLAGS  := -fPIC
PLUGIN_LDFLAGS := -shared

# ---------------- Build (app & plugins) ----------------
$(ANALYZER): main.c
	mkdir -p $(OUTPUT_DIR)
	$(CC) $(CFLAGS_COMMON) -o $@ $< $(LDLIBS_APP)

plugins/%.so: plugins/%.c $(PLUGIN_OBJS_COMMON)
	$(CC) $(CFLAGS_COMMON) $(PLUGIN_CFLAGS) $(PLUGIN_LDFLAGS) -o $@ $^ $(LDLIBS_APP)

# Explicit plugin targets (optional, for clarity)
plugins/uppercaser.so: plugins/uppercaser.c $(PLUGIN_OBJS_COMMON)
	$(CC) $(CFLAGS_COMMON) $(PLUGIN_CFLAGS) $(PLUGIN_LDFLAGS) -o $@ $^ $(LDLIBS_APP)
plugins/logger.so: plugins/logger.c $(PLUGIN_OBJS_COMMON)
	$(CC) $(CFLAGS_COMMON) $(PLUGIN_CFLAGS) $(PLUGIN_LDFLAGS) -o $@ $^ $(LDLIBS_APP)
plugins/flipper.so: plugins/flipper.c $(PLUGIN_OBJS_COMMON)
	$(CC) $(CFLAGS_COMMON) $(PLUGIN_CFLAGS) $(PLUGIN_LDFLAGS) -o $@ $^ $(LDLIBS_APP)
plugins/rotator.so: plugins/rotator.c $(PLUGIN_OBJS_COMMON)
	$(CC) $(CFLAGS_COMMON) $(PLUGIN_CFLAGS) $(PLUGIN_LDFLAGS) -o $@ $^ $(LDLIBS_APP)
plugins/expander.so: plugins/expander.c $(PLUGIN_OBJS_COMMON)
	$(CC) $(CFLAGS_COMMON) $(PLUGIN_CFLAGS) $(PLUGIN_LDFLAGS) -o $@ $^ $(LDLIBS_APP)
plugins/typewriter.so: plugins/typewriter.c $(PLUGIN_OBJS_COMMON)
	$(CC) $(CFLAGS_COMMON) $(PLUGIN_CFLAGS) $(PLUGIN_LDFLAGS) -o $@ $^ $(LDLIBS_APP)

# ---------------- Lightweight sync unit tests ----------------
SYNC_TESTS := plugins/sync/test_monitor_bin plugins/sync/test_consumer_producer_bin

plugins/sync/test_monitor_bin: plugins/sync/monitor.c plugins/sync/test_monitor.c
	$(CC) $(CFLAGS_COMMON) -o $@ $^ $(LDLIBS_APP)

plugins/sync/test_consumer_producer_bin: plugins/sync/consumer_producer.c plugins/sync/monitor.c plugins/sync/test_consumer_producer.c
	$(CC) $(CFLAGS_COMMON) -o $@ $^ $(LDLIBS_APP)

run_sync_tests: $(SYNC_TESTS)
	./plugins/sync/test_monitor_bin && ./plugins/sync/test_consumer_producer_bin

# ---------------- Convenience targets ----------------
build: $(ANALYZER) $(PLUGIN_SOS)
	@true

all: build

.PHONY: all build clean distclean run_sync_tests

# ---------------- Cleanup ----------------
clean:
	rm -f $(PLUGIN_SOS)
	rm -f $(ANALYZER) analyzer.log
	rm -f plugins/sync/test_monitor_bin plugins/sync/test_consumer_producer_bin

# Stronger cleanup for submissions
distclean: clean
	rm -rf my_test_results
	rm -rf $(OUTPUT_DIR)
	rm -f analyzer.log
	rm -rf report_* test_artifacts_*
	find . -maxdepth 1 -type f -perm -111 -name 'test_*' -delete
	find . -type f \( -name '*.o' -o -name '*.gcda' -o -name '*.gcno' -o -name 'vgcore.*' -o -name '*.log' \) -delete
	rm -rf pipeline_reports_* test_artifacts_*
