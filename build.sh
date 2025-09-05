#!/usr/bin/env bash
# Build helper for the Modular Pipeline project
set -euo pipefail

# ---------- config ----------
PLUGINS=(logger uppercaser rotator flipper expander typewriter)

# ---------- colors ----------
GREEN='\033[0;32m'; RED='\033[0;31m'; BLUE='\033[0;34m'; BOLD='\033[1m'; NC='\033[0m'
ok()   { echo -e "${GREEN}✔ $*${NC}"; }
err()  { echo -e "${RED}✘ $*${NC}"; }
note() { echo -e "${BLUE}$*${NC}"; }

usage() {
  cat <<EOF
Usage: $0 {build|clean|distclean|verify|pack}

  build      Clean & build analyzer + all plugins with STRICT=1 (via Makefile)
  clean      make clean
  distclean  make distclean (ignored if target missing)
  verify     Sanity-check required files/structure after build
  pack       Create submission.tgz with only source files (no output/)
EOF
}

build_all() {
  note "Cleaning..."
  make clean >/dev/null 2>&1 || true

  note "Building analyzer and plugins (STRICT=1)..."
  make STRICT=1 \
    output/analyzer \
    $(printf "plugins/%s.so " "${PLUGINS[@]}")

  ok "Build complete"
}

verify_layout() {
  note "Verifying required files..."
  # root files
  for f in main.c README build.sh test.sh Makefile; do
    [[ -e "$f" ]] || { err "Missing: $f"; exit 1; }
  done
  # common + sync headers/sources
  for f in plugins/plugin_common.c plugins/plugin_common.h plugins/plugin_sdk.h \
           plugins/sync/consumer_producer.c plugins/sync/consumer_producer.h \
           plugins/sync/monitor.c plugins/sync/monitor.h; do
    [[ -e "$f" ]] || { err "Missing: $f"; exit 1; }
  done
  # plugin .c sources
  for p in "${PLUGINS[@]}"; do
    [[ -e "plugins/$p.c" ]] || { err "Missing plugin source: plugins/$p.c"; exit 1; }
  done
  ok "Sources present"

  note "Verifying build artifacts exist..."
  [[ -x output/analyzer ]] || { err "Missing binary: output/analyzer"; exit 1; }
  for p in "${PLUGINS[@]}"; do
    [[ -f "plugins/$p.so" ]] || { err "Missing plugin .so: plugins/$p.so"; exit 1; }
  done
  ok "Analyzer and .so files present"
}

pack_sources() {
  verify_layout
  note "Creating submission.tgz (sources only; no output/)..."
  # Only include the files required by the assignment
  tar -czf submission.tgz \
    README build.sh test.sh Makefile main.c \
    plugins/*.c plugins/*.h \
    plugins/sync/*.c plugins/sync/*.h
  ok "submission.tgz created"
  note "Preview (tar contents):"
  tar -tzf submission.tgz | sed 's/^/  /'
}

cmd="${1:-build}"
case "$cmd" in
  build)      build_all ;;
  clean)      make clean ;;
  distclean)  make distclean 2>/dev/null || true ;;
  verify)     verify_layout ;;
  pack|package) pack_sources ;;
  -h|--help|help) usage ;;
  *) err "Unknown command: $cmd"; usage; exit 2 ;;
esac
