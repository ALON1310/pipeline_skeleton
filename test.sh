#!/usr/bin/env bash
set -euo pipefail

YEAR="$(date +%Y)"
ANALYZER="output/analyzer"
REPORT_DIR="pipeline_reports_${YEAR}"
mkdir -p "$REPORT_DIR"

PASS=0
FAIL=0
LOG="$REPORT_DIR/run.log"
ART_DIR="test_artifacts_${YEAR}"
mkdir -p "$ART_DIR"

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

need_file () { local p="$1"; local msg="$2"; [[ -e "$p" ]] && ok "$msg" || ko "$msg"; }
need_exec () { local p="$1"; local msg="$2"; [[ -x "$p" ]] && ok "$msg" || ko "$msg"; }

run_expect_rc () {
  local expected="$1"; shift
  set +e; "$@" >/dev/null 2>&1; local rc=$?; set -e
  [[ $rc -eq $expected ]] && ok "Exit $expected: $*" || ko "Expected exit $expected, got $rc: $*"
}

contains () {
  local hay="$1"; local needle="$2"; local msg="$3"
  if echo "$hay" | grep -F -q -- "$needle"; then ok "$msg"; else ko "$msg"; fi
}

# --------------------------------------------------------------------
# Phase 1: Build
# --------------------------------------------------------------------
section "Build"
if [[ -x ./build.sh ]]; then
  ok "build.sh present"
  if ./build.sh build >"$REPORT_DIR/build.log" 2>&1; then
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
# Phase 1.5: Lightweight sync unit tests
# --------------------------------------------------------------------
section "Sync unit tests"

run_unit () {
  local bin="$1"; local msg="$2"
  if [[ ! -x "$bin" ]]; then
    ko "$msg (binary missing: $bin)"
    return
  fi
  if timeout 20s "$bin" >"$REPORT_DIR/$(basename "$bin").out" 2>&1; then
    ok "$msg"
  else
    ko "$msg (see $REPORT_DIR/$(basename "$bin").out)"
  fi
}

# Build & run monitor test (unified)
if [[ -f plugins/sync/test_monitor.c ]]; then
  make -s plugins/sync/test_monitor_bin >>"$REPORT_DIR/unit_build.log" 2>&1 || true
  run_unit plugins/sync/test_monitor_bin "monitor: remembered-signal + one-per-signal"
else
  note "plugins/sync/test_monitor.c not found — skipping monitor unit test (OK for submission)"
fi

# Build & run consumer_producer test (optional)
if [[ -f plugins/sync/test_consumer_producer.c ]]; then
  make -s plugins/sync/test_consumer_producer_bin >>"$REPORT_DIR/unit_build.log" 2>&1 || true
  run_unit plugins/sync/test_consumer_producer_bin "consumer_producer: FIFO + blocking + finished + MPMC"
else
  note "plugins/sync/test_consumer_producer.c not found — skipping queue unit test (OK for submission)"
fi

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
for p in logger uppercaser rotator flipper expander typewriter; do
  contains "$usage_out" "$p" "Help lists plugin: $p" || true
done

# --------------------------------------------------------------------
# Phase 3: Plugins
# --------------------------------------------------------------------
section "Plugins"

out="$(printf "hello\n<END>\n" | "$ANALYZER" 6 logger)"
contains "$out" "[logger] hello" "logger prints input verbatim"

out="$(printf "<END>\n" | "$ANALYZER" 6 logger)"
if echo "$out" | grep -q "Pipeline shutdown complete" && ! echo "$out" | grep -q "^\[logger\] <END>"; then
  ok "<END> must not be logged"
else
  ko "<END> mishandled by logger"
fi

out="$(printf "hello\n<END>\n" | "$ANALYZER" 6 uppercaser logger)"
contains "$out" "[logger] HELLO" "uppercaser converts to UPPERCASE"

out="$(printf "abcd\n<END>\n" | "$ANALYZER" 6 rotator logger)"
contains "$out" "[logger] dabc" "rotator shifts last→front"

