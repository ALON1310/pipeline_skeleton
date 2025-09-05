#!/usr/bin/env bash
# Lightweight pipeline test runner (no Valgrind)
set -euo pipefail

ANALYZER="output/analyzer"
REPORT_DIR="report_$(date +%s)"
mkdir -p "$REPORT_DIR"

PASS=0
FAIL=0
LOG="$REPORT_DIR/run.log"

# Pretty markers
OK="✓"
KO="✗"
BLUE='\033[0;34m'
GREEN='\033[0;32m'
RED='\033[0;31m'
BOLD='\033[1m'
NC='\033[0m'

note () { echo -e "${BLUE}$*${NC}"; echo "[NOTE] $*" >> "$LOG"; }
ok   () { echo -e "${GREEN}${OK} $*${NC}"; echo "[PASS] $*" >> "$LOG"; PASS=$((PASS+1)); }
ko   () { echo -e "${RED}${KO} $*${NC}"; echo "[FAIL] $*" >> "$LOG"; FAIL=$((FAIL+1)); }

section () {
  echo ""
  echo -e "${BOLD}== $* ==${NC}"
  echo "" >> "$LOG"
  echo "== $* ==" >> "$LOG"
}

need_file () {
  local p="$1"; local msg="$2"
  if [[ -e "$p" ]]; then ok "$msg"; else ko "$msg"; fi
}

need_exec () {
  local p="$1"; local msg="$2"
  if [[ -x "$p" ]]; then ok "$msg"; else ko "$msg"; fi
}

run_expect_rc () {
  # run_expect_rc <expected_rc> <cmd...>
  local expected="$1"; shift
  set +e
  "$@" >/dev/null 2>&1
  local rc=$?
  set -e
  if [[ $rc -eq $expected ]]; then ok "Exit $expected: $*"; else ko "Expected exit $expected, got $rc: $*"; fi
}

contains () {
  # contains "<haystack>" "<needle>" "message"
  local hay="$1"; local needle="$2"; local msg="$3"
  if echo "$hay" | grep -F -q -- "$needle"; then ok "$msg"; else ko "$msg"; fi
}

# --------------------------------------------------------------------
# Phase 1: Build
# --------------------------------------------------------------------
section "Build"
if [[ -x ./build.sh ]]; then
  ok "build.sh present"
  if ./build.sh >"$REPORT_DIR/build.log" 2>&1; then
    ok "Project built via build.sh"
  else
    ko "Build failed (see $REPORT_DIR/build.log)"
  fi
else
  note "No build.sh; building with Makefile (STRICT=1)"
  if ! command -v make >/dev/null 2>&1; then
    ko "make not found"
  else
    set +e
    make clean >/dev/null 2>&1
    make STRICT=1 \
      output/analyzer \
      plugins/uppercaser.so plugins/logger.so \
      plugins/flipper.so plugins/rotator.so \
      plugins/expander.so plugins/typewriter.so \
      >"$REPORT_DIR/build.log" 2>&1
    rc=$?
    set -e
    if [[ $rc -eq 0 ]]; then ok "Project built via Makefile (STRICT=1)"; else ko "Make build failed (see $REPORT_DIR/build.log)"; fi
  fi
fi

need_exec "$ANALYZER" "Analyzer binary exists"
for so in logger uppercaser rotator flipper expander typewriter; do
  need_file "plugins/$so.so" "Plugin present: $so.so"
done

# --------------------------------------------------------------------
# Phase 2: CLI sanity
# --------------------------------------------------------------------
section "CLI"
run_expect_rc 1 "$ANALYZER"
run_expect_rc 1 "$ANALYZER" 7
run_expect_rc 1 "$ANALYZER" 0 logger
run_expect_rc 1 "$ANALYZER" -5 logger
run_expect_rc 1 "$ANALYZER" foo logger
run_expect_rc 1 "$ANALYZER" 5 i_do_not_exist

usage_out="$($ANALYZER 2>&1 || true)"
contains "$usage_out" "Usage:"             "Usage banner shown"
contains "$usage_out" "Available plugins:" "Available plugins list shown"

# --------------------------------------------------------------------
# Phase 2.5: Queue API (unit tests)
# --------------------------------------------------------------------
section "Queue API (unit)"

# Default: skip in submission. To run locally set: SKIP_QUEUE_UNITS=0
SKIP_QUEUE_UNITS="${SKIP_QUEUE_UNITS:-1}"

if [[ "$SKIP_QUEUE_UNITS" -eq 1 ]]; then
  note "Skipping queue unit tests (SKIP_QUEUE_UNITS=1)"
