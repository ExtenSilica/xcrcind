#!/bin/sh
# tests/run.sh — entry point for `xsil test`.
#
# Stages:
#   1. golden model self-check            (needs python3)
#   2. C model test suite                 (needs a host C compiler)
#   3. demo output vs tests/expected.txt  (needs a host C compiler)
#   4. RTL unit testbench                 (needs ghdl)
#
# Each stage reports PASS, FAIL or SKIPPED (tool missing). Final result:
#   RESULT: PASS          every stage ran and passed               -> exit 0
#   RESULT: PARTIAL PASS  nothing failed, but some stage skipped   -> exit 0
#                         (exit 2 instead if XCRCIND_STRICT=1)
#   RESULT: FAIL          at least one stage failed                -> exit 1
#
# A PARTIAL PASS is not a full validation: the skipped stages did not run.

set -u
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
STRICT="${XCRCIND_STRICT:-0}"
mkdir -p sim/bin

passed=""; failed=""; skipped=""
result() { # result <PASS|FAIL|SKIPPED> <stage name> [reason]
  case "$1" in
    PASS)    passed="$passed|$2" ;;
    FAIL)    failed="$failed|$2" ;;
    SKIPPED) skipped="$skipped|$2" ;;
  esac
  if [ $# -ge 3 ]; then printf -- "-- %s: %s (%s)\n\n" "$2" "$1" "$3"; else printf -- "-- %s: %s\n\n" "$2" "$1"; fi
}

# 1. golden model
printf "== [1/4] golden model (tests/xcrcind_ref.py)\n"
if command -v python3 >/dev/null 2>&1; then
  if python3 tests/xcrcind_ref.py --check; then result PASS "golden model"; else result FAIL "golden model"; fi
else
  result SKIPPED "golden model" "python3 not found"
fi

# 2. C model and 3. demo output
printf "== [2/4] C model (sw/test_host.c)\n"
if command -v "$CC" >/dev/null 2>&1; then
  if "$CC" -O2 -Wall -Wextra -DXCRCIND_SOFT -o sim/bin/test_host sw/test_host.c && sim/bin/test_host; then
    result PASS "C model"
  else
    result FAIL "C model"
  fi

  printf "== [3/4] demo output (sim/run.sh vs tests/expected.txt)\n"
  actual="$(sh sim/run.sh 2>/dev/null || true)"
  expected="$(cat tests/expected.txt)"
  if [ "$actual" = "$expected" ]; then
    printf "demo output matches tests/expected.txt\n"
    result PASS "demo output"
  else
    printf -- "--- expected ---\n%s\n--- actual ---\n%s\n" "$expected" "$actual"
    result FAIL "demo output"
  fi
else
  result SKIPPED "C model" "C compiler '$CC' not found"
  printf "== [3/4] demo output\n"
  result SKIPPED "demo output" "C compiler '$CC' not found"
fi

# 4. RTL testbench
printf "== [4/4] RTL unit testbench (rtl/tb, GHDL)\n"
if command -v "${GHDL:-ghdl}" >/dev/null 2>&1; then
  out="$(sh rtl/tb/run_ghdl.sh 2>&1)"
  printf "%s\n" "$out" | grep -E "XCRCIND CFU TB|FAILED|error" || true
  if printf "%s\n" "$out" | grep -q "XCRCIND CFU TB: PASS"; then result PASS "RTL testbench"; else result FAIL "RTL testbench"; fi
else
  result SKIPPED "RTL testbench" "ghdl not found; the VHDL implementation was NOT tested"
fi

# summary
list() { printf "%s" "$1" | sed 's/^|//; s/|/, /g'; }
printf "== Summary\n"
printf "PASS:    %s\n" "$(list "$passed")"
printf "FAIL:    %s\n" "$(list "$failed")"
printf "SKIPPED: %s\n" "$(list "$skipped")"

if [ -n "$failed" ]; then
  printf "RESULT: FAIL\n"
  exit 1
fi
if [ -n "$skipped" ]; then
  printf "RESULT: PARTIAL PASS (skipped stages did not run; install the missing tools for a full validation)\n"
  [ "$STRICT" = "1" ] && exit 2
  exit 0
fi
printf "RESULT: PASS\n"
exit 0