out="$(printf "abcd\n<END>\n" | "$ANALYZER" 6 flipper logger)"
contains "$out" "[logger] dcba" "flipper reverses order"

out="$(printf "abc\n<END>\n" | "$ANALYZER" 6 expander logger)"
contains "$out" "[logger] a b c" "expander inserts spaces between characters"

out="$(printf "\n<END>\n" | "$ANALYZER" 6 expander logger)"
contains "$out" "[logger] " "expander on empty line yields empty payload"

out="$(printf "X\n<END>\n" | "$ANALYZER" 6 rotator logger)"
contains "$out" "[logger] X" "rotator on single character is identity"

t0=$(date +%s%3N)
out="$(printf "hi\n<END>\n" | "$ANALYZER" 6 typewriter)"
t1=$(date +%s%3N); dt=$((t1 - t0))
if echo "$out" | grep -q "hi" && echo "$out" | grep -q "Pipeline shutdown complete" && [[ $dt -ge 150 ]]; then
  ok "typewriter adds delay (~${dt}ms)"
else
  ko "typewriter timing/content issue (elapsed=${dt}ms)"
fi

# --------------------------------------------------------------------
# Phase 4: I/O semantics
# --------------------------------------------------------------------
section "I/O semantics"

line="$(head -c 1023 /dev/zero | tr '\0' 'A')"
out="$(printf "%s\n<END>\n" "$line" | "$ANALYZER" 8 logger)"
payload="$(echo "$out" | sed -n 's/^\[logger\] //p')"
len=$(printf "%s" "$payload" | wc -c)
[[ "$len" -eq 1023 ]] && ok "reads ≤1024 chars and strips newline (1023 chars payload OK)" \
                      || ko "expected 1023 chars payload, got $len"

out="$(printf "<END>\n" | "$ANALYZER" 8 logger)"
if echo "$out" | grep -q "Pipeline shutdown complete" && ! echo "$out" | grep -q "^\[logger\] <END>"; then
  ok "<END> is not logged as data"
else
  ko "<END> mishandled (logged or no graceful shutdown)"
fi

out="$(printf "trailing  \n<END>\n" | "$ANALYZER" 8 logger)"
contains "$out" "[logger] trailing  " "trailing whitespace preserved; only newline stripped"

# --------------------------------------------------------------------
# Phase 5: Integration
# --------------------------------------------------------------------
section "Integration"

out="$(printf "Hi\nThere\n<END>\n" | "$ANALYZER" 10 uppercaser rotator flipper logger)"
logged=$(echo "$out" | grep -c "\[logger\]" || true)
[[ $logged -eq 2 ]] && ok "multi-stage pipeline forwards two lines" \
                    || ko "unexpected logger count (got $logged, want 2)"

outA="$(printf "abc\n<END>\n" | "$ANALYZER" 6 rotator expander logger)"
outB="$(printf "abc\n<END>\n" | "$ANALYZER" 6 expander rotator logger)"
if [[ "$outA" != "$outB" ]]; then
  ok "plugin order affects output (rotator+expander vs expander+rotator)"
else
  echo "$outA" > "$ART_DIR/order_A.txt"
  echo "$outB" > "$ART_DIR/order_B.txt"
  diff -u "$ART_DIR/order_A.txt" "$ART_DIR/order_B.txt" > "$ART_DIR/order.diff" || true
  ko "expected different outputs when swapping expander/rotator (see $ART_DIR/order.diff)"
fi

out="$(printf "bye\n<END>\n" | "$ANALYZER" 6 logger)"
contains "$out" "Pipeline shutdown complete" "graceful shutdown message"

out="$(printf "<END>\n" | "$ANALYZER" 6 logger)"
contains "$out" "Pipeline shutdown complete" "immediate END handled"

# --------------------------------------------------------------------
# Summary
# --------------------------------------------------------------------
section "Summary"
total=$((PASS + FAIL))
echo "Passed: $PASS / $total"
echo "Failed: $FAIL / $total"
echo "Log:    $LOG"

exit $([[ $FAIL -eq 0 ]] && echo 0 || echo 1)
