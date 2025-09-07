#!/usr/bin/env bash
set -euo pipefail

# Colors (for nicer output)
GREEN='\033[0;32m'
RED='\033[0;31m'
NC='\033[0m'
print_status() { echo -e "${GREEN}[BUILD]${NC} $*"; }
print_error()  { echo -e "${RED}[ERROR]${NC} $*"; }

# Compiler and common flags
# If gcc-13 is not installed on your machine, export CC=gcc before running.
CC=${CC:-gcc-13}
CFLAGS_COMMON=(-std=c11 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -O0 -g -I. -Iplugins -Iplugins/sync)
LDLIBS_APP=(-ldl -lpthread)

# Honor STRICT=1 for assignment-specific behavior (used by tests)
if [[ "${STRICT:-0}" == "1" ]]; then
  CFLAGS_COMMON+=( -DASSIGNMENT_STRICT )
fi

plugins=(logger uppercaser rotator flipper expander typewriter)

cmd="${1:-build}"

case "$cmd" in
  build)
    rm -rf output && mkdir -p output

    # Build main analyzer
    print_status "Building analyzer"
    set -x
    "$CC" "${CFLAGS_COMMON[@]}" -o output/analyzer main.c "${LDLIBS_APP[@]}"
    { set +x; } 2>/dev/null
    print_status "Built: output/analyzer"

    # Build each plugin into output/<name>.so (exactly as per the assignment)
    for plugin_name in "${plugins[@]}"; do
      print_status "Building plugin: ${plugin_name}"
      set -x
      "$CC" "${CFLAGS_COMMON[@]}" -fPIC -shared -o "output/${plugin_name}.so" \
        "plugins/${plugin_name}.c" \
        plugins/plugin_common.c \
        plugins/sync/monitor.c \
        plugins/sync/consumer_producer.c \
        "${LDLIBS_APP[@]}"
      rc=$?
      { set +x; } 2>/dev/null
      if [[ $rc -ne 0 ]]; then
        print_error "Failed to build ${plugin_name}"
        exit 1
      fi
    done

    print_status "All plugins built into output/"
    ;;

  clean)
    rm -f output/analyzer output/*.so analyzer.log || true
    ;;

  *)
    echo "Usage: $0 {build|clean}" >&2
    exit 2
    ;;
esac
