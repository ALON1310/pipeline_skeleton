CC      = cc

# Base flags
CFLAGS  = -std=c11 -Wall -Wextra -O0 -g -I. -Iplugins -D_POSIX_C_SOURCE=200809L

# Assignment-true behavior when STRICT=1 (rotator: right-rotate, expander: insert spaces)
ifdef STRICT
CFLAGS += -DASSIGNMENT_STRICT
endif

LIBS_APP  = -lpthread -ldl -lm

# ---------------- Build (app & plugins) ----------------
output/analyzer: main.c
	mkdir -p output
	$(CC) $(CFLAGS) -o $@ main.c $(LIBS_APP)

plugins/uppercaser.so: plugins/uppercaser.c plugins/plugin_common.c plugins/sync/monitor.c plugins/sync/consumer_producer.c
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $^ $(LIBS_APP)

plugins/logger.so: plugins/logger.c plugins/plugin_common.c plugins/sync/monitor.c plugins/sync/consumer_producer.c
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $^ $(LIBS_APP)

plugins/flipper.so: plugins/flipper.c plugins/plugin_common.c plugins/sync/monitor.c plugins/sync/consumer_producer.c
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $^ $(LIBS_APP)

plugins/rotator.so: plugins/rotator.c plugins/plugin_common.c plugins/sync/monitor.c plugins/sync/consumer_producer.c
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $^ $(LIBS_APP)

plugins/expander.so: plugins/expander.c plugins/plugin_common.c plugins/sync/monitor.c plugins/sync/consumer_producer.c
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $^ $(LIBS_APP)

plugins/typewriter.so: plugins/typewriter.c plugins/plugin_common.c plugins/sync/monitor.c plugins/sync/consumer_producer.c
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $^ $(LIBS_APP)

# -------- Lightweight sync unit tests --------
SYNC_TESTS = plugins/sync/test_monitor_bin plugins/sync/test_consumer_producer_bin

# unified monitor test (two scenarios inside one binary)
plugins/sync/test_monitor_bin: plugins/sync/test_monitor.c plugins/sync/monitor.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_APP)

# consumer/producer queue unit test (optional; only if source exists)
plugins/sync/test_consumer_producer_bin: plugins/sync/test_consumer_producer.c plugins/sync/monitor.c plugins/sync/consumer_producer.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_APP)

run_sync_tests: $(SYNC_TESTS)
	./plugins/sync/test_monitor_bin && ./plugins/sync/test_consumer_producer_bin

# ---------------- Convenience targets ----------------
build: output/analyzer \
       plugins/uppercaser.so plugins/logger.so \
       plugins/flipper.so plugins/rotator.so \
       plugins/expander.so plugins/typewriter.so

.PHONY: build clean distclean run_sync_tests

# ---------------- Cleanup ----------------
clean:
	rm -f plugins/*.so
	rm -f output/analyzer analyzer.log
	rm -f plugins/sync/test_*_bin

# Stronger cleanup for submissions
distclean: clean
	# remove extra build/test artifacts that shouldn't be submitted
	rm -rf my_test_results
	rm -rf output
	rm -f analyzer.log
	# remove test artifact folders (old & new names)
	rm -rf report_* test_artifacts_*
	# delete any ad-hoc test binaries in repo root (not sources)
	find . -maxdepth 1 -type f -perm -111 -name 'test_*' -delete
	# delete common compiler/coverage/valgrind droppings
	find . -type f \( -name '*.o' -o -name '*.gcda' -o -name '*.gcno' -o -name 'vgcore.*' -o -name '*.log' \) -delete
	rm -rf pipeline_reports_* test_artifacts_*
