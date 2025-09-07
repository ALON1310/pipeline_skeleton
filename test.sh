#!/usr/bin/env bash
set -e

ANALYZER=output/analyzer
OUTDIR=my_test_results
mkdir -p "$OUTDIR"

TOTAL=0
PASSED=0
FAILED=0

log="$OUTDIR/test_log.txt"
err="$OUTDIR/test_errors.txt"
echo "Pipeline System Test Log - $(date)" > "$log"
: > "$err"

# Colors:
RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m'

# Helpers:
pass() {
  echo "[PASS] $1"
  echo "[PASS] $1" >> "$log"
  PASSED=$((PASSED+1))
  TOTAL=$((TOTAL+1))
}

fail() {
  echo -e "${RED}[FAIL]${NC} $1"
  echo "[FAIL] $1" >> "$log"
  echo "  $1" >> "$err"
  FAILED=$((FAILED+1))
  TOTAL=$((TOTAL+1))
}

section_summary() {
  local name="$1"
  if [ "$section_failed" -eq 0 ]; then
    echo -e "${GREEN}All tests passed in $name${NC}"
  else
    echo -e "${RED}$section_failed tests failed in $name${NC}"
  fi
  echo ""
}

# ============================================================
#  1. Build Tests:
# ============================================================
section_failed=0

# Build script exists
if [[ -x ./build.sh ]]; then
  pass "Build script exists"
else
  fail "Build script missing"; section_failed=$((section_failed+1))
fi

# Project builds (capture log)
./build.sh > "$OUTDIR/build.log" 2>&1 && pass "Project builds" || { fail "Build failed"; section_failed=$((section_failed+1)); }

# Analyzer exists
[[ -x "$ANALYZER" ]] && pass "Analyzer binary exists" || { fail "Analyzer binary missing"; section_failed=$((section_failed+1)); }

# Plugins exist
for p in logger uppercaser rotator flipper expander typewriter; do
  [[ -f "output/$p.so" ]] && pass "Plugin $p exists" || { fail "Plugin $p missing"; section_failed=$((section_failed+1)); }
done

section_summary "Build Tests"

# ============================================================
# 1.5 Sync Unit Tests (monitor / consumer_producer)
# ============================================================
section_failed=0

if [[ -x output/monitor_test && -x output/consumer_producer_test ]]; then
  if command -v timeout >/dev/null 2>&1; then
    timeout 10s output/monitor_test > "$OUTDIR/monitor_test.log" 2>&1 \
      && pass "monitor unit tests" || { fail "monitor unit tests failed"; section_failed=$((section_failed+1)); }
    timeout 10s output/consumer_producer_test > "$OUTDIR/cp_test.log" 2>&1 \
      && pass "consumer_producer unit tests" || { fail "consumer_producer unit tests failed"; section_failed=$((section_failed+1)); }
  else
    output/monitor_test > "$OUTDIR/monitor_test.log" 2>&1 \
      && pass "monitor unit tests" || { fail "monitor unit tests failed"; section_failed=$((section_failed+1)); }
    output/consumer_producer_test > "$OUTDIR/cp_test.log" 2>&1 \
      && pass "consumer_producer unit tests" || { fail "consumer_producer unit tests failed"; section_failed=$((section_failed+1)); }
  fi
else
  echo "Sync unit tests not built, skipping"
fi

section_summary "Sync Unit Tests"


# ============================================================
# 2. Command Line Tests:
# ============================================================
section_failed=0

# No args => exit 1
"$ANALYZER" >/dev/null 2>&1 && fail "No args should fail" || { [[ $? -eq 1 ]] && pass "No args rejected with exit 1" || fail "Wrong exit code for no args"; }

# Missing plugin => exit 1
"$ANALYZER" 5 >/dev/null 2>&1 && fail "Missing plugin arg accepted" || { [[ $? -eq 1 ]] && pass "Missing plugin arg rejected with exit 1" || fail "Wrong exit code for missing plugin"; }

# Zero queue
"$ANALYZER" 0 logger >/dev/null 2>&1 && fail "Zero queue size accepted" || { [[ $? -eq 1 ]] && pass "Zero queue size rejected with exit 1" || fail "Wrong exit code for zero queue"; }

