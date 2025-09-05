CC      = cc

# Base flags
CFLAGS  = -std=c11 -Wall -Wextra -O0 -g -I. -Iplugins -D_POSIX_C_SOURCE=200809L

# Turn on assignment-true behavior when STRICT=1 (rotator: right-rotate, expander: insert spaces)
ifdef STRICT
CFLAGS += -DASSIGNMENT_STRICT
endif

LIBS_TEST = -lcheck -lm -lsubunit -lpthread -ldl
LIBS_APP  = -lpthread -ldl -lm

# ---------------- Unit Tests ----------------
run_monitor: test_monitor
	./test_monitor

test_monitor: test-scripts/tests/test_monitor.c plugins/sync/monitor.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

run_queue: test_consumer_producer
	./test_consumer_producer

 test_consumer_producer: test-scripts/tests/test_consumer_producer.c plugins/sync/monitor.c plugins/sync/consumer_producer.c plugins/plugin_common.c
	$(CC) $(CFLAGS) -Wno-format-truncation -o $@ $^ $(LIBS_TEST)


run_busy: test_busy_wait
	./test_busy_wait

test_busy_wait: test-scripts/tests/test_busy_wait.c plugins/sync/monitor.c plugins/sync/consumer_producer.c plugins/plugin_common.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

run_highfreq: test_high_freq
	./test_high_freq

test_high_freq: test-scripts/tests/test_high_freq.c plugins/sync/monitor.c plugins/sync/consumer_producer.c plugins/plugin_common.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

run_lateput: test_late_put_after_finish
	./test_late_put_after_finish

test_late_put_after_finish: test-scripts/tests/test_late_put_after_finish.c plugins/sync/monitor.c plugins/sync/consumer_producer.c plugins/plugin_common.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

run_longline: test_long_line
	./test_long_line

test_long_line: test-scripts/tests/test_long_line.c plugins/sync/monitor.c plugins/sync/consumer_producer.c plugins/plugin_common.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

run_fullshutdown: test_shutdown_full_queue
	./test_shutdown_full_queue

test_shutdown_full_queue: test-scripts/tests/test_shutdown_full_queue.c plugins/sync/monitor.c plugins/sync/consumer_producer.c plugins/plugin_common.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

test_uppercaser: test-scripts/tests/test_uppercaser.c \
                 plugins/sync/monitor.c plugins/sync/consumer_producer.c \
                 plugins/plugin_common.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

run_upper: test_uppercaser
	./test_uppercaser

run_rotator: test_rotator
	./test_rotator

test_rotator: test-scripts/tests/test_rotator.c plugins/sync/monitor.c plugins/sync/consumer_producer.c plugins/plugin_common.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

# flipper (unit)
test_flipper: test-scripts/tests/test_flipper.c \
              plugins/sync/monitor.c plugins/sync/consumer_producer.c \
              plugins/plugin_common.c plugins/flipper.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

run_flipper: test_flipper
	./test_flipper

# ---------------- Integration ----------------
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

test_pipeline_integration: test-scripts/tests/test_pipeline_integration.c
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS_TEST)

run_integration: output/analyzer \
                 plugins/uppercaser.so plugins/logger.so \
                 plugins/flipper.so plugins/rotator.so \
                 plugins/expander.so plugins/typewriter.so \
                 test_pipeline_integration
	./test_pipeline_integration

run_all: run_monitor run_queue run_busy run_highfreq run_lateput run_longline run_upper run_rotator run_flipper run_integration

.PHONY: run_all run_monitor run_queue run_busy run_highfreq run_lateput run_longline run_upper run_rotator run_flipper run_integration clean distclean

# ---------------- Cleanup ----------------
clean:
	rm -f test_monitor test_consumer_producer test_busy_wait test_high_freq \
	      test_late_put_after_finish test_long_line test_flipper test_rotator \
	      test_uppercaser test_pipeline_integration test_shutdown_full_queue
	rm -f plugins/*.so
	rm -f output/analyzer analyzer.log

# Stronger cleanup for submissions
distclean: clean
	# remove extra build/test artifacts that shouldn't be submitted
	rm -rf my_test_results
	rm -rf output
	rm -f analyzer.log
	# delete any ad-hoc test binaries in repo root (not sources)
	find . -maxdepth 1 -type f -perm -111 -name 'test_*' -delete
	# delete common compiler/coverage/valgrind droppings
	find . -type f \( -name '*.o' -o -name '*.gcda' -o -name '*.gcno' -o -name 'vgcore.*' -o -name '*.log' \) -delete
