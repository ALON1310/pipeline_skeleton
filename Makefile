# ====== Toolchain & Flags ======
CC      ?= gcc
CFLAGS  := -std=c11 -Wall -Wextra -O0 -g -I. -D_POSIX_C_SOURCE=200809L
LIBS    := -lcheck -lm -lsubunit -lpthread -ldl

# ====== Layout ======
CORE    := plugins
SYNC    := $(CORE)/sync
TESTDIR := test-scripts/tests

# Core sources shared by most tests (monitor + queue + plugin glue)
CORE_SRCS := $(SYNC)/monitor.c $(SYNC)/consumer_producer.c $(CORE)/plugin_common.c

# ====== PHONY ======
.PHONY: all clean deps \
        run_monitor run_queue run_busy run_highfreq run_lateput run_longline run_fullshutdown \
        run_upper run_rotator run_flipper run_integration

all: run_monitor run_queue

# ====== Optional: install test deps inside container ======
deps:
	@echo "Installing test dependencies (check, libsubunit)..."
	apt-get update && apt-get install -y check libsubunit-dev

# ====== 1) monitor ======
test_monitor: $(TESTDIR)/test_monitor.c $(SYNC)/monitor.c
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_monitor.c $(SYNC)/monitor.c $(LIBS)

run_monitor: test_monitor
	./test_monitor

# ====== 2) queue (consumer/producer) ======
test_consumer_producer: $(TESTDIR)/test_consumer_producer.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_consumer_producer.c $(CORE_SRCS) $(LIBS)

run_queue: test_consumer_producer
	./test_consumer_producer

# ====== 3) busy wait ======
test_busy_wait: $(TESTDIR)/test_busy_wait.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_busy_wait.c $(CORE_SRCS) $(LIBS)

run_busy: test_busy_wait
	./test_busy_wait

# ====== 4) high frequency load ======
test_high_freq: $(TESTDIR)/test_high_freq.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_high_freq.c $(CORE_SRCS) $(LIBS)

run_highfreq: test_high_freq
	./test_high_freq

# ====== 5) late put after finish ======
test_late_put_after_finish: $(TESTDIR)/test_late_put_after_finish.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_late_put_after_finish.c $(CORE_SRCS) $(LIBS)

run_lateput: test_late_put_after_finish
	./test_late_put_after_finish

# ====== 6) long line (~1MiB) ======
test_long_line: $(TESTDIR)/test_long_line.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_long_line.c $(CORE_SRCS) $(LIBS)

run_longline: test_long_line
	./test_long_line

# ====== 7) shutdown while queue is full ======
test_shutdown_full_queue: $(TESTDIR)/test_shutdown_full_queue.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_shutdown_full_queue.c $(CORE_SRCS) $(LIBS)

run_fullshutdown: test_shutdown_full_queue
	./test_shutdown_full_queue

# ====== 8) plugin unit tests ======
# NOTE: these test files include the plugin .c directly,
# so we do NOT link the plugin .c files here.

test_uppercaser: $(TESTDIR)/test_uppercaser.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_uppercaser.c $(CORE_SRCS) $(LIBS)

run_upper: test_uppercaser
	./test_uppercaser

test_rotator: $(TESTDIR)/test_rotator.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_rotator.c $(CORE_SRCS) $(LIBS)

run_rotator: test_rotator
	./test_rotator

test_flipper: $(TESTDIR)/test_flipper.c $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_flipper.c $(CORE_SRCS) $(LIBS)

run_flipper: test_flipper
	./test_flipper

# ====== 9) Integration ======
# Build the analyzer binary used by the integration test.
# Adjust the list below if your project does not include expander/typewriter.
output/analyzer: main.c $(CORE_SRCS) \
	$(CORE)/logger.c $(CORE)/uppercaser.c $(CORE)/rotator.c $(CORE)/flipper.c $(CORE)/expander.c $(CORE)/typewriter.c
	mkdir -p output
	$(CC) $(CFLAGS) -o $@ main.c $(CORE_SRCS) \
		$(CORE)/logger.c $(CORE)/uppercaser.c $(CORE)/rotator.c $(CORE)/flipper.c $(CORE)/expander.c $(CORE)/typewriter.c $(LIBS)

# The final integration test binary (a small harness that runs ./output/analyzer)
test_pipeline_integration: $(TESTDIR)/test_pipeline_integration.c output/analyzer
	$(CC) $(CFLAGS) -o $@ $(TESTDIR)/test_pipeline_integration.c $(LIBS)

run_integration: test_pipeline_integration
	./test_pipeline_integration

# ====== Clean ======
clean:
	rm -f test_monitor test_consumer_producer test_busy_wait test_high_freq \
	      test_late_put_after_finish test_long_line test_flipper test_rotator \
	      test_uppercaser test_pipeline_integration test_shutdown_full_queue