# Negative queue
"$ANALYZER" -3 logger >/dev/null 2>&1 && fail "Negative queue size accepted" || { [[ $? -eq 1 ]] && pass "Negative queue size rejected with exit 1" || fail "Wrong exit code for negative queue"; }

# Non-numeric queue
"$ANALYZER" foo logger >/dev/null 2>&1 && fail "Non-numeric queue size accepted" || { [[ $? -eq 1 ]] && pass "Non-numeric queue size rejected with exit 1" || fail "Wrong exit code for non-numeric queue"; }

# Non-existent plugin
"$ANALYZER" 5 fakeplugin >/dev/null 2>&1 && fail "Non-existent plugin accepted" || { [[ $? -eq 1 ]] && pass "Non-existent plugin rejected with exit 1" || fail "Wrong exit code for fake plugin"; }

# Usage shape (stdout text includes both headers)
out="$("$ANALYZER" 2>&1 || true)"
if echo "$out" | grep -q "Usage:" && echo "$out" | grep -q "Available plugins:"; then
  pass "Usage help format correct"
else
  fail "Usage help format incorrect"; section_failed=$((section_failed+1))
fi

section_summary "Command Line Tests"

# ============================================================
# 3. Plugin Functional Tests:
# ============================================================
section_failed=0

out=$(echo -e "hello\n<END>" | "$ANALYZER" 5 logger)
echo "$out" | grep -q "^\[logger\] hello$" && pass "Logger works" || { fail "Logger broken"; section_failed=$((section_failed+1)); }

out=$(echo -e "hello\n<END>" | "$ANALYZER" 5 uppercaser logger)
echo "$out" | grep -q "^\[logger\] HELLO$" && pass "Uppercaser works" || { fail "Uppercaser broken"; section_failed=$((section_failed+1)); }

out=$(echo -e "abcd\n<END>" | "$ANALYZER" 5 rotator logger)
echo "$out" | grep -q "^\[logger\] dabc$" && pass "Rotator works" || { fail "Rotator broken"; section_failed=$((section_failed+1)); }

out=$(echo -e "abcd\n<END>" | "$ANALYZER" 5 flipper logger)
echo "$out" | grep -q "^\[logger\] dcba$" && pass "Flipper works" || { fail "Flipper broken"; section_failed=$((section_failed+1)); }

out=$(echo -e "abc\n<END>" | "$ANALYZER" 5 expander logger)
echo "$out" | grep -q "^\[logger\] a b c$" && pass "Expander works" || { fail "Expander broken"; section_failed=$((section_failed+1)); }

start=$(date +%s%3N)
out=$(echo -e "hi\n<END>" | "$ANALYZER" 5 typewriter)
end=$(date +%s%3N)
elapsed=$((end - start))
if echo "$out" | grep -q "^\[typewriter\] hi$"; then
  if [ "$elapsed" -ge 150 ]; then
    pass "Typewriter prints with delay (~${elapsed}ms) - for hi"
  else
    fail "Typewriter printed too fast (${elapsed}ms)"; section_failed=$((section_failed+1))
  fi
else
  fail "Typewriter output missing"; section_failed=$((section_failed+1))
fi

section_summary "Plugin Functional Tests"

# ============================================================
# 4. Init Failure Tests:
# ============================================================
section_failed=0
if [[ -f output/badplugin.so ]]; then
  "$ANALYZER" 5 badplugin >/dev/null 2>&1 && fail "Bad init accepted" || { [[ $? -eq 2 ]] && pass "Init failure exits with 2" || fail "Wrong exit code for init failure"; }
else
  echo "Skipping init failure test (no badplugin)"
fi
section_summary "Init Failure Tests"

# ============================================================
# 5. Shutdown & Memory Tests (with Valgrind):
# ============================================================
section_failed=0

# Normal shutdown message
res=$(echo -e "bye\n<END>" | "$ANALYZER" 5 logger)
echo "$res" | grep -q "Pipeline shutdown complete" && pass "Shutdown message present" || { fail "Shutdown missing"; section_failed=$((section_failed+1)); }

