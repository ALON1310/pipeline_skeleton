#!/usr/bin/env bash
set -euo pipefail

# -------- Pretty output --------
GREEN='\033[0;32m'
RED='\033[0;31m'
NC='\033[0m'
print_status() { echo -e "${GREEN}[BUILD]${NC} $*"; }
print_error()  { echo -e "${RED}[ERROR]${NC} $*"; }

# -------- Compiler / flags --------
# If gcc-13 is not installed, export CC=gcc before running.
CC=${CC:-gcc-13}
CFLAGS_COMMON=(-std=c11 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -O0 -g -I. -Iplugins -Iplugins/sync)
LDLIBS_APP=(-ldl -lpthread)

# Honor STRICT=1 from the environment
if [[ "${STRICT:-0}" == "1" ]]; then
  CFLAGS_COMMON+=( -DASSIGNMENT_STRICT )
fi

# Required plugins to build (names without .so)
plugins=(logger uppercaser rotator flipper expander typewriter)

# -------- Core builders (strict; fail fast) --------
build_analyzer() {
  print_status "Building analyzer"
  set -x
  "$CC" "${CFLAGS_COMMON[@]}" -o output/analyzer main.c "${LDLIBS_APP[@]}"
  { set +x; } 2>/dev/null
  print_status "Built: output/analyzer"
}

build_plugin_so() {
  local name="$1"
  print_status "Building plugin: ${name}"
  set -x
  "$CC" "${CFLAGS_COMMON[@]}" -fPIC -shared -o "output/${name}.so" \
    "plugins/${name}.c" \
    plugins/plugin_common.c \
    plugins/sync/monitor.c \
    plugins/sync/consumer_producer.c \
    "${LDLIBS_APP[@]}"
  { set +x; } 2>/dev/null
}

# -------- Optional builders (never run in default 'build') --------
build_optional_badplugin() {
  if [[ -f plugins/badplugin.c ]]; then
    build_plugin_so "badplugin"
  fi
}

build_optional_unit_tests() {
  # Build monitor_test if source exists
  if [[ -f plugins/sync/monitor_test.c ]]; then
    print_status "Building monitor_test"
    set -x
    "$CC" "${CFLAGS_COMMON[@]}" -o output/monitor_test \
      plugins/sync/monitor_test.c \
      plugins/sync/monitor.c \
      "${LDLIBS_APP[@]}"
    { set +x; } 2>/dev/null
  fi

  # Build consumer_producer_test if source exists
  if [[ -f plugins/sync/consumer_producer_test.c ]]; then
    print_status "Building consumer_producer_test"
    set -x
    "$CC" "${CFLAGS_COMMON[@]}" -o output/consumer_producer_test \
      plugins/sync/consumer_producer_test.c \
      plugins/sync/consumer_producer.c \
      plugins/sync/monitor.c \
      "${LDLIBS_APP[@]}"
    { set +x; } 2>/dev/null
  fi
}

# -------- Entry points --------
cmd="${1:-build}"

case "$cmd" in
  build)
    rm -rf output && mkdir -p output
    build_analyzer
    for plugin_name in "${plugins[@]}"; do
      build_plugin_so "${plugin_name}"
    done
    print_status "All required artifacts are in output/"
    ;;

  unit)
    mkdir -p output
    build_optional_unit_tests
    print_status "Optional unit tests (if sources exist) are in output/"
    ;;

  bad)
    mkdir -p output
    build_optional_badplugin
    print_status "Optional badplugin (if source exists) is in output/"
    ;;

  clean)
    rm -f output/analyzer output/*.so output/*_test analyzer.log || true
    ;;

  *)
    echo "Usage: $0 {build|unit|bad|clean}" >&2
    exit 2
    ;;
esac
