#!/usr/bin/env bash
set -euo pipefail

cmd="${1:-build}"

green() { printf "\033[0;32m%s\033[0m\n" "$*"; }
red()   { printf "\033[0;31m%s\033[0m\n" "$*"; }

build_sync_tests() {
  make -s plugins/sync/test_monitor_bin plugins/sync/test_consumer_producer_bin
}

run_sync_tests() {
  echo "Running sync unit tests..."
  ./plugins/sync/test_monitor_bin
  ./plugins/sync/test_consumer_producer_bin
  green "✔ Sync unit tests passed"
}

case "$cmd" in
  build)
    echo "Cleaning..."
    make clean

    echo "Building analyzer and plugins (STRICT=1)..."
    mkdir -p output
    make -s STRICT=1 output/analyzer \
      plugins/logger.so plugins/uppercaser.so \
      plugins/rotator.so plugins/flipper.so \
      plugins/expander.so plugins/typewriter.so

    build_sync_tests
    run_sync_tests

    green "✔ Build complete"
    ;;

  verify)
    echo "Verifying required files..."
    test -f README && test -f build.sh && test -f test.sh && test -f Makefile \
      && test -f main.c && echo "✔ Sources present" \
      || { red "Missing sources"; exit 1; }

    echo "Verifying build artifacts exist..."
    test -x output/analyzer \
      && test -f plugins/logger.so && test -f plugins/uppercaser.so \
      && test -f plugins/rotator.so && test -f plugins/flipper.so \
      && test -f plugins/expander.so && test -f plugins/typewriter.so \
      && echo "✔ Analyzer and .so files present" \
      || { red "Missing build artifacts"; exit 1; }
    ;;

  clean)
    make clean
    ;;

  distclean)
    make distclean 2>/dev/null || true
    ;;

  pack|package)
    "$0" distclean
    echo "Creating submission.tgz (sources only; no output/)..."
    tar -czf submission.tgz \
      README build.sh test.sh Makefile main.c \
      plugins/*.c plugins/*.h \
      plugins/sync/*.c plugins/sync/*.h \
      plugins/plugin_common.c plugins/plugin_common.h \
      plugins/plugin_sdk.h
    green "✔ submission.tgz created"
    echo "Preview (tar contents):"
    tar -tzf submission.tgz | sed 's/^/  /'
    ;;

  *)
    echo "usage: $0 {build|verify|clean|distclean|pack}" >&2
    exit 2
    ;;
esac