# Immediate END
res=$(echo -e "<END>" | "$ANALYZER" 5 logger)
echo "$res" | grep -q "Pipeline shutdown complete" && pass "Immediate END ok" || { fail "Immediate END fail"; section_failed=$((section_failed+1)); }

# ---- Valgrind helpers ----
if command -v valgrind &>/dev/null; then
  export LANG=C
  VTO="${VALGRIND_TIMEOUT:-360}"
  STRESS_N="${STRESS_N:-30}"
  STRESS_QSIZE="${STRESS_QSIZE:-40}"
  VG=(valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes)

  section_fail() { fail "$1"; section_failed=$((section_failed+1)); }

  has_no_leaks() {
    grep -q "All heap blocks were freed -- no leaks are possible" "$1" || \
    (grep -q "definitely lost: *0 bytes" "$1" && grep -q "possibly lost: *0 bytes" "$1")
  }

  run_vg() {
    # Usage: run_vg <input_text> <out_file> -- <analyzer args...>
    local in_text="$1"; local out_file="$2"; shift 2
    local -a cmd
    if command -v timeout >/dev/null 2>&1; then
      cmd=(timeout -k 10s "${VTO}s" "${VG[@]}" "$@")
    else
      cmd=("${VG[@]}" "$@")
    fi
    local tmp_in; tmp_in="$(mktemp)"
    printf "%b" "$in_text" > "$tmp_in"
    "${cmd[@]}" < "$tmp_in" > /dev/null 2> "$out_file"
    local rc=$?
    rm -f "$tmp_in"
    return $rc
  }

  echo "[INFO] Running Valgrind (single)…"
  out_single="$OUTDIR/valgrind_single.log"
  if run_vg "xx\n<END>\n" "$out_single" -- "$ANALYZER" 5 logger; then
    if has_no_leaks "$out_single"; then
      pass "No leaks in single-plugin run"
    else
      section_fail "Leaks detected in single-plugin run"
    fi
  else
    rc=$?
    if [ "$rc" = 124 ]; then section_fail "Valgrind (single) timed out after ${VTO}s"
    else section_fail "Valgrind (single) failed (rc=$rc)"; fi
  fi

  echo "[INFO] Running Valgrind (multi)…"
  out_multi="$OUTDIR/valgrind_multi.log"
  if run_vg "abc\n<END>\n" "$out_multi" -- "$ANALYZER" 5 uppercaser rotator flipper logger; then
    if has_no_leaks "$out_multi"; then
      pass "No leaks in multi-plugin chain"
    else
      section_fail "Leaks detected in multi-plugin chain"
    fi
  else
    rc=$?
    if [ "$rc" = 124 ]; then section_fail "Valgrind (multi) timed out after ${VTO}s"
    else section_fail "Valgrind (multi) failed (rc=$rc)"; fi
  fi

  echo "[INFO] Running Valgrind (stress)…"
  stress_text="$(printf '%s\n' $(seq 1 "$STRESS_N"))<END>\n"
  out_stress="$OUTDIR/valgrind_stress.log"
  if run_vg "$stress_text" "$out_stress" -- "$ANALYZER" "$STRESS_QSIZE" uppercaser flipper expander logger; then
    if has_no_leaks "$out_stress"; then
      pass "No leaks under stress"
    else
      section_fail "Leaks detected under stress"
    fi
  else
    rc=$?
    if [ "$rc" = 124 ]; then section_fail "Valgrind (stress) timed out after ${VTO}s"
    else section_fail "Valgrind (stress) failed (rc=$rc)"; fi
  fi
else
  echo "Valgrind not installed, skipping memory leak tests"
fi

section_summary "Shutdown & Memory Tests"

# ============================================================
# 6. Integration Tests:
# ============================================================
section_failed=0

in="Hello\nWorld\n<END>"
out=$(echo -e "$in" | "$ANALYZER" 10 uppercaser rotator flipper logger)
cnt=$(echo "$out" | grep -c "^\[logger\]")
[[ "$cnt" -eq 2 ]] && pass "Realistic multi-plugin chain" || fail "Integration failed"