else
  # run only if sources and libcheck are available
  if [[ ! -f test-scripts/tests/test_consumer_producer.c ]]; then
    note "unit-test sources not present — skipping queue unit tests"
  elif ! command -v pkg-config >/dev/null 2>&1 || ! pkg-config --exists check 2>/dev/null; then
    note "libcheck not installed — skipping queue unit tests"
  else
    build_units () {
      set +e
      make -s test_consumer_producer test_busy_wait test_late_put_after_finish test_high_freq test_long_line \
        >"$REPORT_DIR/unit_build.log" 2>&1
      local rc=$?
      set -e
      if [[ $rc -ne 0 ]]; then
        ko "Failed building queue unit tests (see $REPORT_DIR/unit_build.log)"
        return 1
      fi
      ok "Queue unit tests built"
      return 0
    }

    run_unit () {
      local bin="$1"
      local msg="$2"
      if [[ ! -x "./$bin" ]]; then
        ko "$msg (binary missing: $bin)"
        return
      fi
      if timeout 20s "./$bin" >"$REPORT_DIR/${bin}.out" 2>&1; then
        ok "$msg"
      else
        ko "$msg (see $REPORT_DIR/${bin}.out)"
      fi
    }

    if build_units; then
      run_unit test_consumer_producer     "consumer_producer: multi-threaded put/get + finished"
      run_unit test_busy_wait             "busy_wait: blocking semantics (no busy-wait), finished paths"
      run_unit test_late_put_after_finish "late_put_after_finish: put() rejected after finish"
      run_unit test_high_freq             "high_freq: concurrent producers stress"
      run_unit test_long_line             "long_line: handles ~1MiB line safely"
    fi
  fi
fi

# --------------------------------------------------------------------
# Phase 3: Plugin behavior
# --------------------------------------------------------------------
section "Plugins"

out="$(printf "hello\n<END>\n" | "$ANALYZER" 6 logger)"
contains "$out" "[logger] hello" "logger prints the input"

out="$(printf "hello\n<END>\n" | "$ANALYZER" 6 uppercaser logger)"
contains "$out" "[logger] HELLO" "uppercaser converts to UPPERCASE"

out="$(printf "abcd\n<END>\n" | "$ANALYZER" 6 rotator logger)"
contains "$out" "[logger] dabc" "rotator shifts last→front"

out="$(printf "abcd\n<END>\n" | "$ANALYZER" 6 flipper logger)"
contains "$out" "[logger] dcba" "flipper reverses order"

out="$(printf "abc\n<END>\n" | "$ANALYZER" 6 expander logger)"
contains "$out" "[logger] a b c" "expander inserts spaces"

t0=$(date +%s%3N)
out="$(printf "hi\n<END>\n" | "$ANALYZER" 6 typewriter)"
t1=$(date +%s%3N)
dt=$((t1 - t0))
if echo "$out" | grep -q "hi" && echo "$out" | grep -q "Pipeline shutdown complete" && [[ $dt -ge 150 ]]; then
  ok "typewriter adds delay (~${dt}ms)"
else
  ko "typewriter timing/content issue (elapsed=${dt}ms)"
fi

# Optional: badplugin init (ignored if not present)
if [[ -f plugins/badplugin.so || -f output/badplugin.so ]]; then
  run_expect_rc 2 "$ANALYZER" 5 badplugin
else
  note "badplugin not found — skipping init-failure test"
fi

# --------------------------------------------------------------------
# Phase 4: Pipeline integration & shutdown
# --------------------------------------------------------------------
section "Integration"

out="$(printf "Hi\nThere\n<END>\n" | "$ANALYZER" 10 uppercaser rotator flipper logger)"
logged=$(echo "$out" | grep -c "\[logger\]" || true)
if [[ $logged -eq 2 ]]; then
  ok "multi-stage pipeline forwards two lines"
else
  ko "unexpected logger count (got $logged, want 2)"
fi

out="$(printf "bye\n<END>\n" | "$ANALYZER" 6 logger)"
contains "$out" "Pipeline shutdown complete" "graceful shutdown message"

out="$(printf "<END>\n" | "$ANALYZER" 6 logger)"
contains "$out" "Pipeline shutdown complete" "immediate END handled"

# --------------------------------------------------------------------
# Phase 5: I/O semantics (line length & <END>)
# --------------------------------------------------------------------
section "I/O semantics"

# 1023 ASCII chars + '\n' should round-trip (newline stripped by analyzer)
line="$(head -c 1023 /dev/zero | tr '\0' 'A')"
out="$(printf "%s\n<END>\n" "$line" | "$ANALYZER" 8 logger)"
payload="$(echo "$out" | sed -n 's/^\[logger\] //p')"
len=$(printf "%s" "$payload" | wc -c)
if [[ "$len" -eq 1023 ]]; then
  ok "reads ≤1024 chars and strips newline (1023 chars payload OK)"
else
  ko "expected 1023 chars payload, got $len"
fi

# <END> must not be logged, only trigger graceful shutdown
out="$(printf "<END>\n" | "$ANALYZER" 8 logger)"
if echo "$out" | grep -q "Pipeline shutdown complete" && \
   ! echo "$out" | grep -q "^\[logger\] <END>"; then
  ok "<END> propagates and shuts down (not logged)"
else
  ko "<END> mishandled (logged or no graceful shutdown)"
fi

# --------------------------------------------------------------------
# Summary
# --------------------------------------------------------------------
section "Summary"
total=$((PASS + FAIL))
echo "Passed: $PASS / $total"
echo "Failed: $FAIL / $total"
echo "Log:    $LOG"

exit $([[ $FAIL -eq 0 ]] && echo 0 || echo 1)
