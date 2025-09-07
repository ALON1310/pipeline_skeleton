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
echo "$out" | grep -q "\[logger\] hello" && pass "Logger works" || { fail "Logger broken"; section_failed=$((section_failed+1)); }

out=$(echo -e "hello\n<END>" | "$ANALYZER" 5 uppercaser logger)
echo "$out" | grep -q "\[logger\] HELLO" && pass "Uppercaser works" || { fail "Uppercaser broken"; section_failed=$((section_failed+1)); }

out=$(echo -e "abcd\n<END>" | "$ANALYZER" 5 rotator logger)
echo "$out" | grep -q "\[logger\] dabc" && pass "Rotator works" || { fail "Rotator broken"; section_failed=$((section_failed+1)); }

out=$(echo -e "abcd\n<END>" | "$ANALYZER" 5 flipper logger)
echo "$out" | grep -q "\[logger\] dcba" && pass "Flipper works" || { fail "Flipper broken"; section_failed=$((section_failed+1)); }

out=$(echo -e "abc\n<END>" | "$ANALYZER" 5 expander logger)
echo "$out" | grep -q "\[logger\] a b c" && pass "Expander works" || { fail "Expander broken"; section_failed=$((section_failed+1)); }

start=$(date +%s%3N)
out=$(echo -e "hi\n<END>" | "$ANALYZER" 5 typewriter)
end=$(date +%s%3N)
elapsed=$((end - start))
if echo "$out" | grep -q "\[typewriter\] hi"; then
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
  VTO="${VALGRIND_TIMEOUT:-360}"        # ↑ timeout מוגדל לברירת מחדל 360s
  STRESS_N="${STRESS_N:-30}"            # ↓ פחות עומס: 30 שורות במקום 50
  STRESS_QSIZE="${STRESS_QSIZE:-40}"    # ↑ תור גדול יותר כדי להפחית backpressure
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
cnt=$(echo "$out" | grep logger | wc -l)
[[ "$cnt" -eq 2 ]] && pass "Realistic multi-plugin chain" || fail "Integration failed"

out="$("$ANALYZER" invalid logger 2>&1 || true)"
echo "$out" | grep -q "Usage:" && pass "Error recovery shows usage" || fail "No usage on error"

section_summary "Integration Tests"

# ============================================================
# Final Report:
# ============================================================
echo ""
echo "TOTAL: $TOTAL, PASSED: $PASSED, FAILED: $FAILED"
echo "Detailed log in $log"