out="$("$ANALYZER" invalid logger 2>&1 || true)"
echo "$out" | grep -q "Usage:" && pass "Error recovery shows usage" || fail "No usage on error"

section_summary "Integration Tests"

# ============================================================
# 7. Edge Case Tests:
# ============================================================
section_failed=0

# 7.1 CRLF handling (Windows line endings)
out=$(printf "hi\r\n<END>\r\n" | "$ANALYZER" 5 logger)
echo "$out" | grep -q '^\[logger\] hi$' && pass "CRLF handled" || { fail "CRLF not handled"; section_failed=$((section_failed+1)); }

# 7.2 Empty line for typewriter
out=$(echo -e "\n<END>" | "$ANALYZER" 5 typewriter)
echo "$out" | grep -qx "\[typewriter\] " && pass "Typewriter empty line" || { fail "Typewriter empty line fail"; section_failed=$((section_failed+1)); }

# 7.3 EOF without <END> when last plugin is silent
out=$(echo -n "hello" | "$ANALYZER" 5 uppercaser)
echo "$out" | grep -q "Pipeline shutdown complete" && pass "EOF without <END> (silent last plugin)" || { fail "EOF silent last plugin"; section_failed=$((section_failed+1)); }

# 7.4 Multiple <END> (only first should matter)
out=$(printf "a\n<END>\nextra\n" | "$ANALYZER" 5 logger)
echo "$out" | grep -q "^\[logger\] a$" && echo "$out" | grep -q "Pipeline shutdown complete" \
  && pass "Multiple <END> safe" || { fail "Multiple <END> unsafe"; section_failed=$((section_failed+1)); }

# 7.5 Backpressure with slow middle plugin (queue=1) — time-bounded
if command -v timeout >/dev/null 2>&1; then
  set +e
  out=$(timeout 10s bash -c 'printf "a\nb\n<END>\n" | "'"$ANALYZER"'" 1 uppercaser typewriter logger')
  rc=$?
  set -e
else
  set +e
  out=$(printf "a\nb\n<END>\n" | "$ANALYZER" 1 uppercaser typewriter logger)
  rc=$?
  set -e
fi
if [ ${rc:-0} -ne 0 ]; then
  fail "Backpressure test timed out or failed (rc=$rc)"
  section_failed=$((section_failed+1))
else
  echo "$out" | grep -q "^\[typewriter\] " && echo "$out" | grep -q "Pipeline shutdown complete" \
    && pass "Backpressure with slow middle plugin" \
    || { fail "Backpressure deadlock/sync issue"; section_failed=$((section_failed+1)); }
fi

# 7.6 Long/duplicate chain correctness — more generous timeout & bigger queue
LONG_CHAIN_TO="${LONG_CHAIN_TO:-20s}"   # you can override via env if needed
if command -v timeout >/dev/null 2>&1; then
  set +e
  out=$(timeout -k 2s "$LONG_CHAIN_TO" bash -c 'printf "ab\n<END>\n" | "'"$ANALYZER"'" 50 uppercaser rotator rotator flipper expander logger')
  rc=$?
  set -e
else
  set +e
  out=$(printf "ab\n<END>\n" | "$ANALYZER" 50 uppercaser rotator rotator flipper expander logger)
  rc=$?
  set -e
fi
if [ ${rc:-0} -ne 0 ]; then
  echo "[DEBUG] Long chain output (partial):"
  echo "$out" | sed -e 's/^/| /' | head -n 50
  fail "Long/duplicate chain timed out or failed (rc=$rc)"
  section_failed=$((section_failed+1))
else
  echo "$out" | grep -Eq '^\[logger\] B A$' \
    && pass "Long/duplicate chain OK" \
    || { 
         echo "[DEBUG] Long chain output:"
         echo "$out" | sed -e 's/^/| /'
         fail "Long/duplicate chain fail"
         section_failed=$((section_failed+1))
       }
fi

# 7.7 Uppercaser ASCII-only
out=$(echo -e "Az0!\n<END>" | "$ANALYZER" 5 uppercaser logger)
echo "$out" | grep -q "^\[logger\] AZ0!$" && pass "Uppercaser ASCII-only" || { fail "Uppercaser changed non-letters"; section_failed=$((section_failed+1)); }

# 7.8 Rotator empty and single char
ok1=1; ok2=1
out=$(echo -e "\n<END>" | "$ANALYZER" 5 rotator logger)
echo "$out" | grep -q "^\[logger\] $" && ok1=0 || ok1=1
out=$(echo -e "x\n<END>" | "$ANALYZER" 5 rotator logger)
echo "$out" | grep -q "^\[logger\] x$" && ok2=0 || ok2=1
[[ $ok1 -eq 0 && $ok2 -eq 0 ]] && pass "Rotator empty/single-char OK" || { fail "Rotator edge cases"; section_failed=$((section_failed+1)); }

# 7.9 Flipper palindrome remains same
out=$(echo -e "abba\n<END>" | "$ANALYZER" 5 flipper logger)
echo "$out" | grep -q "^\[logger\] abba$" && pass "Flipper palindrome OK" || { fail "Flipper palindrome fail"; section_failed=$((section_failed+1)); }

# 7.10 Expander single char unchanged
out=$(echo -e "Z\n<END>" | "$ANALYZER" 5 expander logger)
echo "$out" | grep -q "^\[logger\] Z$" && pass "Expander single-char OK" || { fail "Expander single-char fail"; section_failed=$((section_failed+1)); }

# 7.11 Non-existent plugin inside chain rejected
set +e
"$ANALYZER" 5 uppercaser not_exist logger >/dev/null 2>&1
rc=$?
set -e
[[ $rc -ne 0 ]] && pass "Non-existent plugin inside chain rejected" || { fail "Non-existent plugin inside chain accepted"; section_failed=$((section_failed+1)); }

# 7.12 Large queue size smoke
set +e
echo -e "ok\n<END>" | "$ANALYZER" 1000 logger >/dev/null
rc=$?
set -e
[[ $rc -eq 0 ]] && pass "Large queue size OK" || { fail "Large queue size crash"; section_failed=$((section_failed+1)); }

# 7.13 Preserve leading/trailing spaces
out=$(echo -e "  a b  \n<END>" | "$ANALYZER" 5 logger)
echo "$out" | grep -q "^\[logger\]   a b  $" && pass "Preserve leading/trailing spaces" || { fail "Unexpected trimming of spaces"; section_failed=$((section_failed+1)); }

# 7.14 1024-char boundary line (count only the first logger line)
longA="$(head -c 1024 < /dev/zero | tr '\0' 'A')"
out=$(printf "%s\n<END>\n" "$longA" | "$ANALYZER" 8 logger)

# keep only the first output line (the logger line), strip the "[logger] " prefix,
# and measure the payload length (no trailing newline in command substitution)
first_line="$(printf "%s" "$out" | head -n1)"
payload="${first_line#\[logger\] }"

if [ "${#payload}" -eq 1024 ]; then
  pass "1024-char line boundary OK"
else
  fail "1024-char line wrong length (got ${#payload})"
  section_failed=$((section_failed+1))
fi


# 7.15 Order matters: rotator+flipper vs flipper+rotator should differ
out1=$(echo -e "abc\n<END>" | "$ANALYZER" 5 rotator flipper logger)
out2=$(echo -e "abc\n<END>" | "$ANALYZER" 5 flipper rotator logger)
echo "$out1" | grep -q "^\[logger\] bac$" && okA=0 || okA=1
echo "$out2" | grep -q "^\[logger\] acb$" && okB=0 || okB=1
if [ $okA -eq 0 ] && [ $okB -eq 0 ]; then
  pass "Plugin order respected (rotator+flipper != flipper+rotator)"
else
  fail "Plugin order not respected"
  section_failed=$((section_failed+1))
fi


section_summary "Edge Case Tests"

# ============================================================
# Final Report:
# ============================================================
echo ""
echo "TOTAL: $TOTAL, PASSED: $PASSED, FAILED: $FAILED"
echo "Detailed log in $log"

# Exit non-zero if any test failed
if [ "$FAILED" -ne 0 ]; then
  exit 1
fi
